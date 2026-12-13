# Science Compiler claim levels · v0.1

A result MUST use the lowest level that its evidence supports.

| Level | Allowed statement | Minimum evidence | Prohibited implication |
|---|---|---|---|
| C0 — Parsed | The object conforms to the exchange syntax. | Schema validation. | The semantics are valid. |
| C1 — Executed | The named implementation produced the stored result. | Bound code, inputs, environment and output. | The algorithm is correct. |
| C2 — Replayed | An independent verifier reproduced the witness or certificate from the bound objects. | Separate replay implementation or direct oracle. | The abstraction represents the world. |
| C3 — Model-checked | A stated property held in a named formal model and bounded state space. | Model, property, checker identity, bounds and result. | The implementation conforms unless a refinement check ran. |
| C4 — Implementation-conformant | The implementation and independent model agreed for the covered traces or state space. | Differential or refinement evidence with planted-fault controls. | Empirical validity. |
| C5 — Empirically calibrated | Predictions met a predeclared metric on independent observations within the stated population and time. | Locked protocol, source identity, counts, uncertainty and comparator. | Causal effect or transfer outside scope. |
| C6 — Decision-relevant | The result changed or protected a named decision under a declared loss function. | C5 plus action set, loss, cost, stop rule and counterfactual comparator. | Authority to act. |
| C7 — Authorised | A separate responsible authority approved the specified action under current evidence and constraints. | Signed authority, scope, expiry, dependencies and revocation route. | Universal or permanent approval. |

## Claim rules

1. A higher level includes the requirements of lower levels unless a profile states an explicit alternative.
2. The producer of C1–C6 evidence MUST NOT self-assign C7.
3. A software proof MAY support C3 or C4. It MUST NOT directly support C5.
4. A historical replay MAY support C5 only for the stated historical population and protocol. It does not become prospective evidence retroactively.
5. Transfer to a new person, platform, device, jurisdiction, market or regime requires a new declared scope and evidence.
6. Missing source rights, authenticity, independence or authority MUST remain visible at every level.
7. Revocation or expiry of a dependency MUST invalidate every dependent claim.

## Required CPB record

Each material claim SHOULD include:

- **Claim** — one testable statement.
- **Proof** — exact evidence objects and checks.
- **Boundary** — populations, clocks, assumptions, exclusions, uncertainty and authority not established.

## Example

> **Claim:** In the supplied finite models, `advance -> reveal` is the minimum-step sequence whose known observations differ.
>
> **Proof:** Product-state breadth-first search and an independent complete sequence enumeration agree for the bound model digests.
>
> **Boundary:** The models are synthetic. The result does not establish a real mechanism or permission to perform an intervention.
