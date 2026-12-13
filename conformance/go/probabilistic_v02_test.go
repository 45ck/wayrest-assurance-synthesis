package conformance

import (
	"encoding/json"
	"fmt"
	"math/big"
	"os"
	"path/filepath"
	"testing"
)

func TestProbabilisticTraceFixtureV02(t *testing.T) {
	report, err := VerifyProbabilisticFixture(filepath.Join("..", "..", "fixtures", "science-compiler", "probabilistic-trace-distance-v0.2.json"))
	if err != nil {
		t.Fatal(err)
	}
	if report.Status != "DISTINGUISHED" {
		t.Fatalf("status = %s", report.Status)
	}
	if !equalStrings(report.Sequence, []string{"probe"}) {
		t.Fatalf("sequence = %v", report.Sequence)
	}
	if report.TotalVariation.Cmp(big.NewRat(1, 2)) != 0 {
		t.Fatalf("total variation = %s", report.TotalVariation.RatString())
	}
}

func TestMdpDelayedShieldFixtureV02(t *testing.T) {
	report, err := VerifyMdpShieldFixture(filepath.Join("..", "..", "fixtures", "science-compiler", "mdp-delayed-shield-v0.2.json"))
	if err != nil {
		t.Fatal(err)
	}
	if report.Status != "REPLACED" {
		t.Fatalf("status = %s", report.Status)
	}
	if report.ImmediateOnlyMutantRisk.Sign() != 0 {
		t.Fatalf("mutant risk = %s", report.ImmediateOnlyMutantRisk.RatString())
	}
	if report.ProposedRisk.Cmp(oneRat()) != 0 {
		t.Fatalf("proposed risk = %s", report.ProposedRisk.RatString())
	}
	if report.FallbackAction != "safe" || report.FallbackRisk.Sign() != 0 {
		t.Fatalf("fallback = %s/%s", report.FallbackAction, report.FallbackRisk.RatString())
	}
}

func TestCompleteTracePreservesIntermediateDifference(t *testing.T) {
	alphabet := []string{"step"}
	left, err := compileProbabilisticModel(ProbabilisticFixtureModel{
		ID:           "left",
		States:       []string{"start", "left", "end"},
		InitialState: "start",
		Observations: map[string]string{"start": "start", "left": "L", "end": "end"},
		Transitions: []ProbabilisticFixtureTransition{
			probTransition("start", "step", "left", 1, 1),
			probTransition("left", "step", "end", 1, 1),
			probTransition("end", "step", "end", 1, 1),
		},
	}, alphabet)
	if err != nil {
		t.Fatal(err)
	}
	right, err := compileProbabilisticModel(ProbabilisticFixtureModel{
		ID:           "right",
		States:       []string{"start", "right", "end"},
		InitialState: "start",
		Observations: map[string]string{"start": "start", "right": "R", "end": "end"},
		Transitions: []ProbabilisticFixtureTransition{
			probTransition("start", "step", "right", 1, 1),
			probTransition("right", "step", "end", 1, 1),
			probTransition("end", "step", "end", 1, 1),
		},
	}, alphabet)
	if err != nil {
		t.Fatal(err)
	}
	leftDistribution, err := probabilisticTraceDistribution(left, []string{"step", "step"})
	if err != nil {
		t.Fatal(err)
	}
	rightDistribution, err := probabilisticTraceDistribution(right, []string{"step", "step"})
	if err != nil {
		t.Fatal(err)
	}
	if distance := totalVariationBig(leftDistribution, rightDistribution); distance.Cmp(oneRat()) != 0 {
		t.Fatalf("complete-trace distance = %s", distance.RatString())
	}
}

func TestInvalidProbabilisticMassFailsClosed(t *testing.T) {
	_, err := compileProbabilisticModel(ProbabilisticFixtureModel{
		ID:           "bad",
		States:       []string{"start", "next"},
		InitialState: "start",
		Observations: map[string]string{"start": "start", "next": "next"},
		Transitions: []ProbabilisticFixtureTransition{
			probTransition("start", "probe", "start", 1, 3),
			probTransition("start", "probe", "next", 1, 3),
			probTransition("next", "probe", "next", 1, 1),
		},
	}, []string{"probe"})
	if err == nil {
		t.Fatal("invalid mass was accepted")
	}
}

func TestBoundedMdpMatchesExplicitPolicyEnumeration(t *testing.T) {
	const modelCount = 81
	const maxHorizon = 3
	for code := 0; code < modelCount; code++ {
		probabilities := decodeMdpProbabilities(code)
		model, err := compileMdpModel(makeExhaustiveMdpFixture(code, probabilities))
		if err != nil {
			t.Fatalf("compile model %d: %v", code, err)
		}
		for horizon := 0; horizon <= maxHorizon; horizon++ {
			minimum, _, err := mdpBoundedValues(model, horizon, mdpMinimum)
			if err != nil {
				t.Fatalf("minimum %d/%d: %v", code, horizon, err)
			}
			maximum, _, err := mdpBoundedValues(model, horizon, mdpMaximum)
			if err != nil {
				t.Fatalf("maximum %d/%d: %v", code, horizon, err)
			}
			oracleMinimum, oracleMaximum := enumerateMdpPolicies(probabilities, horizon)
			if minimum[model.initial].Cmp(oracleMinimum) != 0 {
				t.Fatalf("minimum model %d horizon %d: got %s want %s", code, horizon, minimum[model.initial].RatString(), oracleMinimum.RatString())
			}
			if maximum[model.initial].Cmp(oracleMaximum) != 0 {
				t.Fatalf("maximum model %d horizon %d: got %s want %s", code, horizon, maximum[model.initial].RatString(), oracleMaximum.RatString())
			}
		}
	}
}

func TestV02PublicJSONDocumentsParse(t *testing.T) {
	paths := []string{
		filepath.Join("..", "..", "schemas", "science-probabilistic-result-v0.2.schema.json"),
		filepath.Join("..", "..", "schemas", "science-mdp-shield-result-v0.2.schema.json"),
		filepath.Join("..", "..", "fixtures", "science-compiler", "probabilistic-trace-distance-v0.2.json"),
		filepath.Join("..", "..", "fixtures", "science-compiler", "mdp-delayed-shield-v0.2.json"),
	}
	for _, path := range paths {
		data, err := os.ReadFile(path)
		if err != nil {
			t.Fatalf("read %s: %v", path, err)
		}
		if !json.Valid(data) {
			t.Fatalf("invalid JSON: %s", path)
		}
	}
}

func probTransition(from, input, to string, numerator, denominator int64) ProbabilisticFixtureTransition {
	return ProbabilisticFixtureTransition{
		From:        from,
		Input:       input,
		To:          to,
		Probability: RationalJSON{Numerator: numerator, Denominator: denominator},
	}
}

func decodeMdpProbabilities(mutCode int) [4]*big.Rat {
	result := [4]*big.Rat{}
	for index := range result {
		switch mutCode % 3 {
		case 0:
			result[index] = zeroRat()
		case 1:
			result[index] = big.NewRat(1, 2)
		case 2:
			result[index] = oneRat()
		}
		mutCode /= 3
	}
	return result
}

func makeExhaustiveMdpFixture(code int, unsafeProbability [4]*big.Rat) MdpFixtureModel {
	transitions := make([]MdpFixtureTransition, 0, 8)
	for state := 0; state < 2; state++ {
		for actionIndex, action := range []string{"a", "b"} {
			unsafe := unsafeProbability[state*2+actionIndex]
			safe := subRat(oneRat(), unsafe)
			if safe.Sign() > 0 {
				transitions = append(transitions, mdpFixtureTransition(fmt.Sprintf("S%d", state), action, "S0", safe))
			}
			if unsafe.Sign() > 0 {
				transitions = append(transitions, mdpFixtureTransition(fmt.Sprintf("S%d", state), action, "S1", unsafe))
			}
		}
	}
	return MdpFixtureModel{
		ID:           fmt.Sprintf("mdp-%02d", code),
		States:       []string{"S0", "S1"},
		InitialState: "S0",
		UnsafeStates: []string{"S1"},
		Transitions:  transitions,
	}
}

func mdpFixtureTransition(from, action, to string, probability *big.Rat) MdpFixtureTransition {
	return MdpFixtureTransition{
		From:   from,
		Action: action,
		To:     to,
		Probability: RationalJSON{
			Numerator:   probability.Num().Int64(),
			Denominator: probability.Denom().Int64(),
		},
	}
}

func enumerateMdpPolicies(probability [4]*big.Rat, horizon int) (*big.Rat, *big.Rat) {
	if horizon == 0 {
		return zeroRat(), zeroRat()
	}
	policyCount := 1 << (2 * horizon)
	var minimum *big.Rat
	var maximum *big.Rat
	for policy := 0; policy < policyCount; policy++ {
		value := mdpPolicyProbability(probability, policy, 0, horizon)
		if minimum == nil || value.Cmp(minimum) < 0 {
			minimum = cloneRat(value)
		}
		if maximum == nil || value.Cmp(maximum) > 0 {
			maximum = cloneRat(value)
		}
	}
	return minimum, maximum
}

func mdpPolicyProbability(probability [4]*big.Rat, policy, state, remaining int) *big.Rat {
	if state == 1 {
		return oneRat()
	}
	if remaining == 0 {
		return zeroRat()
	}
	bitIndex := (remaining-1)*2 + state
	action := (policy >> bitIndex) & 1
	unsafe := probability[state*2+action]
	safe := subRat(oneRat(), unsafe)
	return addRat(unsafe, mulRat(safe, mdpPolicyProbability(probability, policy, 0, remaining-1)))
}
