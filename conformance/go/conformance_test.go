package conformance

import (
	"encoding/json"
	"fmt"
	"os"
	"path/filepath"
	"strconv"
	"testing"
)

func TestProductStateFixture(t *testing.T) {
	report, err := VerifyFixture(filepath.Join("..", "..", "fixtures", "science-compiler", "product-state-false-equivalence.json"))
	if err != nil {
		t.Fatal(err)
	}
	if report.Status != Distinguished {
		t.Fatalf("status = %s, want %s", report.Status, Distinguished)
	}
	if !equalStrings(report.Sequence, []string{"advance", "reveal"}) {
		t.Fatalf("sequence = %v", report.Sequence)
	}
	if !report.DirectEnumerationMatch {
		t.Fatal("direct enumeration did not agree")
	}
	if !report.MutantFalseEquivalent {
		t.Fatal("mutant did not reproduce false equivalence")
	}
}

func TestMissingTransitionIsInconclusive(t *testing.T) {
	report, err := VerifyFixture(filepath.Join("..", "..", "fixtures", "science-compiler", "missing-transition-inconclusive.json"))
	if err != nil {
		t.Fatal(err)
	}
	if report.Status != Inconclusive {
		t.Fatalf("status = %s, want %s", report.Status, Inconclusive)
	}
	if !equalStrings(report.Sequence, []string{"probe"}) {
		t.Fatalf("sequence = %v", report.Sequence)
	}
}

func TestPublicJSONDocumentsParse(t *testing.T) {
	paths := []string{
		filepath.Join("..", "..", "schemas", "science-model-v0.1.schema.json"),
		filepath.Join("..", "..", "schemas", "science-result-v0.1.schema.json"),
		filepath.Join("..", "..", "fixtures", "science-compiler", "product-state-false-equivalence.json"),
		filepath.Join("..", "..", "fixtures", "science-compiler", "missing-transition-inconclusive.json"),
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

func TestCompleteTwoStateUniverseMatchesDirectEnumeration(t *testing.T) {
	const modelCount = 64
	models := make([]*compiledModel, modelCount)
	for code := range modelCount {
		model, err := compileModel(makeTwoStateModel(code))
		if err != nil {
			t.Fatalf("compile model %d: %v", code, err)
		}
		models[code] = model
	}

	checked := 0
	for leftCode, left := range models {
		for rightCode, right := range models {
			result, err := Compare(left, right)
			if err != nil {
				t.Fatalf("compare %d/%d: %v", leftCode, rightCode, err)
			}
			sequence, found, err := BruteForceWitness(left, right)
			if err != nil {
				t.Fatalf("enumerate %d/%d: %v", leftCode, rightCode, err)
			}
			switch result.Status {
			case Distinguished:
				if !found || !equalStrings(sequence, result.Sequence) {
					t.Fatalf("%d/%d: search %v, direct %v, found=%v", leftCode, rightCode, result.Sequence, sequence, found)
				}
			case Equivalent:
				if found {
					t.Fatalf("%d/%d: equivalent search but direct witness %v", leftCode, rightCode, sequence)
				}
			default:
				t.Fatalf("%d/%d: complete models returned %s", leftCode, rightCode, result.Status)
			}
			checked++
		}
	}
	if checked != 4096 {
		t.Fatalf("checked %d pairs", checked)
	}
}

func makeTwoStateModel(code int) Model {
	transitions := code >> 2
	return Model{
		ContractVersion: "0.1",
		ID:              fmt.Sprintf("model-%02d", code),
		Version:         "1",
		States:          []string{"S0", "S1"},
		InitialState:    "S0",
		Alphabet: []Intervention{
			{ID: "a", Permission: "permitted", Cost: unitCost()},
			{ID: "b", Permission: "permitted", Cost: unitCost()},
		},
		Observations: map[string]Observation{
			"S0": knownString(strconv.Itoa(code & 1)),
			"S1": knownString(strconv.Itoa((code >> 1) & 1)),
		},
		Transitions: []Transition{
			{From: "S0", Input: "a", Status: "known", To: fmt.Sprintf("S%d", transitions&1)},
			{From: "S0", Input: "b", Status: "known", To: fmt.Sprintf("S%d", (transitions>>1)&1)},
			{From: "S1", Input: "a", Status: "known", To: fmt.Sprintf("S%d", (transitions>>2)&1)},
			{From: "S1", Input: "b", Status: "known", To: fmt.Sprintf("S%d", (transitions>>3)&1)},
		},
	}
}

func knownString(value string) Observation {
	return Observation{Status: "known", Value: json.RawMessage(strconv.Quote(value))}
}

func unitCost() map[string]Rational {
	return map[string]Rational{"steps": {Numerator: 1, Denominator: 1}}
}
