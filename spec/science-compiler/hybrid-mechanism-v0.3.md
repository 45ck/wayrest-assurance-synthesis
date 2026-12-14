# Hybrid envelope and mechanism profiles v0.3

## `SC-HYBRID-0.3` — bounded affine envelope

### Dynamics

The public profile uses a rational interval box `X_t`, affine matrix `A`, offset `b`, and bounded disturbance box `W`:

\[
X_{t+1}=AX_t+b+W
\]

A conforming implementation MUST use interval arithmetic that contains every value represented by the input boxes. For multiple permitted modes, it MUST combine mode outputs with a component-wise hull unless the fixture declares another conservative operator.

### Unsafe half-space

For the public fixture, the unsafe region is:

\[
x_0 \ge 3/2
\]

The initial interval is `[0,0]`. One step with identity dynamics and disturbance `[0,2]` produces:

```text
reachable interval = [0,2]
```

The classification rules are:

- `UNSAFE` when the complete interval is inside the unsafe half-space;
- `SAFE` when the complete interval excludes the unsafe half-space; and
- `UNKNOWN` when the interval overlaps the boundary.

### Midpoint negative control

The midpoint is `1`, so a midpoint-only mutant reports:

```text
SAFE
```

The complete envelope intersects the unsafe half-space, so the conforming result is:

```text
UNKNOWN
```

An implementation MUST NOT convert overlap into safety.

### Boundary

This profile covers bounded affine interval propagation only. It does not establish validated integration for nonlinear, stiff, discontinuous, delayed, spatial, stochastic differential, or unbounded hybrid systems.

## `SC-MECH-0.3` — mechanism screening gates

### Candidate requirements

Each candidate declares:

- identifier;
- output dimension;
- evaluable expression;
- complexity measure; and
- required input variables.

The screen MUST reject a candidate when:

1. its output dimension does not match the target;
2. a required input is absent;
3. its training error exceeds the declared threshold;
4. its locked holdout error exceeds the threshold; or
5. its intervention replay error exceeds the threshold.

A passing candidate remains a candidate mechanism. It MUST NOT be labelled a discovered law without separate scientific evidence.

### Training-only negative control

The fixture includes:

```text
a-overfit          formula x + x*z   dimension L
b-wrong-dimension  formula x*t       dimension L*T
c-transfer         formula x         dimension L
```

On training data, `z=0`, so both `a-overfit` and `c-transfer` have zero error. Deterministic identifier tie-breaking causes the training-only mutant to select:

```text
a-overfit
```

The holdout and intervention points change `z`. `a-overfit` then fails. `b-wrong-dimension` fails before scoring. The conforming selected candidate is:

```text
c-transfer
```

The rejected candidates are:

```text
a-overfit
b-wrong-dimension
```

### Locked evidence splits

The implementation MUST require all three split names:

```text
TRAINING
HOLDOUT
INTERVENTION
```

Missing intervention evidence MUST cause refusal. A training-only result cannot satisfy this profile.
