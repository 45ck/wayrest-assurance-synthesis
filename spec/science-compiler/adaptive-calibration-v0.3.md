# Adaptive experiment and calibration profiles v0.3

## `SC-AED-0.3` — adaptive experiment policy

### Decision objective

For posterior belief `b`, remaining depth `d`, terminal decision risk `R(b)`, experiment cost `C(e)`, and observation-updated belief `b[e,y]`, a conforming implementation MUST evaluate:

\[
V(b,d)=\min\left(
R(b),
\min_e\left[C(e)+\sum_yP(y\mid b,e)V(b_{e,y},d-1)\right]
\right)
\]

The implementation MUST:

- compare stopping with each available experiment;
- include declared experiment cost in the same value unit as terminal loss;
- update the posterior after each observation;
- keep observation branches in the returned policy;
- obey the declared experiment reuse rule; and
- use deterministic tie-breaking.

The public fixture permits each experiment once.

### Greedy negative control

Six hypotheses have equal prior probability. A wrong terminal decision costs `60`.

One-stage planning MUST select:

```text
A-immediate
expected total loss = 15
```

Two-stage planning MUST select:

```text
B-branch
expected total loss = 0
```

After `B-branch`:

```text
left  -> C-left
right -> D-right
```

The implementation MUST expose the reversal. A result that uses the one-stage ranking as the first step of every multi-stage policy is non-conforming.

### Decision relevance

An experiment that separates hypotheses but cannot change the terminal action has zero decision value in this profile. Information gain alone MUST NOT substitute for expected decision improvement.

## `SC-CONF-0.3` — split-conformal group audit

### Finite-sample radius

For `n` calibration scores, miscoverage `alpha`, and sorted scores `s_(1) ... s_(n)`, the order statistic is:

\[
k=\left\lceil(n+1)(1-\alpha)\right\rceil
\]

When `k <= n`, the radius is `s_(k)`.

When `k > n`, the radius MUST be reported as `UNBOUNDED`. The implementation MUST NOT invent a finite value from insufficient calibration data.

### Worst-group negative control

The public fixture contains:

```text
19 majority scores = 1
1 minority score   = 100
alpha              = 1/10
```

The required pooled results are:

```text
pooled radius       = 1
pooled coverage     = 19/20
minority coverage   = 0
```

For the single minority calibration point, the group-conditional finite-sample radius is:

```text
UNBOUNDED
```

The audit result MUST be:

```text
ABSTAIN
```

A conforming implementation MUST report group coverage separately. It MUST NOT use acceptable pooled coverage to conceal complete failure in one declared group.

### Unseen groups and drift

A group absent from calibration MUST cause explicit abstention or an unbounded result. A production decision requires a separate drift and recalibration policy; this public profile does not provide one.

## Discrete inference boundary

The related exact discrete inference reference MUST abstain when an observation has zero prior-predictive probability. A credible set MUST retain observationally indistinguishable hypotheses when the requested posterior mass requires them.

These controls do not establish exchangeability, calibrated likelihoods, appropriate group definitions, or external validity.
