package conformance

import (
	"encoding/json"
	"errors"
	"fmt"
	"os"
	"sort"
)

// Fixture is the public, synthetic interoperability input.
type Fixture struct {
	FixtureVersion string   `json:"fixtureVersion"`
	Purpose        string   `json:"purpose"`
	LeftModel      Model    `json:"leftModel"`
	RightModel     Model    `json:"rightModel"`
	Expected       Expected `json:"expected"`
}

// Model is the finite subset of SCIR v0.1 used by the executable profile.
type Model struct {
	ContractVersion string                 `json:"contractVersion"`
	ID              string                 `json:"id"`
	Version         string                 `json:"version"`
	States          []string               `json:"states"`
	InitialState    string                 `json:"initialState"`
	Alphabet        []Intervention         `json:"alphabet"`
	Observations    map[string]Observation `json:"observations"`
	Transitions     []Transition           `json:"transitions"`
}

type Rational struct {
	Numerator   int64 `json:"numerator"`
	Denominator int64 `json:"denominator"`
}

type Intervention struct {
	ID         string              `json:"id"`
	Meaning    string              `json:"meaning"`
	Permission string              `json:"permission"`
	Cost       map[string]Rational `json:"cost"`
}

type Observation struct {
	Status string          `json:"status"`
	Value  json.RawMessage `json:"value"`
	Reason string          `json:"reason"`
}

type Transition struct {
	From   string `json:"from"`
	Input  string `json:"input"`
	Status string `json:"status"`
	To     string `json:"to"`
	Reason string `json:"reason"`
}

type Expected struct {
	Status                string   `json:"status"`
	Objective             string   `json:"objective"`
	Sequence              []string `json:"sequence"`
	FirstDifference       *int     `json:"firstDifference"`
	MutantExpectedFailure string   `json:"mutantExpectedFailure"`
}

type Status string

const (
	Distinguished Status = "DISTINGUISHED"
	Equivalent    Status = "EQUIVALENT"
	Inconclusive  Status = "INCONCLUSIVE"
)

type UnknownReason struct {
	Kind   string
	Model  string
	State  string
	Input  string
	Reason string
}

type TraceStep struct {
	State             string
	ObservationKnown  bool
	CanonicalObserved string
	UnknownReason     string
}

type Result struct {
	Status          Status
	Sequence        []string
	FirstDifference int
	LeftTrace       []TraceStep
	RightTrace      []TraceStep
	ReachablePairs  [][2]string
	Unknown         []UnknownReason
	CheckedPairs    int
}

type Report struct {
	Status                 Status
	Sequence               []string
	FirstDifference        int
	CheckedPairs           int
	DirectEnumerationMatch bool
	MutantFalseEquivalent  bool
}

type compiledObservation struct {
	known  bool
	value  string
	reason string
}

type compiledTransition struct {
	known  bool
	target int
	reason string
}

type transitionKey struct {
	state int
	input int
}

type compiledModel struct {
	id          string
	states      []string
	stateIndex  map[string]int
	initial     int
	alphabet    []string
	outputs     []compiledObservation
	transitions map[transitionKey]compiledTransition
}

type pair struct {
	left  int
	right int
}

type parentEdge struct {
	parent pair
	input  string
	root   bool
}

func LoadFixture(path string) (Fixture, error) {
	data, err := os.ReadFile(path)
	if err != nil {
		return Fixture{}, fmt.Errorf("read fixture: %w", err)
	}
	var fixture Fixture
	if err := json.Unmarshal(data, &fixture); err != nil {
		return Fixture{}, fmt.Errorf("parse fixture: %w", err)
	}
	if fixture.FixtureVersion != "0.1" {
		return Fixture{}, fmt.Errorf("unsupported fixture version %q", fixture.FixtureVersion)
	}
	return fixture, nil
}

func VerifyFixture(path string) (Report, error) {
	fixture, err := LoadFixture(path)
	if err != nil {
		return Report{}, err
	}
	left, err := compileModel(fixture.LeftModel)
	if err != nil {
		return Report{}, fmt.Errorf("left model: %w", err)
	}
	right, err := compileModel(fixture.RightModel)
	if err != nil {
		return Report{}, fmt.Errorf("right model: %w", err)
	}

	result, err := Compare(left, right)
	if err != nil {
		return Report{}, err
	}
	if string(result.Status) != fixture.Expected.Status {
		return Report{}, fmt.Errorf("status: got %s, want %s", result.Status, fixture.Expected.Status)
	}
	if !equalStrings(result.Sequence, fixture.Expected.Sequence) {
		return Report{}, fmt.Errorf("sequence: got %v, want %v", result.Sequence, fixture.Expected.Sequence)
	}
	if fixture.Expected.FirstDifference != nil && result.FirstDifference != *fixture.Expected.FirstDifference {
		return Report{}, fmt.Errorf("first difference: got %d, want %d", result.FirstDifference, *fixture.Expected.FirstDifference)
	}

	report := Report{
		Status:          result.Status,
		Sequence:        append([]string(nil), result.Sequence...),
		FirstDifference: result.FirstDifference,
		CheckedPairs:    result.CheckedPairs,
	}

	if result.Status == Distinguished {
		sequence, found, err := BruteForceWitness(left, right)
		if err != nil {
			return Report{}, fmt.Errorf("direct enumeration: %w", err)
		}
		if !found || !equalStrings(sequence, result.Sequence) {
			return Report{}, fmt.Errorf("direct enumeration got %v, search got %v", sequence, result.Sequence)
		}
		report.DirectEnumerationMatch = true
	}

	if fixture.Expected.MutantExpectedFailure != "" {
		equivalent, err := BuggyLeftOnlyEquivalent(left, right)
		if err != nil {
			return Report{}, fmt.Errorf("mutant: %w", err)
		}
		if !equivalent {
			return Report{}, errors.New("left-state-only mutant did not reproduce false equivalence")
		}
		report.MutantFalseEquivalent = true
	}

	return report, nil
}

func compileModel(model Model) (*compiledModel, error) {
	if model.ContractVersion != "0.1" {
		return nil, fmt.Errorf("unsupported contract version %q", model.ContractVersion)
	}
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
	initial, ok := stateIndex[model.InitialState]
	if !ok {
		return nil, fmt.Errorf("initial state %q is not declared", model.InitialState)
	}

	alphabet := make([]string, 0, len(model.Alphabet))
	seenInputs := make(map[string]struct{}, len(model.Alphabet))
	for _, intervention := range model.Alphabet {
		if intervention.ID == "" {
			return nil, errors.New("intervention id is empty")
		}
		if _, exists := seenInputs[intervention.ID]; exists {
			return nil, fmt.Errorf("duplicate intervention %q", intervention.ID)
		}
		if intervention.Permission != "permitted" {
			return nil, fmt.Errorf("intervention %q is not permitted in SC-FD/SC-PD", intervention.ID)
		}
		for name, cost := range intervention.Cost {
			if name == "" || cost.Numerator < 0 || cost.Denominator <= 0 {
				return nil, fmt.Errorf("invalid cost for intervention %q", intervention.ID)
			}
		}
		seenInputs[intervention.ID] = struct{}{}
		alphabet = append(alphabet, intervention.ID)
	}
	sort.Strings(alphabet)

	outputs := make([]compiledObservation, len(model.States))
	for index, state := range model.States {
		observation, exists := model.Observations[state]
		if !exists {
			outputs[index] = compiledObservation{reason: "missing observation"}
			continue
		}
		switch observation.Status {
		case "known":
			canonical, err := canonicalJSON(observation.Value)
			if err != nil {
				return nil, fmt.Errorf("observation %q: %w", state, err)
			}
			outputs[index] = compiledObservation{known: true, value: canonical}
		case "unknown":
			if observation.Reason == "" {
				return nil, fmt.Errorf("unknown observation %q has no reason", state)
			}
			outputs[index] = compiledObservation{reason: observation.Reason}
		default:
			return nil, fmt.Errorf("observation %q has invalid status %q", state, observation.Status)
		}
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
	transitions := make(map[transitionKey]compiledTransition, len(model.States)*len(alphabet))
	for _, transition := range model.Transitions {
		from, exists := stateIndex[transition.From]
		if !exists {
			return nil, fmt.Errorf("transition source %q is not declared", transition.From)
		}
		input, exists := inputIndex[transition.Input]
		if !exists {
			return nil, fmt.Errorf("transition input %q is not declared", transition.Input)
		}
		key := transitionKey{state: from, input: input}
		if _, exists := transitions[key]; exists {
			return nil, fmt.Errorf("duplicate transition from %q on %q", transition.From, transition.Input)
		}
		switch transition.Status {
		case "known":
			target, exists := stateIndex[transition.To]
			if !exists {
				return nil, fmt.Errorf("transition target %q is not declared", transition.To)
			}
			transitions[key] = compiledTransition{known: true, target: target}
		case "unknown":
			if transition.Reason == "" {
				return nil, fmt.Errorf("unknown transition from %q on %q has no reason", transition.From, transition.Input)
			}
			transitions[key] = compiledTransition{reason: transition.Reason}
		default:
			return nil, fmt.Errorf("transition from %q on %q has invalid status %q", transition.From, transition.Input, transition.Status)
		}
	}
	for state := range model.States {
		for input := range alphabet {
			key := transitionKey{state: state, input: input}
			if _, exists := transitions[key]; !exists {
				transitions[key] = compiledTransition{reason: "missing transition"}
			}
		}
	}

	return &compiledModel{
		id:          model.ID,
		states:      append([]string(nil), model.States...),
		stateIndex:  stateIndex,
		initial:     initial,
		alphabet:    alphabet,
		outputs:     outputs,
		transitions: transitions,
	}, nil
}

func Compare(left, right *compiledModel) (Result, error) {
	if !equalStrings(left.alphabet, right.alphabet) {
		return Result{}, errors.New("models have different intervention alphabets")
	}

	initial := pair{left: left.initial, right: right.initial}
	queue := []pair{initial}
	parents := map[pair]parentEdge{initial: {root: true}}
	var firstUnknown *Result
	checked := make([][2]string, 0)

	for head := 0; head < len(queue); head++ {
		current := queue[head]
		path := reconstruct(current, parents)
		checked = append(checked, [2]string{left.states[current.left], right.states[current.right]})

		leftOutput := left.outputs[current.left]
		rightOutput := right.outputs[current.right]
		if leftOutput.known && rightOutput.known && leftOutput.value != rightOutput.value {
			leftTrace, err := trace(left, path)
			if err != nil {
				return Result{}, err
			}
			rightTrace, err := trace(right, path)
			if err != nil {
				return Result{}, err
			}
			return Result{
				Status:          Distinguished,
				Sequence:        path,
				FirstDifference: len(path),
				LeftTrace:       leftTrace,
				RightTrace:      rightTrace,
				ReachablePairs:  checked,
				CheckedPairs:    len(checked),
			}, nil
		}

		outputUnknown := make([]UnknownReason, 0, 2)
		if !leftOutput.known {
			outputUnknown = append(outputUnknown, UnknownReason{Kind: "output", Model: left.id, State: left.states[current.left], Reason: leftOutput.reason})
		}
		if !rightOutput.known {
			outputUnknown = append(outputUnknown, UnknownReason{Kind: "output", Model: right.id, State: right.states[current.right], Reason: rightOutput.reason})
		}
		firstUnknown = preferUnknown(firstUnknown, path, outputUnknown, len(checked))

		for inputIndex, input := range left.alphabet {
			leftTransition := left.transitions[transitionKey{state: current.left, input: inputIndex}]
			rightTransition := right.transitions[transitionKey{state: current.right, input: inputIndex}]
			if leftTransition.known && rightTransition.known {
				next := pair{left: leftTransition.target, right: rightTransition.target}
				if _, exists := parents[next]; !exists {
					parents[next] = parentEdge{parent: current, input: input}
					queue = append(queue, next)
				}
				continue
			}

			frontier := append(append([]string(nil), path...), input)
			reasons := make([]UnknownReason, 0, 2)
			if !leftTransition.known {
				reasons = append(reasons, UnknownReason{Kind: "transition", Model: left.id, State: left.states[current.left], Input: input, Reason: leftTransition.reason})
			}
			if !rightTransition.known {
				reasons = append(reasons, UnknownReason{Kind: "transition", Model: right.id, State: right.states[current.right], Input: input, Reason: rightTransition.reason})
			}
			firstUnknown = preferUnknown(firstUnknown, frontier, reasons, len(checked))
		}
	}

	if firstUnknown != nil {
		firstUnknown.ReachablePairs = checked
		firstUnknown.CheckedPairs = len(checked)
		return *firstUnknown, nil
	}
	return Result{Status: Equivalent, ReachablePairs: checked, CheckedPairs: len(checked)}, nil
}

func BruteForceWitness(left, right *compiledModel) ([]string, bool, error) {
	if !equalStrings(left.alphabet, right.alphabet) {
		return nil, false, errors.New("models have different intervention alphabets")
	}
	limit := len(left.states) * len(right.states)
	for length := 0; length <= limit; length++ {
		count := intPow(len(left.alphabet), length)
		for code := 0; code < count; code++ {
			sequence := decodeSequence(code, length, left.alphabet)
			different, err := totalSequenceDiffers(left, right, sequence)
			if err != nil {
				return nil, false, err
			}
			if different {
				return sequence, true, nil
			}
		}
	}
	return nil, false, nil
}

func BuggyLeftOnlyEquivalent(left, right *compiledModel) (bool, error) {
	if !equalStrings(left.alphabet, right.alphabet) {
		return false, errors.New("models have different intervention alphabets")
	}
	queue := []pair{{left: left.initial, right: right.initial}}
	visitedLeft := make(map[int]struct{})
	for head := 0; head < len(queue); head++ {
		current := queue[head]
		if _, exists := visitedLeft[current.left]; exists {
			continue
		}
		visitedLeft[current.left] = struct{}{}
		leftOutput := left.outputs[current.left]
		rightOutput := right.outputs[current.right]
		if !leftOutput.known || !rightOutput.known {
			return false, errors.New("mutant requires complete observations")
		}
		if leftOutput.value != rightOutput.value {
			return false, nil
		}
		for input := range left.alphabet {
			leftTransition := left.transitions[transitionKey{state: current.left, input: input}]
			rightTransition := right.transitions[transitionKey{state: current.right, input: input}]
			if !leftTransition.known || !rightTransition.known {
				return false, errors.New("mutant requires complete transitions")
			}
			queue = append(queue, pair{left: leftTransition.target, right: rightTransition.target})
		}
	}
	return true, nil
}

func canonicalJSON(raw json.RawMessage) (string, error) {
	if len(raw) == 0 {
		return "", errors.New("known observation has no value")
	}
	var value any
	if err := json.Unmarshal(raw, &value); err != nil {
		return "", fmt.Errorf("invalid value: %w", err)
	}
	encoded, err := json.Marshal(value)
	if err != nil {
		return "", fmt.Errorf("canonicalise value: %w", err)
	}
	return string(encoded), nil
}

func trace(model *compiledModel, sequence []string) ([]TraceStep, error) {
	state := model.initial
	steps := []TraceStep{traceStep(model, state)}
	inputIndex := make(map[string]int, len(model.alphabet))
	for index, input := range model.alphabet {
		inputIndex[input] = index
	}
	for _, input := range sequence {
		index, exists := inputIndex[input]
		if !exists {
			return nil, fmt.Errorf("input %q is not declared", input)
		}
		transition := model.transitions[transitionKey{state: state, input: index}]
		if !transition.known {
			return nil, fmt.Errorf("unknown transition from %q on %q", model.states[state], input)
		}
		state = transition.target
		steps = append(steps, traceStep(model, state))
	}
	return steps, nil
}

func traceStep(model *compiledModel, state int) TraceStep {
	observation := model.outputs[state]
	return TraceStep{
		State:             model.states[state],
		ObservationKnown:  observation.known,
		CanonicalObserved: observation.value,
		UnknownReason:     observation.reason,
	}
}

func totalSequenceDiffers(left, right *compiledModel, sequence []string) (bool, error) {
	leftTrace, err := trace(left, sequence)
	if err != nil {
		return false, err
	}
	rightTrace, err := trace(right, sequence)
	if err != nil {
		return false, err
	}
	for index := range leftTrace {
		if !leftTrace[index].ObservationKnown || !rightTrace[index].ObservationKnown {
			return false, errors.New("direct enumeration requires complete observations")
		}
		if leftTrace[index].CanonicalObserved != rightTrace[index].CanonicalObserved {
			return true, nil
		}
	}
	return false, nil
}

func reconstruct(current pair, parents map[pair]parentEdge) []string {
	reversed := make([]string, 0)
	for {
		edge := parents[current]
		if edge.root {
			break
		}
		reversed = append(reversed, edge.input)
		current = edge.parent
	}
	sequence := make([]string, len(reversed))
	for index := range reversed {
		sequence[index] = reversed[len(reversed)-index-1]
	}
	return sequence
}

func preferUnknown(current *Result, sequence []string, reasons []UnknownReason, checked int) *Result {
	if len(reasons) == 0 {
		return current
	}
	candidate := &Result{Status: Inconclusive, Sequence: append([]string(nil), sequence...), Unknown: append([]UnknownReason(nil), reasons...), CheckedPairs: checked}
	if current == nil || len(candidate.Sequence) < len(current.Sequence) || (len(candidate.Sequence) == len(current.Sequence) && lessStrings(candidate.Sequence, current.Sequence)) {
		return candidate
	}
	return current
}

func decodeSequence(code, length int, alphabet []string) []string {
	if length == 0 {
		return nil
	}
	sequence := make([]string, length)
	base := len(alphabet)
	for index := length - 1; index >= 0; index-- {
		sequence[index] = alphabet[code%base]
		code /= base
	}
	return sequence
}

func intPow(base, exponent int) int {
	if exponent == 0 {
		return 1
	}
	result := 1
	for range exponent {
		result *= base
	}
	return result
}

func equalStrings(left, right []string) bool {
	if len(left) != len(right) {
		return false
	}
	for index := range left {
		if left[index] != right[index] {
			return false
		}
	}
	return true
}

func lessStrings(left, right []string) bool {
	limit := min(len(left), len(right))
	for index := 0; index < limit; index++ {
		if left[index] != right[index] {
			return left[index] < right[index]
		}
	}
	return len(left) < len(right)
}
