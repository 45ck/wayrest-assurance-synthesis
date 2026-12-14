# Science Compiler public frontier profiles v0.3

## Status

This document defines public, synthetic interoperability profiles for Science Compiler frontier v0.3.

The normative terms **MUST**, **MUST NOT**, **SHOULD**, and **MAY** have their usual standards meaning.

Every result has authority `RESEARCH_ONLY`.

## Purpose

The v0.3 profiles extend bounded public conformance beyond known finite probabilities. They test whether independent implementations can:

1. calculate worst admissible risk from probability intervals;
2. refuse hidden-state access and plan from beliefs;
3. select adaptive experiments instead of a greedy one-stage ranking;
4. expose pooled calibration that fails a minority group;
5. keep a hybrid result unknown when a reachable envelope crosses an unsafe boundary;
6. reject mechanisms that fail dimensions, holdout data, or intervention replay; and
7. detect evidence and adapter drift with content digests.

## Profiles

| ID | Document | Required negative control |
|---|---|---|
| `SC-IMDP-0.3` | [Interval MDP and POMDP](interval-pomdp-v0.3.md) | Midpoint optimism and hidden-state leakage |
| `SC-AED-0.3` | [Adaptive experiment and calibration](adaptive-calibration-v0.3.md) | Greedy experiment reversal and pooled worst-group failure |
| `SC-HMG-0.3` | [Hybrid envelope and mechanism gates](hybrid-mechanism-v0.3.md) | Midpoint trajectory and training-only shortcut |
| `SC-PROV-0.3` | [Provenance and transfer](provenance-transfer-v0.3.md) | One-byte evidence tamper and adapter semantic drift |

## Public fixture

The normative synthetic suite is:

```text
fixtures/science-compiler/frontier-v0.3.json
```

It contains exactly seven cases:

```text
INTERVAL_MDP
POMDP
ADAPTIVE_EXPERIMENT
CONFORMAL
HYBRID_ENVELOPE
MECHANISM
PROVENANCE_TRANSFER
```

An implementation MUST reject:

- a missing or duplicate case identifier;
- a profile outside this set;
- invalid rational denominators;
- probability mass outside `[0,1]`;
- infeasible probability intervals;
- malformed dimensions;
- missing evidence splits; and
- an authority other than `RESEARCH_ONLY`.

## Reference implementation

The independent public implementation is:

```text
conformance/python/frontier_v03_oracle.py
```

It uses the Python standard library only. It does not import the private Rust compiler or private data.

Run:

```sh
python3 -I conformance/python/frontier_v03_oracle.py \
  fixtures/science-compiler/frontier-v0.3.json \
  --output frontier-v0.3-result.json
```

The implementation MUST emit a result that conforms to:

```text
schemas/science-frontier-result-v0.3.schema.json
```

## Required results

```text
interval midpoint mutant       = 1/2
interval robust maximum        = 1
hidden-state leak mutant       = 0
one-step belief risk           = 1/2
one-stage experiment           = A-immediate, loss 15
two-stage experiment           = B-branch, loss 0
pooled coverage                = 19/20
minority pooled coverage       = 0
minority conditional radius    = UNBOUNDED
hybrid midpoint                = SAFE
hybrid envelope                = UNKNOWN
training-only mechanism        = a-overfit
transfer-gated mechanism       = c-transfer
evidence tamper                = DETECTED
semantic adapter drift         = DETECTED
```

The implementation MUST fail when a planted defect does not differ from the repaired result.

## Claim boundary

Conformance establishes only that software follows the declared bounded synthetic semantics.

It does not establish:

- empirical probability calibration;
- causal validity;
- authentic cross-domain transfer;
- general nonlinear or unbounded physical fidelity;
- clinical safety;
- legal correctness;
- financial performance;
- ethical acceptability; or
- authority to perform an experiment or execute an action.
