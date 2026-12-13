# Science Compiler formal proof obligations

Status: draft obligations. No formal-conformance claim is made until the named proof artefacts run in CI and are bound to an implementation revision.

## Finite deterministic comparison

For models `L` and `R` with the same finite intervention alphabet:

### SC-FD-P01 — Witness soundness

For every returned `DISTINGUISHED` witness `w`, replaying `w.sequence` from both initial states reaches traces with at least one known unequal paired observation. `w.firstDifference` identifies the first such pair.

### SC-FD-P02 — Transition soundness

Every adjacent state pair in each returned trace follows the transition function for the corresponding intervention.

### SC-FD-P03 — Minimum-step witness

When the objective is `minimum_steps`, no shorter sequence over the full declared alphabet distinguishes the models.

### SC-FD-P04 — Minimum-cost witness

When the objective is `minimum_cost`, no sequence has lower declared scalar cost. Every intervention has a bound non-negative cost and arithmetic overflow is rejected.

### SC-FD-P05 — Equivalence completeness

`EQUIVALENT` is returned only after every reachable state in the product machine has equal observations and every declared intervention leaves each product state through a defined transition.

### SC-FD-P06 — Determinism

For fixed bound inputs and tie-breaking rules, the result and evidence order are identical.

## Partial deterministic comparison

### SC-PD-P01 — Unknown preservation

A reachable unknown observation or transition prevents `EQUIVALENT`.

### SC-PD-P02 — Counterevidence priority

A known distinguishing path may be returned even when a different path is unknown. The returned witness itself contains only known transitions and a known difference.

### SC-PD-P03 — Inconclusive frontier

When no known distinction exists and an unknown frontier is reachable, `INCONCLUSIVE` returns a reproducible frontier sequence and exact reason.

## Typed composition

### SC-TC-P01 — Dimension safety

A connection is accepted only when producer and consumer dimensions are equal after canonicalisation.

### SC-TC-P02 — Exact scale

For rational unit scales, the generated conversion factor is the exact ratio of producer scale to consumer scale.

### SC-TC-P03 — Clock safety

A connection with different clock identities or cadences is refused unless a separately specified resampling component mediates it.

### SC-TC-P04 — Semantic safety

Equal field names do not establish equal concepts. A connection requires equal concept identity or a separately reviewed mapping.

### SC-TC-P05 — Exclusive ownership

Two components cannot both own one state or ledger unless an explicit shared-ownership protocol is supplied.

## Refinement and differential checks

The planned assurance stack has three independent views:

1. **Lean** — theorem statements for pure decision and algebraic properties.
2. **TLA+ or a probabilistic checker** — reachable states, lifecycle, safety and progress.
3. **Executable oracle** — direct exhaustive enumeration for bounded fixtures.

The running Rust implementation must receive the same model and event sequence as the independent reference. Any mismatch must preserve the shortest reproducible sequence as a regression test.

## Required mutants

- Track only the left model state instead of the product state.
- Skip one intervention during expansion.
- Accept missing transitions as self-loops.
- Compare field names instead of dimensions.
- Invert a unit-conversion ratio.
- Ignore a clock mismatch.
- Accept duplicate state ownership.
- Trust a stored trace without replay.

A proof or test campaign is inadequate if the relevant mutant survives.

## Limits

These obligations establish properties of declared software abstractions. They do not establish empirical truth, causal validity, intervention safety, source rights or authority to act.
