# Scientific Intermediate Representation · SCIR v0.1

SCIR is a transport-neutral model of the information required to compare bounded scientific software models. JSON is the first interchange format. Other encodings MAY be used when they preserve the same identities and semantics.

## Identity

Every SCIR object MUST have:

- a stable identifier;
- a contract version;
- a content digest or an explicit `UNBOUND` state;
- a declared scope;
- a producer identity; and
- a creation time supplied by an external clock when time is material.

An `UNBOUND` object MAY be edited but MUST NOT support a conformance or evidence claim.

## Model

A finite model contains:

```text
Model
  id
  version
  state identifiers
  initial state
  intervention alphabet
  observation for each state: known(value) | unknown(reason)
  transition for each state and intervention: known(target) | unknown(reason)
  interface ports
  declared scope and exclusions
```

State identifiers are opaque. Their text MUST NOT be used as an observation or semantic concept unless the contract states that mapping separately.

## Observation

An observation contains:

```text
Observation
  concept
  value type
  unit
  clock
  missingness semantics
  error model or unknown
  provenance requirement
```

Two observations are comparable only after the contract establishes compatible concepts, dimensions, units and clocks.

## Intervention

An intervention contains:

```text
Intervention
  id
  meaning
  cost vector
  permission state
  prohibited preconditions
  expected observation route
```

A cost vector MAY include cash, elapsed time, compute, privacy, physical risk, opportunity cost and human review. A scalar minimum-cost claim MUST name the projection from this vector to one ordered value.

## Product state

Comparison operates on the product state `(left_state, right_state)`. Implementations MUST NOT collapse visited states to only one model.

For finite deterministic models, a comparator:

1. starts at the pair of initial states;
2. compares the paired observations;
3. expands every declared intervention from a pair exactly once, subject to the search algorithm;
4. records parent pair and intervention for witness reconstruction; and
5. terminates with a known difference, an exhaustive equal product graph, or an uncertainty frontier.

## Witness

A witness contains:

```text
Witness
  objective: first | minimum_steps | minimum_cost
  intervention sequence
  declared cost
  left state and observation trace
  right state and observation trace
  first known difference
  model identities
  compiler identity
```

A verifier MUST replay the sequence independently. A stored trace without replay is not sufficient.

## Equivalence certificate

A finite equivalence certificate contains:

```text
EquivalenceCertificate
  left model identity
  right model identity
  intervention alphabet identity
  explored product states
  transition completeness statement
  observation completeness statement
  search implementation identity
  independent check identity or NONE
```

The certificate means only that the two supplied abstractions produce equal observations for every finite sequence over the declared alphabet.

## Inconclusive result

An inconclusive result contains:

```text
Inconclusive
  shortest reproducible frontier sequence where available
  one or more exact reasons
  affected model, state, observation or transition
  retry or evidence requirement if known
```

An implementation MAY continue searching after encountering uncertainty and return `DISTINGUISHED` if another fully known path provides a valid witness. It MUST NOT return `EQUIVALENT` while a reachable uncertainty frontier remains.

## Composition

A component contract contains named input and output ports, state ownership and optional invariants. A connection contains exact producer and consumer port identities plus any conversion.

Exact rational conversion is preferred for units whose relationship is rational. A floating conversion MUST state its rounding and error bound.

Two components MUST NOT both own the same state or ledger unless a separate shared-ownership protocol defines arbitration and consistency.

## Extension rule

A later SCIR version MAY add stochastic, continuous, hybrid, spatial or multi-agent fields. It MUST NOT reinterpret a v0.1 `EQUIVALENT` result as real-world equivalence or remove the `INCONCLUSIVE` state.
