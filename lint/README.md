# Lint the assurance **claims**, not merely the code

## One command

```
sh lint/local.sh
```

Local gate checks: all Go sources with `gofmt`, `go vet`, race-enabled tests (including malformed-evidence negative controls); all repository shell syntax; complete GCC and Clang reference tests; source mutants that must fail for the expected assertion; independent bounded abstract models with deliberate negative worlds; GCC/ASan/UBSan; GCC `-fanalyzer`; claim, evidence, and source hashes with a standard-library-only Go verifier. Use `go run ./lint/cmd/assurancelint -root .` to check the record without rerunning code.

The **release gate** is `sh lint/release.sh`. It intentionally exits with status 3 even after a successful local suite, because the candidate has no independent WEAR qualification. `TLC_JAR` and `TLC_SHA256` must be separately provided and approved to run official model checking. No executable simulates a TLC success.

## Defence in depth, without false assurance

| Gate | What it checks | What it cannot prove |
|---|---|---|
| Format/parser/compiler | Syntax, warnings, selected static diagnostics | Semantics, absence of all undefined behaviour |
| Executable negative tests | Known-bad inputs and source mutants | Completeness of the threat model |
| Independent models | Abstract finite-state safety counterexamples | Executable refinement without trace correspondence |
| Evidence linter | Typed records, required categories, local hash equality, no self-certification | That the candidate controls or logs are authentic; a reviewer must source controls externally |
| Supply-chain checks | Requires explicit status and evidence | This offline suite does not reproduce a trusted build or run OpenSSF Scorecard |
| Formal tool gate | Explicit `UNVERIFIED` if the pinned checker is missing | Qualifying proof model, compiler or trusted CPU |
| Physical outcome gate | Explicit `UNVERIFIED` until independently measured | Real-world exactly-once effects |

The local `lint/controls.json` is **candidate-controlled data**. A release relying party must compare it with an independently protected WEAR policy and authenticate all inputs. The Go linter hard-blocks removals of fundamental gate categories, but this does not make the linter's binary, its supply chain or the candidate repository a trust root.

`schemas/assurance-evidence.schema.json` is a declarative interchange schema; the Go verifier implements a conservative, project-specific subset plus cross-file SHA-256 checks, duplicate-key rejection and controlled vocabulary checks. This is not a claim of complete JSON Schema specification conformance.

References: [NIST SSDF SP 800-218](https://csrc.nist.gov/pubs/sp/800/218/final), [SLSA v1.2 provenance](https://slsa.dev/spec/v1.2/build-provenance), [IETF RATS RFC 9334](https://www.rfc-editor.org/rfc/rfc9334.html), [OpenSSF Scorecard](https://scorecard.dev/), [TLA+ TLC](https://github.com/tlaplus/tlaplus).

### Unexecuted tools

This environment does not have a qualified `tla2tools.jar`, `shellcheck`, `clang-tidy`, an external verifier, or a real remote authority/witness. Mark these `UNVERIFIED` rather than treating their absence as a pass. No paid hosted CI is enabled by this research change.
