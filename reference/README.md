# Stateful continuity reference (C++20 + TLA+)

Scope: **synthetic model only**. This is a deliberately small second-language complement to the repository's Python possible-worlds code. It models the missing transition between an appraisal result and an actual action. It is **not** a deployed security gate.

## What is new

`continuity.hpp` implements a synthetic relying-party state machine with an independent **modelled** anchor for monotonic epoch, policy revision, issued request IDs, and ordered synthetic receipts. `continuity_test.cpp` tests the allowed and forbidden paths. `AuthorityContinuity.tla` specifies an independent finite-state abstraction with an intentionally broken local-only variant.

A ticket is only accepted when all model assumptions are satisfied: trusted appraisal says SUPPORTED, request and operation match the separate policy, the resource matches, the policy and revocation epochs are current, expiration has not passed, the clock has not moved back, and the anchor has not already recorded that request. Retry after a commit returns `AlreadyApplied` rather than executing another effect. Compromised or rolled-back local state does not reset the anchor.

## Commands

From repository root:

```sh
sh reference/test.sh
# if TLC jar is installed independently:
cd reference
java -jar /path/to/tla2tools.jar -config AuthorityContinuity.cfg AuthorityContinuity.tla
java -jar /path/to/tla2tools.jar -config AuthorityContinuityBroken.cfg AuthorityContinuity.tla  # EXPECT violation
```

The model files have **not** yet been parsed or checked by TLC in the initial research run; the environment had Java but not the TLC jar. No model-checking claim is made until the raw TLC logs are retained.

## Boundaries and counterexamples

1. EvidenceStatus is supplied by a caller. The prototype does not check its signer, digest, source identity, semantic correctness or binding to the request. A malicious caller can lie. Integrate only behind an independently qualified verifier and reject forged appraisals.
2. `Anchor` is an in-memory test double, not durable, tamper resistant, or external. Restarting both the local state and anchor loses history. The claim is conditional on anchor preservation and protection.
3. No actual effect, payment, physical action or network call occurs. Synthetic receipt creation is the only effect. External side effects require transactional/resource-side idempotency and independent reconciliation.
4. The caller supplies time. A monotonic recorded high-watermark detects **some** clock regressions, not a first-use forged timestamp or trusted time.
5. C++ type constraints are not remote authentication. `Ticket` is unforgeable only within this cooperative source-level program; memory-safety vulnerabilities, process compromise and serialization are outside scope.
6. The TLA+ abstraction excludes time, resource identity, numeric overflow, crash durability and proof origin. Its properties apply only to its specified transitions, not to this C++ implementation.
7. The policy's allowed operations are data-defined, but no human review of its meaning is performed. Complex or physical effects require reviewed semantic mapping.

## Evidence classes

- **Tested:** Twelve named synthetic test functions, a 1,500-request stress sequence, 32 concurrent attempts on the same ticket; C++20 with compiler flags in `test.sh`.
- **Negative control:** Run the same tests against a mutation that removes the ticket-epoch comparison; the revocation test must fail (see `research/continuity-evidence.md`).
- **Specified only:** TLA+ safety invariant and deliberate rollback mutant; not model checked in the initial run.
- **Not established:** cryptographic proof, hardware security, physical execution correctness, probabilistic failure rate, certification, code-to-model refinement, or scientific priority.

Sources: [RFC 9334](https://www.rfc-editor.org/rfc/rfc9334.html) (attester/verifier/relying-party separation), [Memoir](https://www.microsoft.com/en-us/research/publication/memoir-practical-state-continuity-for-protected-modules/) (state continuity), [Arguzz, USENIX Security 2026](https://www.usenix.org/conference/usenixsecurity26/presentation/hochrainer) (false assurance inside proof systems), [Wayrest prior-art report WEAR-TC-05](https://docs.google.com/document/d/1wL_ZCN48DVOOx8en2QylV1DF_gMFe-BgKpZryR6zDIo/edit) (comparators).
