// Package checker validates research evidence metadata against a declared policy.
// It does NOT attest to authenticity of its own config, test logs, or source.
package checker

import (
	"bytes"
	"crypto/sha256"
	"encoding/hex"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"os"
	"path/filepath"
	"regexp"
	"strings"
)

type Controls struct {
	Schema                 string   `json:"schema"`
	ApprovedStatuses       []string `json:"approved_statuses"`
	ApprovedKinds          []string `json:"approved_kinds"`
	RequiredKinds          []string `json:"required_kinds"`
	MaxCandidateAuthority  string   `json:"max_candidate_authority"`
	AllowSelfCertification bool     `json:"allow_self_certification"`
}
type Artifact struct {
	Path   string `json:"path"`
	SHA256 string `json:"sha256"`
}
type Claim struct {
	ID                             string   `json:"id"`
	Kind                           string   `json:"kind"`
	Status                         string   `json:"status"`
	Command                        string   `json:"command"`
	Evidence                       Artifact `json:"evidence"`
	Assumptions                    []string `json:"assumptions"`
	Limitations                    string   `json:"limitations"`
	ReviewerIndependentlyQualified bool     `json:"reviewer_independently_qualified"`
}
type Report struct {
	Schema              string     `json:"schema"`
	Project             string     `json:"project"`
	CandidateAuthority  string     `json:"candidate_authority"`
	ProductionQualified bool       `json:"production_qualified"`
	Source              []Artifact `json:"source"`
	Claims              []Claim    `json:"claims"`
	ResidualRisks       []string   `json:"residual_risks"`
}

// Parse every object to reject duplicate keys before decoding into typed values.
func uniqueObjectKeys(dec *json.Decoder) error {
	token, err := dec.Token()
	if err != nil {
		return err
	}
	delim, ok := token.(json.Delim)
	if !ok {
		return nil
	}
	switch delim {
	case '{':
		seen := make(map[string]bool)
		for dec.More() {
			kt, err := dec.Token()
			if err != nil {
				return err
			}
			k, ok := kt.(string)
			if !ok {
				return errors.New("object key must be string")
			}
			if seen[k] {
				return fmt.Errorf("duplicate JSON key %q", k)
			}
			seen[k] = true
			if err := uniqueObjectKeys(dec); err != nil {
				return err
			}
		}
		_, err = dec.Token()
		return err
	case '[':
		for dec.More() {
			if err := uniqueObjectKeys(dec); err != nil {
				return err
			}
		}
		_, err = dec.Token()
		return err
	default:
		return errors.New("unexpected closing JSON delimiter")
	}
}
func readStrict[T any](src []byte) (T, error) {
	var out T
	duplicateChecker := json.NewDecoder(bytes.NewReader(src))
	if err := uniqueObjectKeys(duplicateChecker); err != nil {
		return out, err
	}
	if _, err := duplicateChecker.Token(); !errors.Is(err, io.EOF) {
		return out, errors.New("trailing JSON after document")
	}

	d := json.NewDecoder(bytes.NewReader(src))
	d.DisallowUnknownFields()
	if err := d.Decode(&out); err != nil {
		return out, err
	}
	var other any
	if err := d.Decode(&other); !errors.Is(err, io.EOF) {
		return out, errors.New("unexpected trailing JSON")
	}
	return out, nil
}
func in(items []string, search string) bool {
	for _, x := range items {
		if x == search {
			return true
		}
	}
	return false
}

var idFormat = regexp.MustCompile(`^[A-Za-z0-9][A-Za-z0-9_.-]{2,127}$`)
var shaFormat = regexp.MustCompile(`^[a-f0-9]{64}$`)

// CheckBytes is pure with respect to file modifications; it only reads the specified root.
func CheckBytes(root string, controlBytes, reportBytes []byte) error {
	control, err := readStrict[Controls](controlBytes)
	if err != nil {
		return fmt.Errorf("control JSON: %w", err)
	}
	r, err := readStrict[Report](reportBytes)
	if err != nil {
		return fmt.Errorf("evidence JSON: %w", err)
	}
	if control.Schema != "wayrest.lint.controls.v1" || r.Schema != "wayrest.assurance.evidence.v1" {
		return errors.New("unknown schema version")
	}
	if control.AllowSelfCertification || control.MaxCandidateAuthority != "research_only" {
		return errors.New("candidate policy cannot confer assurance authority")
	}
	if !in(control.ApprovedStatuses, "unverified") {
		return errors.New("mandatory unverified status absent")
	}
	// A candidate-controlled file cannot remove foundational gate categories.
	for _, required := range []string{"test", "mutation", "model", "formal", "security", "review", "supply_chain", "physical"} {
		if !in(control.ApprovedKinds, required) || !in(control.RequiredKinds, required) {
			return fmt.Errorf("candidate policy removed foundational gate %q", required)
		}
	}
	if r.ProductionQualified || r.CandidateAuthority != "research_only" {
		return errors.New("production/certification claim requires external protected authority")
	}
	if r.Project == "" || len(r.Source) == 0 || len(r.Claims) == 0 || len(r.ResidualRisks) == 0 {
		return errors.New("missing project, source, claims or residual risks")
	}
	uniquePaths := make(map[string]bool)
	for _, a := range r.Source {
		if err := verifyArtifact(root, a); err != nil {
			return fmt.Errorf("source %s: %w", a.Path, err)
		}
		if uniquePaths[a.Path] {
			return fmt.Errorf("duplicate source %s", a.Path)
		}
		uniquePaths[a.Path] = true
	}
	seen := make(map[string]bool)
	kinds := make(map[string]bool)
	for _, c := range r.Claims {
		if !idFormat.MatchString(c.ID) || seen[c.ID] {
			return fmt.Errorf("invalid or duplicate claim id %q", c.ID)
		}
		seen[c.ID] = true
		kinds[c.Kind] = true
		if !in(control.ApprovedKinds, c.Kind) || !in(control.ApprovedStatuses, c.Status) {
			return fmt.Errorf("%s invalid category/status", c.ID)
		}
		if c.Command == "" || strings.TrimSpace(c.Limitations) == "" || len(c.Assumptions) == 0 {
			return fmt.Errorf("%s incomplete test contract", c.ID)
		}
		if err := verifyArtifact(root, c.Evidence); err != nil {
			return fmt.Errorf("%s evidence: %w", c.ID, err)
		}
		if c.ReviewerIndependentlyQualified {
			return fmt.Errorf("%s self-reported external qualification is prohibited", c.ID)
		}
		if (c.Kind == "formal" || c.Kind == "review" || c.Kind == "physical") && c.Status == "passed_local" {
			return fmt.Errorf("%s local run cannot establish %s qualification", c.ID, c.Kind)
		}
	}
	for _, kind := range control.RequiredKinds {
		if !kinds[kind] {
			return fmt.Errorf("missing required gate %s", kind)
		}
	}
	for _, risk := range r.ResidualRisks {
		if strings.TrimSpace(risk) == "" {
			return errors.New("blank residual risk")
		}
	}
	return nil
}
func verifyArtifact(root string, a Artifact) error {
	if a.Path == "" || filepath.IsAbs(a.Path) || filepath.Clean(a.Path) != a.Path || strings.HasPrefix(a.Path, "..") || !shaFormat.MatchString(a.SHA256) {
		return errors.New("invalid path/hash")
	}
	absRoot, err := filepath.Abs(root)
	if err != nil {
		return err
	}
	p := filepath.Join(absRoot, a.Path)
	real, err := filepath.EvalSymlinks(p)
	if err != nil {
		return err
	}
	rel, err := filepath.Rel(absRoot, real)
	if err != nil || rel == ".." || strings.HasPrefix(rel, ".."+string(filepath.Separator)) {
		return errors.New("artifact resolves outside repository")
	}
	body, err := os.ReadFile(p)
	if err != nil {
		return err
	}
	sum := sha256.Sum256(body)
	if hex.EncodeToString(sum[:]) != a.SHA256 {
		return errors.New("sha256 mismatch")
	}
	return nil
}
func CheckPaths(root, controlsPath, evidencePath string) error {
	c, err := os.ReadFile(controlsPath)
	if err != nil {
		return err
	}
	r, err := os.ReadFile(evidencePath)
	if err != nil {
		return err
	}
	return CheckBytes(root, c, r)
}
