package conformance

import (
	"encoding/json"
	"errors"
	"fmt"
	"math/big"
	"os"
	"sort"
)

// MdpShieldFixture is the SCP-MDP v0.2 public fixture.
type MdpShieldFixture struct {
	FixtureVersion string                   `json:"fixtureVersion"`
	Profile        string                   `json:"profile"`
	Purpose        string                   `json:"purpose"`
	Model          MdpFixtureModel          `json:"model"`
	Request        MdpFixtureRequest        `json:"request"`
	Expected       MdpFixtureExpectedResult `json:"expected"`
}

type MdpFixtureModel struct {
	ID           string                 `json:"id"`
	States       []string               `json:"states"`
	InitialState string                 `json:"initialState"`
	UnsafeStates []string               `json:"unsafeStates"`
	Transitions  []MdpFixtureTransition `json:"transitions"`
}

type MdpFixtureTransition struct {
	From        string       `json:"from"`
	Action      string       `json:"action"`
	To          string       `json:"to"`
	Probability RationalJSON `json:"probability"`
}

type MdpFixtureRequest struct {
	State                  string       `json:"state"`
	ProposedAction         string       `json:"proposedAction"`
	Horizon                int          `json:"horizon"`
	Threshold              RationalJSON `json:"threshold"`
	ContinuationAssumption string       `json:"continuationAssumption"`
}

type MdpFixtureExpectedResult struct {
	Status                  string       `json:"status"`
	ImmediateOnlyMutantRisk RationalJSON `json:"immediateOnlyMutantRisk"`
	ProposedRisk            RationalJSON `json:"proposedRisk"`
	FallbackAction          string       `json:"fallbackAction"`
	FallbackRisk            RationalJSON `json:"fallbackRisk"`
}

// MdpShieldReport is the executable public v0.2 result.
type MdpShieldReport struct {
	Status                  string
	ImmediateOnlyMutantRisk *big.Rat
	ProposedAction          string
	ProposedRisk            *big.Rat
	FallbackAction          string
	FallbackRisk            *big.Rat
	MinimumRiskAction       string
	MinimumRisk             *big.Rat
	Threshold               *big.Rat
	Horizon                 int
	ContinuationAssumption  string
}

type mdpCompiledModel struct {
	id          string
	states      []string
	stateIndex  map[string]int
	initial     int
	unsafe      map[int]struct{}
	actions     map[int][]string
	transitions map[mdpTransitionKey][]mdpBranch
}

type mdpTransitionKey struct {
	state  int
	action string
}

type mdpBranch struct {
	target      int
	probability *big.Rat
}

type mdpExtremum int

const (
	mdpMinimum mdpExtremum = iota
	mdpMaximum
)

// VerifyMdpShieldFixture verifies a public SCP-MDP v0.2 fixture.
func VerifyMdpShieldFixture(path string) (MdpShieldReport, error) {
	data, err := os.ReadFile(path)
	if err != nil {
		return MdpShieldReport{}, fmt.Errorf("read MDP fixture: %w", err)
	}
	var fixture MdpShieldFixture
	if err := json.Unmarshal(data, &fixture); err != nil {
		return MdpShieldReport{}, fmt.Errorf("parse MDP fixture: %w", err)
	}
	if fixture.FixtureVersion != "0.2" || fixture.Profile != "SCP-MDP" {
		return MdpShieldReport{}, fmt.Errorf("unsupported MDP fixture %q/%q", fixture.FixtureVersion, fixture.Profile)
	}
	if fixture.Request.Horizon < 1 {
		return MdpShieldReport{}, errors.New("MDP shield horizon must be at least 1")
	}
	threshold, err := fixture.Request.Threshold.rat()
	if err != nil {
		return MdpShieldReport{}, err
	}
	if err := validateProbability(threshold, true); err != nil {
		return MdpShieldReport{}, fmt.Errorf("MDP threshold: %w", err)
	}
	model, err := compileMdpModel(fixture.Model)
	if err != nil {
		return MdpShieldReport{}, err
	}
	state, exists := model.stateIndex[fixture.Request.State]
	if !exists {
		return MdpShieldReport{}, fmt.Errorf("shield state %q is not declared", fixture.Request.State)
	}
	if !containsString(model.actions[state], fixture.Request.ProposedAction) {
		return MdpShieldReport{}, fmt.Errorf("state %q does not declare action %q", fixture.Request.State, fixture.Request.ProposedAction)
	}

	continuation := mdpMinimum
	switch fixture.Request.ContinuationAssumption {
	case "SHIELD_SELECTS_SAFEST":
		continuation = mdpMinimum
	case "UNTRUSTED_CONTROLLER_WORST_CASE":
		continuation = mdpMaximum
	default:
		return MdpShieldReport{}, fmt.Errorf("unsupported continuation assumption %q", fixture.Request.ContinuationAssumption)
	}

	mutantRisk, err := immediateUnsafeRisk(model, state, fixture.Request.ProposedAction)
	if err != nil {
		return MdpShieldReport{}, err
	}
	continuationValues, _, err := mdpBoundedValues(model, fixture.Request.Horizon-1, continuation)
	if err != nil {
		return MdpShieldReport{}, err
	}
	proposedRisk, err := mdpActionRisk(model, state, fixture.Request.ProposedAction, continuationValues)
	if err != nil {
		return MdpShieldReport{}, err
	}

	report := MdpShieldReport{
		ImmediateOnlyMutantRisk: mutantRisk,
		ProposedAction:          fixture.Request.ProposedAction,
		ProposedRisk:            proposedRisk,
		Threshold:               threshold,
		Horizon:                 fixture.Request.Horizon,
		ContinuationAssumption:  fixture.Request.ContinuationAssumption,
	}

	if proposedRisk.Cmp(threshold) <= 0 {
		report.Status = "ALLOWED"
	} else {
		fallbackAction, fallbackRisk, err := mdpLowestRiskAction(model, state, continuationValues)
		if err != nil {
			return MdpShieldReport{}, err
		}
		if fallbackAction != "" && fallbackRisk.Cmp(threshold) <= 0 {
			report.Status = "REPLACED"
			report.FallbackAction = fallbackAction
			report.FallbackRisk = fallbackRisk
		} else {
			report.Status = "NO_ACTION_BELOW_THRESHOLD"
			report.MinimumRiskAction = fallbackAction
			report.MinimumRisk = fallbackRisk
		}
	}

	if report.Status != fixture.Expected.Status {
		return MdpShieldReport{}, fmt.Errorf("MDP status: got %s, want %s", report.Status, fixture.Expected.Status)
	}
	if equal, err := rationalEqual(report.ImmediateOnlyMutantRisk, fixture.Expected.ImmediateOnlyMutantRisk); err != nil || !equal {
		if err != nil {
			return MdpShieldReport{}, err
		}
		return MdpShieldReport{}, fmt.Errorf("immediate-only risk: got %s", report.ImmediateOnlyMutantRisk.RatString())
	}
	if equal, err := rationalEqual(report.ProposedRisk, fixture.Expected.ProposedRisk); err != nil || !equal {
		if err != nil {
			return MdpShieldReport{}, err
		}
		return MdpShieldReport{}, fmt.Errorf("proposed risk: got %s", report.ProposedRisk.RatString())
	}
	if fixture.Expected.FallbackAction != "" {
		if report.FallbackAction != fixture.Expected.FallbackAction {
			return MdpShieldReport{}, fmt.Errorf("fallback action: got %q, want %q", report.FallbackAction, fixture.Expected.FallbackAction)
		}
		if equal, err := rationalEqual(report.FallbackRisk, fixture.Expected.FallbackRisk); err != nil || !equal {
			if err != nil {
				return MdpShieldReport{}, err
			}
			return MdpShieldReport{}, fmt.Errorf("fallback risk: got %s", report.FallbackRisk.RatString())
		}
	}
	return report, nil
}

func compileMdpModel(model MdpFixtureModel) (*mdpCompiledModel, error) {
	if model.ID == "" {
		return nil, errors.New("MDP id is empty")
	}
	if len(model.States) == 0 {
		return nil, errors.New("MDP has no states")
	}
	stateIndex := make(map[string]int, len(model.States))
	for index, state := range model.States {
		if state == "" {
			return nil, errors.New("MDP state id is empty")
		}
		if _, exists := stateIndex[state]; exists {
			return nil, fmt.Errorf("duplicate MDP state %q", state)
		}
		stateIndex[state] = index
	}
	initial, exists := stateIndex[model.InitialState]
	if !exists {
		return nil, fmt.Errorf("MDP initial state %q is not declared", model.InitialState)
	}
	unsafe := make(map[int]struct{}, len(model.UnsafeStates))
	for _, state := range model.UnsafeStates {
		index, exists := stateIndex[state]
		if !exists {
			return nil, fmt.Errorf("unsafe state %q is not declared", state)
		}
		unsafe[index] = struct{}{}
	}

	actionSets := make(map[int]map[string]struct{})
	transitions := make(map[mdpTransitionKey][]mdpBranch)
	seenTargets := make(map[mdpTransitionKey]map[int]struct{})
	for _, transition := range model.Transitions {
		from, exists := stateIndex[transition.From]
		if !exists {
			return nil, fmt.Errorf("MDP transition source %q is not declared", transition.From)
		}
		to, exists := stateIndex[transition.To]
		if !exists {
			return nil, fmt.Errorf("MDP transition target %q is not declared", transition.To)
		}
		if transition.Action == "" {
			return nil, errors.New("MDP action id is empty")
		}
		probability, err := transition.Probability.rat()
		if err != nil {
			return nil, err
		}
		if err := validateProbability(probability, false); err != nil {
			return nil, fmt.Errorf("MDP transition %s/%s/%s: %w", transition.From, transition.Action, transition.To, err)
		}
		if actionSets[from] == nil {
			actionSets[from] = make(map[string]struct{})
		}
		actionSets[from][transition.Action] = struct{}{}
		key := mdpTransitionKey{state: from, action: transition.Action}
		if seenTargets[key] == nil {
			seenTargets[key] = make(map[int]struct{})
		}
		if _, exists := seenTargets[key][to]; exists {
			return nil, fmt.Errorf("duplicate MDP target %q from %q on %q", transition.To, transition.From, transition.Action)
		}
		seenTargets[key][to] = struct{}{}
		transitions[key] = append(transitions[key], mdpBranch{target: to, probability: probability})
	}

	actions := make(map[int][]string)
	for state, set := range actionSets {
		for action := range set {
			actions[state] = append(actions[state], action)
		}
		sort.Strings(actions[state])
		for _, action := range actions[state] {
			key := mdpTransitionKey{state: state, action: action}
			branches := transitions[key]
			total := zeroRat()
			for _, branch := range branches {
				total = addRat(total, branch.probability)
			}
			if total.Cmp(oneRat()) != 0 {
				return nil, fmt.Errorf("MDP transition probabilities from %q on %q sum to %s, not 1", model.States[state], action, total.RatString())
			}
			sort.Slice(branches, func(left, right int) bool { return branches[left].target < branches[right].target })
			transitions[key] = branches
		}
	}

	return &mdpCompiledModel{
		id:          model.ID,
		states:      append([]string(nil), model.States...),
		stateIndex:  stateIndex,
		initial:     initial,
		unsafe:      unsafe,
		actions:     actions,
		transitions: transitions,
	}, nil
}

func mdpBoundedValues(model *mdpCompiledModel, horizon int, extremum mdpExtremum) ([]*big.Rat, map[[2]int]string, error) {
	if horizon < 0 {
		return nil, nil, errors.New("MDP horizon is negative")
	}
	values := make([]*big.Rat, len(model.states))
	for state := range model.states {
		if _, unsafe := model.unsafe[state]; unsafe {
			values[state] = oneRat()
		} else {
			values[state] = zeroRat()
		}
	}
	policy := make(map[[2]int]string)
	for remaining := 1; remaining <= horizon; remaining++ {
		next := make([]*big.Rat, len(model.states))
		for state := range model.states {
			if _, unsafe := model.unsafe[state]; unsafe {
				next[state] = oneRat()
				continue
			}
			if len(model.actions[state]) == 0 {
				next[state] = zeroRat()
				continue
			}
			selectedAction := ""
			var selectedRisk *big.Rat
			for _, action := range model.actions[state] {
				risk, err := mdpActionRisk(model, state, action, values)
				if err != nil {
					return nil, nil, err
				}
				if selectedRisk == nil || betterMdpRisk(action, risk, selectedAction, selectedRisk, extremum) {
					selectedAction = action
					selectedRisk = risk
				}
			}
			next[state] = selectedRisk
			policy[[2]int{remaining, state}] = selectedAction
		}
		values = next
	}
	return values, policy, nil
}

func mdpActionRisk(model *mdpCompiledModel, state int, action string, continuation []*big.Rat) (*big.Rat, error) {
	branches := model.transitions[mdpTransitionKey{state: state, action: action}]
	if len(branches) == 0 {
		return nil, fmt.Errorf("state %q does not declare action %q", model.states[state], action)
	}
	risk := zeroRat()
	for _, branch := range branches {
		risk = addRat(risk, mulRat(branch.probability, continuation[branch.target]))
	}
	return risk, nil
}

func immediateUnsafeRisk(model *mdpCompiledModel, state int, action string) (*big.Rat, error) {
	branches := model.transitions[mdpTransitionKey{state: state, action: action}]
	if len(branches) == 0 {
		return nil, fmt.Errorf("state %q does not declare action %q", model.states[state], action)
	}
	risk := zeroRat()
	for _, branch := range branches {
		if _, unsafe := model.unsafe[branch.target]; unsafe {
			risk = addRat(risk, branch.probability)
		}
	}
	return risk, nil
}

func mdpLowestRiskAction(model *mdpCompiledModel, state int, continuation []*big.Rat) (string, *big.Rat, error) {
	selectedAction := ""
	var selectedRisk *big.Rat
	for _, action := range model.actions[state] {
		risk, err := mdpActionRisk(model, state, action, continuation)
		if err != nil {
			return "", nil, err
		}
		if selectedRisk == nil || betterMdpRisk(action, risk, selectedAction, selectedRisk, mdpMinimum) {
			selectedAction = action
			selectedRisk = risk
		}
	}
	if selectedRisk == nil {
		return "", oneRat(), nil
	}
	return selectedAction, selectedRisk, nil
}

func betterMdpRisk(action string, risk *big.Rat, selectedAction string, selectedRisk *big.Rat, extremum mdpExtremum) bool {
	comparison := risk.Cmp(selectedRisk)
	if comparison == 0 {
		return action < selectedAction
	}
	if extremum == mdpMinimum {
		return comparison < 0
	}
	return comparison > 0
}

func containsString(values []string, target string) bool {
	for _, value := range values {
		if value == target {
			return true
		}
	}
	return false
}
