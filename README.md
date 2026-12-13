# Wayrest Assurance Synthesis

Research into general-purpose, dependency-aware assurance: derive evidence obligations, evaluate competing explanations, optimise evidence acquisition, and independently check conclusions.

**Research only.** The code is not production security middleware, a certificate issuer, or a proof of real-world safety. No external side effects are authorised.

## Implemented reference model

- Data-defined static Boolean claims and witness/fault-domain topology.
- Four-way possible-world classification: SUPPORTED, REFUTED, UNKNOWN, INCONSISTENT.
- Explicit witnesses for alternative true and false worlds.
- Exact minimum-cost evidence selection for known domain removal versus unknown faulty testimony.
- Strict policy and observation bindings, freshness, duplicate rejection, and bounded optimisation.
- Exhaustive small-instance comparison using an independently expressed truth-assignment and fault-mask oracle.

Run locally from the repository root with Python 3.10 or newer:

    python -B -m unittest -v test_assurance_worlds.py

The initial suite has five test methods, including 240 generated topologies and exhaustive complete-report/optimal-plan comparisons within each. See [the model](research/model.md) for assumptions and a proof sketch. Code and tests use the Python standard library only.

The caller must supply a separately controlled policy and clock. Witness identity, dependency inventory, observation authenticity, complete reports, physical facts and policy correctness are not established by this implementation. Inconsistent and unknown results are not permission. A work-bound result is not infeasibility.

## Research roadmap

See [research programme](research/roadmap.md) for the remaining mathematical, verification, operational and hardware research. Open questions are not completed capabilities.

No third-party code is included without provenance and licence review. A distribution licence has not yet been selected. Do not rely on these fixtures for production decisions.

## Stateful authority continuity (research, 2026-12-14)

A distinct [C++20 synthetic gate and bounded explicit-state checker](reference/README.md) explore revoked tickets, same-revision policy substitution, expiry, concurrency, rollback and request replay. [Evidence and negative controls](research/continuity-evidence.md) separate tests, model enumeration, TLA+ specification-only work, and unresolved physical trust assumptions. [Additional prior art](research/comparator-audit-2026-12-14.md) includes Cedar, OPA, Sigstore, TUF, Pacti, Tamarin and more.

**No production claim:** no signature checking, trusted time, external monotonic store, physical effects or TLC model-checking is established by these fixtures. A downstream system must not turn a research result into release authority.

## TC-12: state continuity meets real resource boundaries

The [TC-12 experiments](research/tc12-security-case.md) add a SQLite WAL/FULL resource-side synthetic effect, an Ed25519 signature-enforcing wrapper, 20-process contention, forced process exits, a 1,400-step independent differential oracle, deliberate source mutations and small-state counterexamples. [Evidence grades and real-world experiments](research/tc12-validation-ladder.md) distinguish measured process behavior from real authority, power-fail durability, off-host split-brain and physical outcomes.

Run `sh reference/test-all.sh` with a C++20 compiler, SQLite, OpenSSL and POSIX process tools. A separate [TLC gate](reference/check-tla.sh) **requires a pinned, independently approved jar and was not executed locally**. This research is not production middleware or a WEAR certificate.

## TC-14 — Lint the entire assurance claim (research)

A [separate signed-authority research wrapper](reference/signed_resource.hpp) now reads relying-party time, checks distinct pinned approver and revoker keys, requires signed revocation, and compares exact persisted receipt history against a separately held witness. These are conditional research guarantees, not a real external security authority. [TC-14 paper](research/tc14-security-case.md) records four reproduced pre-fix failures and the narrow post-fix results. [Machine-readable evidence](research/tc14-evidence.json) retains unverified formal, physical and external review gates.

Run `sh lint/local.sh` to check GCC/Clang, signed and resource-side regressions, intentional source mutations, independent bounded models, sanitizers, GCC static analysis and strict evidence hashes. Run `sh lint/release.sh` to see the explicit block on unqualified TLC/external controls (exit 3); it **never certifies the candidate**. A [manual CI workflow template](ci/manual-assurance-lint.workflow-template.yml) is disabled until separately approved. Do not claim rollback-resistant external effects, validated physical outcomes, certified proof or production authorization.
