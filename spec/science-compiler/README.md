# Wayrest Science Compiler interoperability specification

Status: **draft v0.1**  
Scope: bounded model composition, comparison, counterexamples and evidence exchange  
Authority: research interoperability only

## Purpose

A Science Compiler converts declared models and study contracts into inspectable experiments, counterexamples and evidence objects. It does not decide whether a model represents the world and it cannot grant authority to perform an intervention.

The first profile covers finite deterministic and partial deterministic models. Later profiles may cover nondeterministic, probabilistic, continuous and hybrid systems without changing the meaning of the first profile.

## Normative language

The terms **MUST**, **MUST NOT**, **SHOULD**, **SHOULD NOT** and **MAY** describe conformance requirements.

## Core entities

| Entity | Required meaning |
|---|---|
| Model | Declared state, transitions, observations, intervention alphabet and scope. |
| Observation | A measurable or synthetic output with unit, clock, missingness and error semantics. |
| Intervention | A declared input with cost, permission and safety metadata. |
| Claim | A descriptive, predictive, causal, mechanistic, normative or safety statement. |
| Decision | An action set, loss function, stop rule and separate authority. |
| Witness | A replayable sequence that exposes a declared difference or violation. |
| Certificate | A bounded software result tied to exact models, compiler and explored state space. |
| Inconclusive result | A first-class outcome caused by missing or undefined behaviour. |
| Evidence object | Content identities for plan, model, code, environment, output and review. |

## Required result states

A conforming finite-model comparator MUST return exactly one status:

- `DISTINGUISHED`: a replayable sequence reaches known unequal observations.
- `EQUIVALENT`: all reachable product states were explored, all relevant observations were known and equal, and every declared transition was defined.
- `INCONCLUSIVE`: missing output, missing transition, incompatible contract, exceeded bound or another declared uncertainty prevents either stronger result.

Missing behaviour MUST NOT be converted to `EQUIVALENT`.

## Minimum-witness claims

A result that claims `minimum_steps` MUST compare path length over the complete declared intervention alphabet.

A result that claims `minimum_cost` MUST:

1. bind a non-negative cost to every declared intervention;
2. state its tie-breaking rule;
3. reject missing or overflowing costs; and
4. retain both complete traces.

The minimum applies only to the declared abstraction and cost function.

## Typed composition

A compiler MUST NOT connect components based on field names alone. Each connection MUST check:

- semantic concept identity or an explicit reviewed mapping;
- physical dimension;
- exact or bounded unit conversion;
- clock identity and cadence;
- producer/consumer direction;
- state ownership; and
- intervention permission.

A composition failure MUST identify the smallest incompatible interface that the implementation can reproduce.

## Evidence and authority boundary

A software result MUST state what it establishes and what remains external. At minimum it MUST NOT imply:

- empirical validity;
- causal validity;
- safety of an intervention;
- source rights;
- independent observation;
- clinical, legal, financial or production authority; or
- certification by the result producer.

## Conformance classes

| Class | Required checks |
|---|---|
| SC-FD | Finite deterministic comparison, product-state exploration, replayable witness and exhaustive synthetic oracle. |
| SC-PD | SC-FD plus partial outputs/transitions and `INCONCLUSIVE` semantics. |
| SC-TC | Typed composition for concepts, units, clocks, directions and state ownership. |
| SC-EV | Content-bound evidence object, independent-check identity, expiry and revocation handling. |
| SC-PA | Probabilistic assurance profile. Reserved; no v0.1 conformance claim. |
| SC-HY | Hybrid-system profile. Reserved; no v0.1 conformance claim. |

## Required negative fixtures

A conformance suite SHOULD include at least:

1. left-state-only exploration that falsely collapses a product state;
2. missing transition that would otherwise appear equivalent;
3. incompatible dimensions with equal field names;
4. incompatible clocks with equal units;
5. duplicate ownership of one state or ledger;
6. missing intervention cost;
7. tampered witness trace; and
8. stale or mismatched model identity.

## Files

- [`scir-v0.1.md`](scir-v0.1.md) — scientific intermediate representation.
- [`claims-v0.1.md`](claims-v0.1.md) — claim levels and evidence boundaries.
- [`../../schemas/science-model-v0.1.schema.json`](../../schemas/science-model-v0.1.schema.json) — model exchange schema.
- [`../../schemas/science-result-v0.1.schema.json`](../../schemas/science-result-v0.1.schema.json) — result exchange schema.
- [`../../formal/science-compiler/README.md`](../../formal/science-compiler/README.md) — proof obligations.

## Licence

The repository does not yet select a distribution licence. Public visibility alone does not grant permission to copy, modify or redistribute this specification beyond rights provided by law.
