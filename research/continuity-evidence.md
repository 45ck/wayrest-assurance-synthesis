# WEAR-TC-11 — Synthetic state-continuity evidence

Date: 2026-12-14 (Australia/Sydney). Scope: *local research candidate, not production qualification*.

## Failure visible to a user

An action appears to execute twice when a local database or local state has been restored after the first execution. A separate, protected and monotonic relying-party record must prevent issuing a second application receipt for the same exact request.

## Experiment and reproducibility

Toolchain: C++20, GCC on Linux x86_64, Java installed but TLC jar not present. From the repository root:

```sh
sh reference/test.sh
c++ -std=c++20 -UNDEBUG -Wall -Wextra -Werror -pedantic -g -O1 \
    -fsanitize=address,undefined -fno-omit-frame-pointer -pthread \
    -o /tmp/wayrest-continuity-asan reference/continuity_test.cpp
/tmp/wayrest-continuity-asan
```

Raw result from 14 December 2026:

```
12/12 named tests passed; 1500 sequential synthetic commits; 32 concurrent attempts.
PASS: no duplicate effects in 190 reachable states, 2 requests, max epoch 2, model=anchored
VIOLATION: request effect applied more than once. Shortest trace:
  init
  prepare(0)
  commit(0)
  restore-old-local
  commit(0)
distinct states visited=89
```

The second model is **deliberately defective** and returning exit code 2 is the required negative result. It trusts local state after rollback. The correct model explores 190 states under two synthetic requests and maximum epoch 2. This proves only the finite model property, not production security.

## Independent known-bad implementation test

An ephemeral source mutation replaces `ticket.epoch_ != anchor_->epoch_` with `false` in `reference/continuity.hpp`. The same compiled test suite then fails in `test_revocation_blocks_prepared_ticket`, at the assertion that a revoked ticket is denied. The mutation is not committed; `reference/continuity.hpp` retains the expected epoch comparison. Exit code 134 is an expected assertion failure, not a pass.

The sanitizer run (`-fsanitize=address,undefined`) completed successfully. It is not evidence that the source is race-free: ThreadSanitizer, C++ memory-model proofs, external recovery and cross-process safety remain unverified.

A separate security design defect was also identified: a gate might substitute a wider operation set without changing its policy revision. The candidate now anchors the exact operation set and includes `test_reject_policy_substitution`. This test is separate from the epoch mutation above.

## Assumptions and remaining obligations

- The independent anchor is in-memory and preserved by the synthetic rollback. This is a test double, not proven durable storage or an external authority.
- All inputs (including trusted assessment status, resource and digest) are supplied by a cooperative caller. There is no signature or independent appraisal verifier.
- No physical action occurred. The `applied` transition records a synthetic receipt only.
- The abstract model does not cover expiry, real clock semantics, cryptographic proof, policy ownership or external effects; this must not be described as C++/TLA refinement verification.
- The TLA+ files have been authored but have **not** been parsed or model-checked with TLC. The C++ exhaustive checker is a separate executable finite model.
- No production decision, WEAR certificate, customer evidence, external billing or hardware experiment is part of these results.

## Required next gates

1. Validate and model-check `AuthorityContinuity.tla` and the deliberately broken specification with a pinned TLC distribution; record logs and parameters. Independently check whether the model's state transitions correspond to the C++ implementation on identical traces.
2. Connect a real, independently controlled durable sequence service and require object identity and atomic compare-and-swap; measure crash/recovery, two-process concurrency, power failures and split-brain conditions.
3. Validate signed, subject- and policy-bound appraisals from a qualified verifier, using RFC 9334 role separation.
4. Conduct branch protection, compiler diversity, sanitizers and fuzz/property testing, including a reproducible CI setup with approved spend.
5. Qualify upstream evidence providers and reconcile external side effects independently. Verify the root of trust and attestation appraisal policy without treating a proof as physical truth.
6. Feed applicable counterexamples to the private WEAR issue #158; do not use this public reference to issue release authority.
