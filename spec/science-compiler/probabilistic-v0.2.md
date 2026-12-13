# Probabilistic trace discrimination profile · SCP-TD v0.2

Status: draft public interoperability profile  
Authority: research only

## Purpose

This profile compares finite controlled probabilistic models by the distributions they induce over complete observable traces. It does not define unbounded probabilistic equivalence.

A conforming implementation MUST preserve exact probabilities or state a numerical error bound. The reference fixtures use exact rational arithmetic.

## Model

A model contains:

- a finite state set;
- one initial state;
- one observable value per state;
- a finite intervention alphabet; and
- one transition distribution for every state/intervention pair.

Each transition probability MUST be non-negative. The probabilities for each state/intervention pair MUST sum to exactly one under the declared arithmetic. Missing mass, excess mass, duplicate targets and undefined interventions MUST fail closed.

## Complete trace distribution

For sequence `u = a_1 ... a_k`, a model induces a distribution over complete observation traces:

```text
(o_0, o_1, ..., o_k)
```

Implementations MUST NOT compare only the final observation unless the study contract explicitly defines final-observation equivalence.

## Distance

The v0.2 profile uses total variation distance:

```text
TV(P,Q) = 1/2 × Σ_trace |P(trace) - Q(trace)|
```

A witness reaches a declared threshold `epsilon` when:

```text
TV(P_left(. | u), P_right(. | u)) >= epsilon
```

`epsilon` MUST satisfy `0 < epsilon <= 1`.

## Search objectives

### Minimum steps

A `minimum_steps` result MUST establish that no shorter sequence over the complete declared alphabet reaches the threshold. The tie-breaking order MUST be declared.

### Minimum cost within a depth bound

A `minimum_cost_bounded` result MUST include:

- a finite maximum sequence length;
- one non-negative scalar cost for every intervention;
- exact or bounded cost arithmetic;
- the complete sequence space or a proved admissible pruning rule; and
- deterministic tie-breaking.

The result is minimum only within the declared depth and intervention alphabet.

## No witness

When no sequence within the declared bound reaches the threshold, the implementation MUST return `NO_WITNESS_WITHIN_BOUND`, not `EQUIVALENT`.

The result MUST include:

- maximum depth;
- threshold;
- number of sequences checked;
- maximum observed distance; and
- one sequence attaining that maximum, using deterministic tie-breaking.

## Required negative fixtures

A conformance suite SHOULD include:

1. transition probabilities that sum to `2/3`;
2. duplicate transition targets;
3. different intermediate observations with the same final observation;
4. a minimum-step witness;
5. a longer but lower-cost witness; and
6. a finite no-witness result that must not become equivalence.

## Evidence boundary

A probabilistic software result MUST NOT imply:

- that the supplied probabilities are empirically calibrated;
- that omitted states or interventions do not exist;
- unbounded probabilistic equivalence;
- causal validity;
- intervention safety; or
- authority to perform an experiment.

## Related primary methods

- Stefan Kiefer, [On Computing the Total Variation Distance of Hidden Markov Models](https://doi.org/10.4230/LIPIcs.ICALP.2018.130).
- Nick Palmer and Paul Goldberg, [PAC-learnability of probabilistic deterministic finite state automata in terms of variation distance](https://doi.org/10.1016/j.tcs.2007.07.023).
