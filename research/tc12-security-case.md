# WEAR-TC-12 — Where exactly-once guarantees end

14 December 2026 · Public reproducible research candidate · Not production-qualified

## Claim and falsification target

**Claim (narrow):** When a single SQLite resource stores a request receipt and a synthetic effect in the **same committed transaction**, then, under SQLite's stated transactional and filesystem assumptions, application-process crashes, retries, and concurrent local writers need not duplicate that synthetic effect. The resource must verify a protected request identity and operation policy, and it must not silently create a new authority store when an expected store is absent. An independent signing-key verifier can reject forged or altered tickets within the declared public-key and role assumptions.

**Disproof target:** find an operation sequence in which the durable receipt says an action is applied but the local synthetic effect is absent, duplicated, or applied against an invalid ticket. Test restarts, killed writers, competing processes, altered signatures, old epochs, wrong operations, time rollback and inconsistent local accounting. Then challenge the model by moving the effect outside the transaction, rolling the authority back, or dividing it into two independent writers.

The experiment is **not** proof that any human, machine, bank or cloud provider completed an external action. The output is not an authority token, certificate or deployment gate.

## Source-derived precedents (not Wayrest inventions)

- SQLite documents its ACID guarantees and the difference between WAL `synchronous=FULL` and `NORMAL`: https://www.sqlite.org/transactional.html ; https://www.sqlite.org/pragma.html ; https://www.sqlite.org/wal.html . WAL does **not** work on multiple machines over a network filesystem: local writer serialization is not distributed consensus.
- The RATS architecture (RFC 9334) separates evidence, verifier, appraisal policy, attestation result, trust anchor and relying party, including freshness/nonce limitations: https://www.rfc-editor.org/rfc/rfc9334.html . A signature is evidence of origin under an assumed key, not proof that the signed claim is true.
- The ACM research on online event processing explicitly distinguishes exactly-once managed state from external effects requiring coordination or idempotence: https://doi.org/10.1145/3317287.3321612 .
- TLA+ TLC models finite transition systems and must be run independently of a code-level test: https://docs.tlapl.us/using%3Atlc%3Astart . The TC11 TLA+ file remains an **unchecked proposal** in this environment.
- Cedar (https://github.com/cedar-policy/cedar), OPA (https://github.com/open-policy-agent/opa), Sigstore (https://github.com/sigstore/cosign), TUF (https://github.com/theupdateframework/python-tuf), Pacti (https://github.com/pacti-org/pacti), Tamarin (https://github.com/tamarin-prover/tamarin-prover) and Witness (https://github.com/in-toto/witness) remain external comparators requiring licence and build qualification. No source from these projects was copied into the experiment.

## Architecture and assumptions

System boundaries: **(1)** an evidence evaluator/signer that may authorise a request; **(2)** an Ed25519 relying-party verifier that owns a pre-provisioned public key; **(3)** a single resource-side SQLite store that transactionally applies a synthetic effect and stores an idempotency receipt; **(4)** a separately controlled, real-world observer, not yet built.

The `Resource` class tests the transaction and is not an authenticated entry point. The `SignedResource` wrapper is a research-only signature-enforcing entry point: it checks a length-delimited, domain-separated canonical message for the exact request ID, resource, operation, effect digest, authority epoch, policy revision, issue time and expiry. Test keys are generated in memory; no private key is committed. The caller-controlled `prechecked` Boolean is deliberately ignored by the signed wrapper. The protected permission set is independently read from the store.

A1: Signing keys are independent of untrusted applicants; a correct public key is pinned outside the request. **Untested in production.**

A2: Signer performs a correct appraisal of genuine current evidence and signs only approved requests. **Not implemented.**

A3: Resource data, policy, epoch, time and receipt store are not rolled back, replaced or jointly compromised by the applicant. **Counterexample shows failure if this is false.**

A4: The synthetic effect and receipt are in one SQLite transaction with a working filesystem and SQLite implementation. **Process-crash and data-integrity tests run; hardware/power-loss testing unperformed.**

A5: All decisions for a given resource share one serializable authority; independent writers can observe the same committed history. **Counterexample shows failure when two independent stores both act.**

A6: The clock passed by the caller is trustworthy and monotonic. The implementation detects an observed rollback and quarantines. **Authenticity of the clock is unproved.**

A7: A committed synthetic counter increment is not presented as a physical outcome. External effects need a resource-side idempotency protocol, a transaction spanning both parties, or independently reconciled compensation. **Not implemented.**

## Observed negative and positive evidence

Run `sh reference/test-all.sh` from repository root. It runs inherited TC11 checks, SQLite crash/concurrency tests, signed-ticket tests, 1,400 deterministic differential operations against a separately coded reference model, an independent atomicity-boundary state explorer and two source mutations.

- **Crash points:** after receipt insert, after synthetic effect update, and immediately after commit; `_exit` simulates process termination without destructors. Two pre-commit crashes roll back both staged changes; the post-commit crash leaves both durable and a retry is recognised as a duplicate. This does **not** simulate power being removed from the storage controller.
- **20 child processes:** competing `BEGIN IMMEDIATE` transactions on the same host produced one application and 19 idempotent acknowledgements.
- **Persistent restart:** revocation epochs and receipt counts persisted across process exits.
- **1400 differential steps:** 307 were new accepted synthetic effects under the deterministic generated workload; a separately authored model predicted each state. This is sampled behavioral testing, not exhaustive software verification.
- **Signature checks:** correct Ed25519 signed requests were accepted. Wrong key, changed scope, tampered signature, missing signature, stale epoch and forged requests were denied by the signed wrapper. OpenSSL is itself an unqualified external dependency here.
- **M1 mutant:** deliberately bypassing verification of the Ed25519 signature caused the wrong-digest regression to fail for the expected assertion.
- **M2 mutant:** deliberately bypassing the epoch comparison caused the stale-revocation test to fail for the expected assertion.
- **Independent bounded exploration:** the atomic local boundary produced no duplicate under the specified transitions (15 reachable abstract states). The unprotected external-first, external-last and split-brain models produced counterexamples; these are real failures of the weaker models, not validated production exploits.
- **Authority rollback:** the old SQLite image can be copied back and a previously applied request can be accepted a second time. A local SQLite DB is therefore **not sufficient** as a rollback-resistant root of truth.

See native logs in `research/raw/tc12-*`; include compiler version, commands and source hashes when promoting a finding to private WEAR. Expected red-team failure is distinguished from success: *the broken design must fail* for the stated invariant.

## Counterexample: external-side-effect impossibility boundary

Consider an irreversible effect outside the database and an application process that might crash after the effect, before the receipt, or after the receipt, before the effect. If the durable local observation is indistinguishable between an execution in which the effect occurred and one in which it did not, a recovery decision cannot both (a) always retry without duplicates and (b) never skip an effect. Retrying duplicates one history; suppressing retries loses an effect in the other. This is a restricted indistinguishability argument, not an original theorem about every possible distributed protocol. Remote receiver idempotency, a shared transactional resource or reconciliation alters the assumptions and can change the result.

The four independent counterexamples are:

1. `begin -> external effect -> crash -> retry -> external effect`: duplicate external effect.
2. `begin -> record commit -> crash`: receipt exists but external effect absent.
3. `replica A commit -> replica B commit`: distinct uncoordinated stores each apply the same request.
4. `snapshot store -> apply -> restore store -> apply`: local rollback protection disappears if the source of authority is rolled back.

## Security and interpretation boundaries

- `SignedResource` has no verified role hierarchy, trust-anchor rotation, real revocation list, replay-resistant distributed clock, or verified evidence-to-claim relationship.
- User-supplied time, policy and bootstrap must be administered outside the untrusted request. An attacker able to replace the trusted database or signing key has crossed an assumed trust boundary.
- The direct `Resource::apply` method is a synthetic test API. Integrators must not expose it as a security endpoint or claim its `prechecked` flag authenticates approval.
- Other process threads must use separate SQLite connections; a shared connection across competing threads is not tested as a transactional boundary.
- SQLite `synchronous=FULL` in WAL uses the VFS synchronisation behavior. We have **not** independently tested actual controller flushes or sudden power loss. A single-host test cannot establish geographic independence.
- Neither the referenced TLA+ specification nor the C++ state explorer proves that the production cryptographic code is correct; no source-to-spec refinement proof is established.
- A model's successful invariants are conditional on its transitions and fault assumptions. Vacuity, common-mode failures and interface bugs can survive a passing model.

## Research outcome and falsification gates

**Acceptable conclusion today:** a specific resource-side atomicity strategy survived these local tests and two deliberately defective mutations, while four concrete out-of-bound cases refute a universal exactly-once claim.

**Reject any broad claim** if it says cryptography proves factual truth, SQLite is a cross-site consensus protocol, signing an appraiser result substitutes for an independently reviewed policy, or a passed abstract model qualifies the real hardware.

**Next independent discriminator:** construct an off-host single-writer authority with independent administration, verify current policy and epoch against a separate immutable observation channel, and introduce controlled network partitions. Reproduce a case in which a worker crashes after receiving a real resource acknowledgement but before persisting its own response. Compare no-retry, at-least-once, idempotent-resource and transactional-outbox variants with the same fault schedule.

**Next scientific study:** pre-register tested fault strata and a held-out challenge set. Compare the system against OPA/Cedar policy-only, a simple SQL idempotency key, and independent receipt/observer baselines. Report false acceptance, false denial, duplicate effects, lost effects, recovery time, p95 latency, synchronisation cost, reviewer effort and source-claim traceability. A fair study can conclude that a simpler architecture is better.

**Standards mapping (application, not conformance):** use ISO/IEC/IEEE 29148:2018 to state reviewed requirements and traceable acceptance; RFC 9334 to distinguish attestation roles and result freshness; WEAR-SV-01 to separate assumption, mechanised property, measured outcome, and external review. No certification or standards-conformance claim is made.

## TC12-R1: real defect found by differential testing and repaired

During the first 1,400-step generated run after adding deployment realm binding, the independent model reported `expected Denied; actual AlreadyApplied` at seed 0, step 99. The defect was a **cross-realm idempotency information leak**: the SQLite implementation queried the applied-request ID **before** checking whether the request belonged to the protected realm. This did not duplicate the synthetic effect but revealed that a request ID existed on the other side of the realm boundary.

The shortest reproduction is: (1) create realm A; (2) apply request `r` for realm A; (3) submit the same request ID and digest but claim realm B; (4) the defective implementation responds `AlreadyApplied` instead of `Denied`.

A named regression asserting denial was run against the defective implementation and **failed with assertion exit 134 for exactly that check** (`research/raw/tc12-realm-defect-before.txt`). The code was repaired by moving protected realm/subject checking ahead of all idempotency lookup. The identical regression passed after the fix (`research/raw/tc12-realm-defect-after.txt`), and the independent differential workload completed 1,400 steps without another mismatch. The revised generated fixture now has 307 accepted new effects instead of the previous 314 because some mismatched-realm requests are correctly denied. This is a regression-tested software defect repair, not a formal verification of information-flow noninterference.
