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

## Science Compiler interoperability draft

The [Science Compiler v0.1 draft](spec/science-compiler/README.md) defines bounded model comparison, `DISTINGUISHED`/`EQUIVALENT`/`INCONCLUSIVE` semantics, typed composition, evidence claim levels, JSON exchange schemas, formal proof obligations and synthetic conformance fixtures.

The draft is a public interoperability target. It does not contain private domain models or observations, and it does not grant scientific, clinical, legal, financial, production or safety authority.

## Research roadmap

See [research programme](research/roadmap.md) for the remaining mathematical, verification, operational and hardware research. Open questions are not completed capabilities.

No third-party code is included without provenance and licence review. A distribution licence has not yet been selected. Do not rely on these fixtures for production decisions.

## Research purpose

This project separates two questions. **What explains the behaviour, and where does that explanation fail?** A reproducible finding, including a null result, has scientific value even without an immediate application.

**Who benefits, and who can retain that value?** Follow the evidence across industries. Treat software as one possible tool. Demand for it can grow, shift to a service or disappear. The evidence can justify changing the business model or pursuing no opportunity.

When dependent witnesses overstate confidence, compare collecting another witness with finding one independent source. A counterexample can justify narrowing the claim.

## Emergent properties

**When do additional witnesses reduce the reliability of a conclusion?** [DISC-001 · #6](https://github.com/45ck/wayrest-assurance-synthesis/issues/6) is an open research question. Hold witness count fixed and vary shared evidence roots. Compare dependency-aware decisions with brute force on small graphs.

Select independent evidence first and measure unsupported conclusions per review budget. See the [discovery protocol](emergence/README.md) and [evidence register](emergence/register.json).
