package conformance

import (
	"encoding/json"
	"errors"
	"fmt"
	"math/big"
	"os"
	"sort"
	"strconv"
	"strings"
)

// RationalJSON is the transport form used by the public v0.2 fixtures.
type RationalJSON struct {
	Numerator   int64 `json:"numerator"`
	Denominator int64 `json:"denominator"`
}

func (value RationalJSON) rat() (*big.Rat, error) {
	if value.Denominator <= 0 {
		return nil, fmt.Errorf("invalid rational denominator %d", value.Denominator)
	}
	return new(big.Rat).SetFrac(big.NewInt(value.Numerator), big.NewInt(value.Denominator)), nil
}

func rationalEqual(left *big.Rat, right RationalJSON) (bool, error) {
	expected, err := right.rat()
	if err != nil {
		return false, err
	}
	return left.Cmp(expected) == 0, nil
}

func cloneRat(value *big.Rat) *big.Rat {
	return new(big.Rat).Set(value)
}

func addRat(left, right *big.Rat) *big.Rat {
	return new(big.Rat).Add(left, right)
}

func subRat(left, right *big.Rat) *big.Rat {
	return new(big.Rat).Sub(left, right)
}

func mulRat(left, right *big.Rat) *big.Rat {
	return new(big.Rat).Mul(left, right)
}

func absRat(value *big.Rat) *big.Rat {
	return new(big.Rat).Abs(value)
}

func zeroRat() *big.Rat {
	return new(big.Rat)
}

func oneRat() *big.Rat {
	return new(big.Rat).SetInt64(1)
}

func validateProbability(value *big.Rat, allowZero bool) error {
	if value.Sign() < 0 || value.Cmp(oneRat()) > 0 || (!allowZero && value.Sign() == 0) {
		return fmt.Errorf("invalid probability %s", value.RatString())
	}
	return nil
}

// ProbabilisticFixture is the SCP-TD v0.2 public fixture.
type ProbabilisticFixture struct {
	FixtureVersion string                       `json:"fixtureVersion"`
	Profile        string                       `json:"profile"`
	Purpose        string                       `json:"purpose"`
	Alphabet       []string                     `json:"alphabet"`
	LeftModel      ProbabilisticFixtureModel    `json:"leftModel"`
	RightModel     ProbabilisticFixtureModel    `json:"rightModel"`
	Search         ProbabilisticFixtureSearch   `json:"search"`
	Expected       ProbabilisticFixtureExpected `json:"expected"`
}

type ProbabilisticFixtureModel struct {
	ID           string                           `json:"id"`
	States       []string                         `json:"states"`
	InitialState string                           `json:"initialState"`
	Observations map[string]string                `json:"observations"`
	Transitions  []ProbabilisticFixtureTransition `json:"transitions"`
}

type ProbabilisticFixtureTransition struct {
	From        string       `json:"from"`
	Input       string       `json:"input"`
	To          string       `json:"to"`
	Probability RationalJSON `json:"probability"`
}

type ProbabilisticFixtureSearch struct {
	Objective string       `json:"objective"`
	Threshold RationalJSON `json:"threshold"`
	MaxSteps  int          `json:"maxSteps"`
}

type ProbabilisticFixtureExpected struct {
	Status         string       `json:"status"`
	Sequence       []string     `json:"sequence"`
	TotalVariation RationalJSON `json:"totalVariation"`
}

// ProbabilisticReport is the executable public v0.2 result.
type ProbabilisticReport struct {
	Status         string
	Sequence       []string
	TotalVariation *big.Rat
	Checked        int
}

type probabilisticCompiledModel struct {
	id           string
	states       []string
	stateIndex   map[string]int
	initial      int
	alphabet     []string
	observations []string
	transitions  map[probTransitionKey][]probBranch
}

type probTransitionKey struct {
	state int
	input int
}

type probBranch struct {
	target      int
	probability *big.Rat
}

type probActiveKey struct {
	state int
	trace string
}

// VerifyProbabilisticFixture verifies a public SCP-TD v0.2 fixture.
func VerifyProbabilisticFixture(path string) (ProbabilisticReport, error) {
	data, err := os.ReadFile(path)
	if err != nil {
		return ProbabilisticReport{}, fmt.Errorf("read probabilistic fixture: %w", err)
	}
	var fixture ProbabilisticFixture
	if err := json.Unmarshal(data, &fixture); err != nil {
		return ProbabilisticReport{}, fmt.Errorf("parse probabilistic fixture: %w", err)
	}
	if fixture.FixtureVersion != "0.2" || fixture.Profile != "SCP-TD" {
		return ProbabilisticReport{}, fmt.Errorf("unsupported probabilistic fixture %q/%q", fixture.FixtureVersion, fixture.Profile)
	}
	if fixture.Search.Objective != "minimum_steps" {
		return ProbabilisticReport{}, fmt.Errorf("unsupported probabilistic objective %q", fixture.Search.Objective)
	}
	if fixture.Search.MaxSteps < 0 {
		return ProbabilisticReport{}, errors.New("probabilistic maxSteps is negative")
	}
	threshold, err := fixture.Search.Threshold.rat()
	if err != nil {
		return ProbabilisticReport{}, err
	}
	if err := validateProbability(threshold, false); err != nil {
		return ProbabilisticReport{}, fmt.Errorf("threshold: %w", err)
	}

	alphabet, err := canonicalAlphabet(fixture.Alphabet)
	if err != nil {
		return ProbabilisticReport{}, err
	}
	left, err := compileProbabilisticModel(fixture.LeftModel, alphabet)
	if err != nil {
		return ProbabilisticReport{}, fmt.Errorf("left probabilistic model: %w", err)
	}
	right, err := compileProbabilisticModel(fixture.RightModel, alphabet)
	if err != nil {
		return ProbabilisticReport{}, fmt.Errorf("right probabilistic model: %w", err)
	}

	report, err := searchProbabilisticWitness(left, right, fixture.Search.MaxSteps, threshold)
	if err != nil {
		return ProbabilisticReport{}, err
	}
	if report.Status != fixture.Expected.Status {
		return ProbabilisticReport{}, fmt.Errorf("probabilistic status: got %s, want %s", report.Status, fixture.Expected.Status)
	}
	if !equalStrings(report.Sequence, fixture.Expected.Sequence) {
		return ProbabilisticReport{}, fmt.Errorf("probabilistic sequence: got %v, want %v", report.Sequence, fixture.Expected.Sequence)
	}
	match, err := rationalEqual(report.TotalVariation, fixture.Expected.TotalVariation)
	if err != nil {
		return ProbabilisticReport{}, err
	}
	if !match {
		return ProbabilisticReport{}, fmt.Errorf("total variation: got %s", report.TotalVariation.RatString())
	}
	return report, nil
}

func canonicalAlphabet(values []string) ([]string, error) {
	if len(values) == 0 {
		return nil, errors.New("alphabet is empty")
	}
	seen := make(map[string]struct{}, len(values))
	alphabet := append([]string(nil), values...)
	for _, value := range alphabet {
		if value == "" {
			return nil, errors.New("alphabet contains an empty intervention")
		}
		if _, exists := seen[value]; exists {
			return nil, fmt.Errorf("duplicate intervention %q", value)
		}
		seen[value] = struct{}{}
	}
	sort.Strings(alphabet)
	return alphabet, nil
}

func compileProbabilisticModel(model ProbabilisticFixtureModel, alphabet []string) (*probabilisticCompiledModel, error) {
	if model.ID == "" {
		return nil, errors.New("model id is empty")
	}
	if len(model.States) == 0 {
		return nil, errors.New("model has no states")
	}
	stateIndex := make(map[string]int, len(model.States))
	for index, state := range model.States {
		if state == "" {
			return nil, errors.New("state id is empty")
		}
		if _, exists := stateIndex[state]; exists {
			return nil, fmt.Errorf("duplicate state %q", state)
		}
		stateIndex[state] = index
	}
	initial, exists := stateIndex[model.InitialState]
	if !exists {
		return nil, fmt.Errorf("initial state %q is not declared", model.InitialState)
	}

	observations := make([]string, len(model.States))
	for index, state := range model.States {
		observation, exists := model.Observations[state]
		if !exists {
			return nil, fmt.Errorf("state %q has no observation", state)
		}
		observations[index] = observation
	}
	for state := range model.Observations {
		if _, exists := stateIndex[state]; !exists {
			return nil, fmt.Errorf("observation refers to undeclared state %q", state)
		}
	}

	inputIndex := make(map[string]int, len(alphabet))
	for index, input := range alphabet {
		inputIndex[input] = index
	}
	transitions := make(map[probTransitionKey][]probBranch)
	seenTargets := make(map[probTransitionKey]map[int]struct{})
	for _, transition := range model.Transitions {
		from, exists := stateIndex[transition.From]
		if !exists {
			return nil, fmt.Errorf("transition source %q is not declared", transition.From)
		}
		to, exists := stateIndex[transition.To]
		if !exists {
			return nil, fmt.Errorf("transition target %q is not declared", transition.To)
		}
		input, exists := inputIndex[transition.Input]
		if !exists {
			return nil, fmt.Errorf("transition input %q is not declared", transition.Input)
		}
		probability, err := transition.Probability.rat()
		if err != nil {
			return nil, err
		}
		if err := validateProbability(probability, false); err != nil {
			return nil, fmt.Errorf("transition %s/%s/%s: %w", transition.From, transition.Input, transition.To, err)
		}
		key := probTransitionKey{state: from, input: input}
		if seenTargets[key] == nil {
			seenTargets[key] = make(map[int]struct{})
		}
		if _, exists := seenTargets[key][to]; exists {
			return nil, fmt.Errorf("duplicate target %q from %q on %q", transition.To, transition.From, transition.Input)
		}
		seenTargets[key][to] = struct{}{}
		transitions[key] = append(transitions[key], probBranch{target: to, probability: probability})
	}

	for state := range model.States {
		for input := range alphabet {
			key := probTransitionKey{state: state, input: input}
			branches := transitions[key]
			if len(branches) == 0 {
				return nil, fmt.Errorf("missing distribution from %q on %q", model.States[state], alphabet[input])
			}
			total := zeroRat()
			for _, branch := range branches {
				total = addRat(total, branch.probability)
			}
			if total.Cmp(oneRat()) != 0 {
				return nil, fmt.Errorf("distribution from %q on %q sums to %s, not 1", model.States[state], alphabet[input], total.RatString())
			}
			sort.Slice(branches, func(left, right int) bool { return branches[left].target < branches[right].target })
			transitions[key] = branches
		}
	}

	return &probabilisticCompiledModel{
		id:           model.ID,
		states:       append([]string(nil), model.States...),
		stateIndex:   stateIndex,
		initial:      initial,
		alphabet:     append([]string(nil), alphabet...),
		observations: observations,
		transitions:  transitions,
	}, nil
}

func searchProbabilisticWitness(left, right *probabilisticCompiledModel, maxSteps int, threshold *big.Rat) (ProbabilisticReport, error) {
	if !equalStrings(left.alphabet, right.alphabet) {
		return ProbabilisticReport{}, errors.New("probabilistic alphabets differ")
	}
	frontier := [][]string{nil}
	checked := 0
	bestDistance := zeroRat()
	bestSequence := []string(nil)
	for depth := 0; depth <= maxSteps; depth++ {
		for _, sequence := range frontier {
			checked++
			leftDistribution, err := probabilisticTraceDistribution(left, sequence)
			if err != nil {
				return ProbabilisticReport{}, err
			}
			rightDistribution, err := probabilisticTraceDistribution(right, sequence)
			if err != nil {
				return ProbabilisticReport{}, err
			}
			distance := totalVariationBig(leftDistribution, rightDistribution)
			if distance.Cmp(bestDistance) > 0 {
				bestDistance = cloneRat(distance)
				bestSequence = append([]string(nil), sequence...)
			}
			if distance.Cmp(threshold) >= 0 {
				return ProbabilisticReport{Status: "DISTINGUISHED", Sequence: append([]string(nil), sequence...), TotalVariation: distance, Checked: checked}, nil
			}
		}
		if depth < maxSteps {
			frontier = expandStringSequences(frontier, left.alphabet)
		}
	}
	return ProbabilisticReport{Status: "NO_WITNESS_WITHIN_BOUND", Sequence: bestSequence, TotalVariation: bestDistance, Checked: checked}, nil
}

func probabilisticTraceDistribution(model *probabilisticCompiledModel, sequence []string) (map[string]*big.Rat, error) {
	initialTrace := encodeProbTrace([]string{model.observations[model.initial]})
	active := map[probActiveKey]*big.Rat{{state: model.initial, trace: initialTrace}: oneRat()}
	inputIndex := make(map[string]int, len(model.alphabet))
	for index, input := range model.alphabet {
		inputIndex[input] = index
	}
	for _, inputName := range sequence {
		input, exists := inputIndex[inputName]
		if !exists {
			return nil, fmt.Errorf("undeclared intervention %q", inputName)
		}
		next := make(map[probActiveKey]*big.Rat)
		for key, mass := range active {
			for _, branch := range model.transitions[probTransitionKey{state: key.state, input: input}] {
				trace, err := appendEncodedProbTrace(key.trace, model.observations[branch.target])
				if err != nil {
					return nil, err
				}
				addBigMass(next, probActiveKey{state: branch.target, trace: trace}, mulRat(mass, branch.probability))
			}
		}
		active = next
	}
	distribution := make(map[string]*big.Rat)
	for key, mass := range active {
		addBigMass(distribution, key.trace, mass)
	}
	total := zeroRat()
	for _, mass := range distribution {
		total = addRat(total, mass)
	}
	if total.Cmp(oneRat()) != 0 {
		return nil, fmt.Errorf("trace distribution mass is %s, not 1", total.RatString())
	}
	return distribution, nil
}

func totalVariationBig(left, right map[string]*big.Rat) *big.Rat {
	keys := make(map[string]struct{}, len(left)+len(right))
	for key := range left {
		keys[key] = struct{}{}
	}
	for key := range right {
		keys[key] = struct{}{}
	}
	sum := zeroRat()
	for key := range keys {
		leftMass := zeroRat()
		if value, exists := left[key]; exists {
			leftMass = value
		}
		rightMass := zeroRat()
		if value, exists := right[key]; exists {
			rightMass = value
		}
		sum = addRat(sum, absRat(subRat(leftMass, rightMass)))
	}
	return new(big.Rat).Quo(sum, big.NewRat(2, 1))
}

func addBigMass[Key comparable](distribution map[Key]*big.Rat, key Key, mass *big.Rat) {
	current := zeroRat()
	if value, exists := distribution[key]; exists {
		current = value
	}
	distribution[key] = addRat(current, mass)
}

func expandStringSequences(sequences [][]string, alphabet []string) [][]string {
	expanded := make([][]string, 0, len(sequences)*len(alphabet))
	for _, sequence := range sequences {
		for _, input := range alphabet {
			candidate := append(append([]string(nil), sequence...), input)
			expanded = append(expanded, candidate)
		}
	}
	return expanded
}

func encodeProbTrace(values []string) string {
	var builder strings.Builder
	for _, value := range values {
		builder.WriteString(strconv.Itoa(len(value)))
		builder.WriteByte(':')
		builder.WriteString(value)
		builder.WriteByte('|')
	}
	return builder.String()
}

func appendEncodedProbTrace(encoded, value string) (string, error) {
	if encoded == "" {
		return "", errors.New("encoded trace is empty")
	}
	return encoded + strconv.Itoa(len(value)) + ":" + value + "|", nil
}
