# Interval MDP and POMDP profiles v0.3

## `SC-IMDP-0.3` — interval probability reachability

### Input

For each successor `i`, an action declares a closed interval:

\[
p_i \in [l_i,u_i]
\]

An implementation MUST reject the action unless:

\[
0 \le l_i \le u_i \le 1
\]

and:

\[
\sum_i l_i \le 1 \le \sum_i u_i
\]

The public profile uses a state-action rectangular uncertainty set. Probability choices can vary independently for each analysed state-action pair. An implementation MUST state this assumption. It MUST NOT interpret the intervals as calibrated confidence intervals without separate evidence.

### Exact extremum

Given successor values `v_i`, the minimum or maximum expected value MUST be calculated over every admissible distribution:

\[
\operatorname{ext}_{p}\sum_i p_i v_i
\]

A conforming finite algorithm can:

1. assign each successor its lower probability `l_i`;
2. calculate remaining mass `1 - sum(l_i)`;
3. order successors by `v_i`;
4. assign remaining mass up to each capacity `u_i-l_i`;
5. use ascending order for a minimum and descending order for a maximum.

The calculation MUST use exact rational arithmetic for this profile.

### Midpoint negative control

The fixture declares:

```text
lower = [0, 0]
upper = [1, 1]
continuation value = [0, 1]
```

A midpoint-and-normalise mutant returns risk `1/2`.

The exact robust bounds are:

```text
minimum = 0
maximum = 1
```

The implementation MUST expose this difference. It MUST NOT report the midpoint as a worst-case bound.

## `SC-POMDP-0.3` — finite belief policy

### State access

The controller receives a belief distribution over hidden states. It MUST choose one action for the complete belief. It MUST NOT choose a different action after reading the unobserved state.

Given belief `b`, transition kernel `T`, observation kernel `O`, action `a`, and observation `o`:

\[
P(o\mid b,a)=\sum_{s,s'}b(s)T(s'\mid s,a)O(o\mid s',a)
\]

When `P(o|b,a) > 0`, the posterior MUST be:

\[
b'(s')=\frac{O(o\mid s',a)\sum_sb(s)T(s'\mid s,a)}{P(o\mid b,a)}
\]

An impossible observation MUST produce an explicit abstention or model-misspecification result. It MUST NOT produce an arbitrary posterior.

### Hidden-state leak negative control

The fixture has two equally likely hidden states and two opposing actions.

A defective oracle that reads the hidden state reports risk `0`.

A one-step belief policy has risk:

```text
1/2
```

A perfect permitted probe followed by the matching action has two-step risk:

```text
0
```

The required first action for the two-step policy is:

```text
probe
```

### Result scope

A result MUST include:

- horizon;
- initial belief;
- selected action;
- observation branches;
- exact expected terminal loss or risk;
- impossible-observation policy; and
- authority `RESEARCH_ONLY`.

### Boundary

The profile proves finite belief-policy arithmetic for the supplied model only. It does not prove that hidden states, kernels, losses, observations, or terminal conditions represent a real system.
