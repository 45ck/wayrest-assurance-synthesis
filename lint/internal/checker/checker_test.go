package checker

import (
	"crypto/sha256"
	"encoding/hex"
	"encoding/json"
	"os"
	"path/filepath"
	"strings"
	"testing"
)

func digest(s string) string { h := sha256.Sum256([]byte(s)); return hex.EncodeToString(h[:]) }
func fixture(t *testing.T) (string, []byte, []byte) {
	t.Helper()
	root := t.TempDir()
	os.WriteFile(filepath.Join(root, "file.txt"), []byte("evidence"), 0600)
	c := Controls{Schema: "wayrest.lint.controls.v1", ApprovedStatuses: []string{"passed_local", "unverified"}, ApprovedKinds: []string{"test", "mutation", "model", "formal", "security", "review", "supply_chain", "physical"}, RequiredKinds: []string{"test", "mutation", "model", "formal", "security", "review", "supply_chain", "physical"}, MaxCandidateAuthority: "research_only"}
	r := Report{Schema: "wayrest.assurance.evidence.v1", Project: "synthetic", CandidateAuthority: "research_only", Source: []Artifact{{"file.txt", digest("evidence")}}, ResidualRisks: []string{"External authority not proven"}}
	for _, k := range c.RequiredKinds {
		r.Claims = append(r.Claims, Claim{ID: "TC14-" + k, Kind: k, Status: "unverified", Command: "test", Evidence: Artifact{"file.txt", digest("evidence")}, Assumptions: []string{"controlled test"}, Limitations: "not a production claim"})
	}
	cb, _ := json.Marshal(c)
	rb, _ := json.Marshal(r)
	return root, cb, rb
}
func edit(t *testing.T, body []byte, fn func(map[string]any)) []byte {
	t.Helper()
	m := map[string]any{}
	if err := json.Unmarshal(body, &m); err != nil {
		t.Fatal(err)
	}
	fn(m)
	out, _ := json.Marshal(m)
	return out
}
func TestValidLocalRecord(t *testing.T) {
	r, c, e := fixture(t)
	if err := CheckBytes(r, c, e); err != nil {
		t.Fatal(err)
	}
}
func TestRejectSelfCertification(t *testing.T) {
	r, c, e := fixture(t)
	bad := edit(t, e, func(m map[string]any) { m["production_qualified"] = true })
	if err := CheckBytes(r, c, bad); err == nil {
		t.Fatal("accepted self-certification")
	}
}
func TestRejectMissingFormal(t *testing.T) {
	r, c, e := fixture(t)
	bad := edit(t, e, func(m map[string]any) { a := m["claims"].([]any); m["claims"] = a[:len(a)-1] })
	if err := CheckBytes(r, c, bad); err == nil {
		t.Fatal("accepted missing obligation")
	}
}
func TestRejectChangedEvidence(t *testing.T) {
	r, c, e := fixture(t)
	os.WriteFile(filepath.Join(r, "file.txt"), []byte("tampered"), 0600)
	if err := CheckBytes(r, c, e); err == nil {
		t.Fatal("accepted evidence tamper")
	}
}
func TestRejectDuplicateClaims(t *testing.T) {
	r, c, e := fixture(t)
	bad := edit(t, e, func(m map[string]any) {
		a := m["claims"].([]any)
		a[1].(map[string]any)["id"] = a[0].(map[string]any)["id"]
	})
	if err := CheckBytes(r, c, bad); err == nil {
		t.Fatal("duplicate IDs accepted")
	}
}
func TestRejectWeakPolicy(t *testing.T) {
	r, c, e := fixture(t)
	bad := edit(t, c, func(m map[string]any) { m["allow_self_certification"] = true })
	if err := CheckBytes(r, bad, e); err == nil {
		t.Fatal("policy downgrade accepted")
	}
}
func TestRejectPathEscape(t *testing.T) {
	r, c, e := fixture(t)
	bad := edit(t, e, func(m map[string]any) {
		a := m["claims"].([]any)
		a[0].(map[string]any)["evidence"].(map[string]any)["path"] = "../other"
	})
	if err := CheckBytes(r, c, bad); err == nil {
		t.Fatal("path escape accepted")
	}
}
func TestRejectUnknownStatus(t *testing.T) {
	r, c, e := fixture(t)
	bad := edit(t, e, func(m map[string]any) { a := m["claims"].([]any); a[0].(map[string]any)["status"] = "CERTIFIED" })
	if err := CheckBytes(r, c, bad); err == nil {
		t.Fatal("unknown status accepted")
	}
}
func TestRejectUntrustedPhysicalPass(t *testing.T) {
	r, c, e := fixture(t)
	bad := edit(t, e, func(m map[string]any) {
		a := m["claims"].([]any)
		for _, x := range a {
			v := x.(map[string]any)
			if v["kind"] == "physical" {
				v["status"] = "passed_local"
			}
		}
	})
	err := CheckBytes(r, c, bad)
	if err == nil || !strings.Contains(err.Error(), "physical") {
		t.Fatalf("physical false pass not rejected: %v", err)
	}
}

func TestRejectDuplicateJSONKeys(t *testing.T) {
	r, c, e := fixture(t)
	broken := append([]byte(`{"production_qualified":true,`), e[1:]...)
	if err := CheckBytes(r, c, broken); err == nil {
		t.Fatal("duplicate JSON keys accepted")
	}
}
func TestRejectRemovedFoundationCategory(t *testing.T) {
	r, c, e := fixture(t)
	bad := edit(t, c, func(m map[string]any) {
		a := m["required_kinds"].([]any)
		kept := make([]any, 0, len(a))
		for _, v := range a {
			if v != "physical" {
				kept = append(kept, v)
			}
		}
		m["required_kinds"] = kept
	})
	if err := CheckBytes(r, bad, e); err == nil {
		t.Fatal("removal of physical gate accepted")
	}
}
