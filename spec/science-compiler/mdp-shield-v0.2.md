# Bounded MDP reachability and runtime shield profile · SCP-MDP v0.2

Status: draft public interoperability profile  
Authority: research only

## Purpose

This profile calculates exact or bounded probabilities of reaching a declared unsafe state in a finite Markov decision process. It also defines evidence for allowing, replacing or refusing one proposed action.

The result applies only to the supplied model, unsafe-state set, finite horizon, threshold and continuation assumption.

## Model

A conforming finite MDP contains:

- a finite state set;
- one current or initial state;
- a finite action set per state;
- one transition distribution per state/action pair; and
- a declared unsafe-state set.

Every transition distribution MUST sum to one. Missing mass, duplicate targets, unknown states and undefined proposed actions MUST fail closed.

A deadlock state's semantics MUST be declared. It MUST NOT silently become safe when inability to progress is itself a failure in the domain.

## Bounded reachability

For unsafe set `U`, state `s`, and remaining horizon `k`:

```text
V_0(s) = 1 when s is in U, otherwise 0
Q_k(s,a) = Σ_s' P(s' | s,a) V_(k-1)(s')
V_k^min(s) = min_a Q_k(s,a)
V_k^max(s) = max_a Q_k(s,a)
```

A result MUST state whether it reports `minimum` or `maximum` reachability.

A policy witness SHOULD record one selected action for each reachable `(remaining_horizon, state)` pair. Equal-risk actions MUST use deterministic tie-breaking.

## Continuation assumptions

A shield result MUST declare one of these assumptions or a separately specified extension:

- `SHIELD_SELECTS_SAFEST` — future shield decisions minimise bounded unsafe reachability.
- `UNTRUSTED_CONTROLLER_WORST_CASE` — future actions may maximise bounded unsafe reachability.

The two assumptions MUST NOT be treated as interchangeable.

## Shield outcomes

Given current state, proposed action, finite horizon and threshold, a conforming implementation returns exactly one:

### `ALLOWED`

The proposed bounded risk is less than or equal to the threshold.

Required fields:

- proposed action;
- bounded risk;
- threshold;
- horizon;
- continuation assumption.

### `REPLACED`

The proposed action exceeds the threshold, and another declared action meets it.

Required fields:

- proposed action and risk;
- fallback action and risk;
- threshold;
- horizon;
- continuation assumption.

The implementation MUST select a lowest-risk fallback. Tie-breaking MUST be deterministic.

### `NO_ACTION_BELOW_THRESHOLD`

No declared action meets the threshold.

Required fields:

- proposed action and risk;
- minimum-risk action, when one exists;
- minimum reachable risk;
- threshold;
- horizon;
- continuation assumption.

This outcome MUST NOT be converted into permission to take the least-bad action.

## Required negative fixtures

A conformance suite SHOULD include:

1. an action with zero immediate unsafe probability but certain two-step failure;
2. a safe fallback with bounded risk zero;
3. a future choice whose risk is zero under continued shielding and one under worst-case control;
4. no action below a threshold;
5. invalid transition mass `2/3`; and
6. a deadlock whose domain meaning must be explicit.

## Runtime evidence boundary

A conforming shield result establishes only a calculation over the declared MDP. It MUST NOT imply:

- that the MDP contains all relevant hazards;
- that transition probabilities are calibrated;
- that the current state is observed correctly;
- that the fallback action is physically available;
- unbounded or hybrid-system safety;
- ethical or legal acceptability; or
- deployment authority.

## Related primary methods

- [Storm supported functionality](https://www.stormchecker.org/documentation/usage/supported.html).
- [PRISM probabilistic model checker](https://www.prismmodelchecker.org/).
- [NASA Runtime Assurance research](https://c3.ndc.nasa.gov/dashlink/resources/1291/).
- Könighofer et al., [Probabilistic Shields for Probabilistic Safety Specifications](https://doi.org/10.1609/aaai.v33i01.33016893).
