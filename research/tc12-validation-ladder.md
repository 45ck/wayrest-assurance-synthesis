# TC-12 — Evidence ladder and real-world experiments

This is a research plan, not a new international standard or claimed certification. Levels are non-substitutable: a higher simulated level does not automatically prove a lower real-world obligation.

| Level | Mechanism | Required proof artifact | Current result | Disqualifying finding |
|---|---|---|---|---|
| E0 — Defined claim | ISO/IEC/IEEE 29148 acceptance, subject/operation identity | Reviewed requirement and named threat/fault model | Draft | Ambiguous or untestable wording |
| E1 — Semantic consistency | Four-valued status, source claims, contradiction | Complete typed logic and explicit unknown | TC11 only, bounded | Inconsistent means pass |
| E2 — Independent abstract verification | TLA+/TLC + secondary semantics | Reproducible check with correct/broken configs, negative trace | C++ bounded 15/190-state explorations; TLC not run | Broken config passes or checker shares defect |
| E3 — Executable falsification | Two independently specified implementations, property/mutation | Failing known-bad binary; passing fixed binary; stored trace | Two checked mutations; 1400 generated steps | Negative control does not fail for reason stated |
| E4 — Process resilience | Real persistent store, crash/restart, concurrency, durable identity | Native logs and atomic receipt/effect measurements | Local SQLite runs; 20 processes; 3 `_exit` crashes | Accepted same-resource duplicate or silent reset |
| E5 — Infrastructure resilience | Separated stores, network partitions, real monotonic root, hostile restore | Repeated runs with isolated key/clock/admin failure | Not established; rollback and split brain currently fail | Same request applied twice across partition |
| E6 — Physical/remote fact | Independent measurement, calibration and causal linkage | Trusted reference instrument, false positive/negative estimates | Not established | Signed receipt with absent physical effect |
| E7 — External qualification | Independent review, reproducible package, chosen standard profile | Signed review, reproduced measurements, field deployment decision | Not established | Conflict of interest or unaudited dependency |

## Cross-domain design constraints

A signature authenticates a message under a known key; it does not verify the correctness of the claimed observation. A persistent SQLite store provides on-host transactional behavior, not rollback resistance against the administrator or power-loss certification. A quorum only adds assurance if its fault domains are **genuinely** distinct. Any authority system must distinguish invalid, stale, missing, refuted, inconsistent, unsupported and already-committed outcomes.

Design an *assurance dependency graph* keyed to requirement, artifact hash, policy revision, signing key identifier, observation age, and external fault root. Recompute the graph when any node expires or is contradicted. Preserve rejected evidence and counterexamples; never recycle it as a silent positive. Choose verification work via an independently checked optimisation plan with explicit cost, latency and residual risk. The planner must not grant its own authority or waive its own findings.

## Proposed experiments (preregister before the run)

H1. **Policy binding:** edited subject, operation, effect digest, epoch, revision or expiry cannot be accepted by the signed relying party. Test with independently generated adversarial inputs and wrong keys. Current synthetic tests support the narrow form.

H2. **At-most-once local effect:** for each request ID, after any allowed sequence of process-exit faults, the resource-side counter and receipt count agree and increase at most once. Test cross-process contention, crash after each SQLite statement, and different `synchronous` modes on isolated fixtures. Do not declare power-loss durability without hardware tests.

H3. **Rollback detection:** restore a file snapshot at multiple checkpoints; if a genuinely external monotonic anchor is present, the relying party detects the restoration before a second irreversible effect. The current stand-alone SQLite variant fails this requirement.

H4. **Split-brain denial:** with two partitions, at most one side can commit during an unresolvable conflict, or both explicitly choose a safe degraded read-only mode. Current two-store baseline fails. Verify the stated availability loss.

H5. **External exactly-once semantics:** compare an idempotency-aware receiver, an external-effect-first agent, an external-effect-last agent, and a transactional outbox with replayed crash/ack-loss sequences. Measure actual external outcome and model-observation agreement, not only receipts. Current simple external-first/last baselines fail.

H6. **Independent evidence:** test fake but properly signed evidence, provider collusion, shared administrator key, common compromised clock and shifted data distribution. Report false support against a holdout reference, not signatures alone.

H7. **Verifier regressions:** mutation-test canonical encodings, accepted algorithms, public-key roles and output claims. Use an independent crypto implementation in a separate language or environment and compare edge cases. Current OpenSSL-only results do not qualify the crypto verifier.

H8. **Resource realism:** measure end-to-end latency, throughput and recovery at fixed error budgets and compare with a trivial SQL idempotency key and native external provider's idempotency API. Reject added complexity if it does not improve a required guarantee.

## Primary measures and evidence quality

Report `unsafe_accept_count/attempted_unsafe_cases`, `duplicate_real_effects/approved_unique_ids`, `lost_real_effects/approved_unique_ids`, `false_denials/eligible_actions`, recovery time after crash, p50/p95/p99 latency, CPU/RAM, storage durability conditions and cost per 10,000 decisions. Report stratified confidence or uncertainty where the study supports them, not a generic percentage from synthetic simulations. For unobserved catastrophic faults, a zero count is not a zero-risk estimate. Fix the experimental protocol before observing the held-out outcomes.

Preserve the shortest known-bad trace and a machine-readable manifest. Run independent and candidate verifiers against the same event sequence; require a different implementation or proof kernel. For any external standard, name its exact edition, obligations selected and checks performed; do not use the standard's title as an evidence substitute.
