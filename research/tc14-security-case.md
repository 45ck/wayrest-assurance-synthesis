# WEAR-TC-14 — Authority boundary repairs and a layered assurance lint protocol

Date: 14 December 2026, Australia/Sydney. Status: research implementation; **no production assurance or release approval**.

## Claim

The specific TC-13 counterexamples are now either rejected at the synthetic relying-party interface or exposed as an explicit unknown outcome. This is an implementable, falsifiable improvement over the pinned TC-12 baseline. It does **not** prove trusted time, physical truth, external ledger integrity, threshold trust, fault independence or comprehensive security.

## Before and after (exact research scope)

| Defect | Defective TC-12 behaviour | TC-14 synthetic enforcer | Residual risk |
|---|---|---|---|
| TC13-CLOCK | Caller passes `now=11` even when real time is represented as beyond expiry. | Request API has no `now` parameter; an injected relying-party time interval that is missing, malformed or overlaps expiry is denied. | The time provider could be malicious or unqualified. |
| TC13-KEY | Reopening the store with a new public key accepts that key. | A stored signer role pin and independently checked receipt snapshot reject a different signer on restart. | Hostile replacement of BOTH store and witness remains feasible; no protected rotation/root is qualified. |
| TC13-REVOKE | Raw `revoke(now)` had no actor authentication. | Signing wrapper needs separate revoked-epoch/scope-bound Ed25519 revoker signature. | Raw test fixture remains callable; no OS isolation or remote service authentication. |
| TC13-COHERENT | Modified receipt ID preserves count and allows synthetic replay. | Independent test witness binds exact receipt history, and the signed wrapper will not accept after a mismatch. | The test witness is in-memory and update is not atomic with SQLite. |

A new exception path is explicit: if the SQLite effect commits but witness advancement fails, result is `UnknownEffect`, and subsequent requests fail closed until manual reconciliation. This is not operational recovery and must not be counted as successful delivery.

## Verification protocol

1. Run the TC13 red-team harness against the pinned TC12 source. The harness logs four **EXPECTED-UNSAFE** cases; these are observed unsafe outcomes, not a pass against a security requirement.
2. Run `sh reference/test-signed.sh` on TC14 source. The new tests deny expired/missing/ambiguous time readings, wrong approver/revoker, replaced signing keys, stale epochs, altered signatures, forged revocations and coherent receipt tampering.
3. Run the old resource-side crash/rollback and split-brain counterexample suites unchanged. They must continue to expose unsafe worlds rather than be silently suppressed.
4. Mutation-test code at the relevant guards. Disable signature, epoch, key pin, BOTH expiry layers or revocation signature, then require the exact corresponding regression to fail. No broken mutations are committed.
5. Run the Go evidence linter with strict JSON parsing, duplicate-key checks, SHA-256 paths, mandatory gate categories and explicit `UNVERIFIED` external controls. Retain its malformed-input negative tests.
6. Use `sh lint/local.sh` for local executable checks, then `sh lint/release.sh` to refuse self-certification and demand externally qualified TLC/review/provenance/physical evidence.

## Why linter output is not proof

The compiler checks only syntax and selected diagnostics. A unit test proves only the observed input/output relation. A model checker proves a property of the specified transition relation within its assumptions. A signature proves authenticity relative to an already trusted key, not truth of the statement. A SQLite integrity check checks internal storage consistency, not hostile-history integrity. A source hash detects changes relative to a reference, not whether the reference was trusted. A self-authored evidence record cannot confer release authority. Each claim therefore includes its owner, subject, environment, assumptions, evidence and limitation.

## Remaining highest-risk work

- **Independent origins**: independently secured clock, policy and signer roles, protected initial provisioning, authenticated root rotation and revocation. If an entity controls every provider, the separation is nominal.
- **Shared fault roots**: prove or bound real independence of signer, clock, witness, reviewer and release operator, including their build/deployment/toolchain chains.
- **Coordinated effects**: receiver-side idempotency or transactional semantics across independently failing external systems. Snapshot rollback, split brain, lost acknowledgment and external effect-before-receipt remain counterexamples.
- **Recovery**: authenticated and externally witnessed reconciliation, error budgets, safe degraded mode, manual fallback and measured liveness. The present candidate can deny actions indefinitely.
- **Provenance**: reproduce all code and formal evidence from immutable digests with an external verifier; choose explicit revision and independent proof kernel. `TLC` has not run in this environment.
- **Reality**: controlled external measurement of physical outcomes and error rates, not inferred from software receipts.
- **Supply chain**: dependency lockfile/SBOM, vulnerability scan, qualified toolchain, SLSA v1.2 build provenance and source-signing review; no claims of conformant status made.
- **Commercial baseline**: at equal requirements, measure incremental false-accept reduction, throughput, recovery time, operator effort and cost against a single SQL idempotency system and managed-release baseline.

## Standards and prior art

- NIST SP 800-218 SSDF: https://csrc.nist.gov/pubs/sp/800/218/final
- SLSA v1.2 provenance: https://slsa.dev/spec/v1.2/build-provenance
- IETF RFC 9334 RATS: https://www.rfc-editor.org/rfc/rfc9334.html
- OpenSSF Scorecard: https://scorecard.dev/
- TLA+/TLC: https://github.com/tlaplus/tlaplus
- TC-13 private audit and reproduction: https://docs.google.com/document/d/1omNARGvzXAS6KTHcS11gToR2VX4a5ERNDiUCa2okLF4/edit
- TC-12 research PR (draft): https://github.com/45ck/wayrest-assurance-synthesis/pull/1

No real-world authorization, remote action, credential change, signing authority or production control was used. All keys are ephemeral and local to tests.
