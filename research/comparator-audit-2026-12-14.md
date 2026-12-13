# WEAR-TC-11 — Prior-art additions, cross-layer gaps and a falsifiable implementation plan

14 December 2026 | Research candidate | No claim of novelty or production qualification.

## Claim

The strongest untested claim is that an independent relying party can consume separately qualified evidence, apply a policy the claimant cannot edit, and enforce a monotonic, exact-action resource commitment even after local rollback. The public Python possible-worlds model handles *what can be inferred from reports*. It cannot on its own enforce *what a resource actually does*. The private WEAR-TC-05 to WEAR-TC-10 papers already analyse this distinction; this addendum adds concrete comparator evidence and a testable C++20 continuity reference.

## New comparators beyond the original 27 (GitHub metadata checked 14 Dec 2026)

Repository | Stars (snapshot) | Licence as reported by GitHub | Research role | Decision
--- | ---: | --- | --- | ---
[cedar-policy/cedar](https://github.com/cedar-policy/cedar) | 1,945 | Apache-2.0 | Policy evaluation and formal-policy techniques | Compare, do not rewrite policy semantics
[open-policy-agent/opa](https://github.com/open-policy-agent/opa) | 12,582 | Apache-2.0 | General policy evaluation and authorization | Evaluate as an independent policy adapter
[sigstore/cosign](https://github.com/sigstore/cosign) | 6,526 | Apache-2.0 | Signed artifact identity | Compare signatures and identity-bound predicate checking
[sigstore/rekor](https://github.com/sigstore/rekor) | 1,245 | Apache-2.0 | Auditable transparency log | Distinguish inclusion from correctness and availability
[theupdateframework/python-tuf](https://github.com/theupdateframework/python-tuf) | 1,733 | Apache-2.0 | Rollback and key-rotation defence for updates | Test cross-domain revocation and metadata freshness
[pacti-org/pacti](https://github.com/pacti-org/pacti) | 40 | BSD-3-Clause | Compositional assume-guarantee contracts | Compare coverage and cost of contract planner
[tamarin-prover/tamarin-prover](https://github.com/tamarin-prover/tamarin-prover) | 574 | GPL-3.0 | Symbolic adversarial protocol modelling | External verification tool, no copying under incompatible terms
[verifast/verifast](https://github.com/verifast/verifast) | 543 | NOASSERTION | C/Rust/Java program verification | Assess specific code proof scope, licence manually
[rems-project/sail](https://github.com/rems-project/sail) | 991 | NOASSERTION | ISA-level machine semantics | Verify processor claims, not logical correctness of an app
[isabelle-prover/mirror-isabelle](https://github.com/isabelle-prover/mirror-isabelle) | 108 | NOASSERTION | Proof assistant base | Research comparison only; check official distribution/licence
[google/certificate-transparency-go](https://github.com/google/certificate-transparency-go) | 1,224 | NOASSERTION | Certificate transparency consistency | Compare witness monitoring, not a physical-observation claim
[slsa-framework/slsa-verifier](https://github.com/slsa-framework/slsa-verifier) | 351 | Apache-2.0 | Supply-chain provenance checking | **Archived**: study outputs but do not make it a new live dependency

Star counts and GitHub's licence classifications are point-in-time discovery metadata, not reliability scores, licence opinions, proof of maintenance or a code audit. `NOASSERTION` requires direct file inspection. Never vendor a candidate without pinned source, licence assessment and reproduced tests.

## Direct evidence and limitations

- [IETF RFC 9334](https://www.rfc-editor.org/rfc/rfc9334.html) separates Attester, Verifier and Relying Party, and separate policy owners. The mere presence of signed evidence is not a grant of authority; the relying party applies its own policy.
- [Arguzz, USENIX Security 2026](https://www.usenix.org/conference/usenixsecurity26/presentation/hochrainer) reports 11 soundness/completeness defects among six tested zkVMs, affecting three systems. A proof-producing system is not itself evidence of an adequate checked relation.
- [Proof-Carrying Agents](https://github.com/Pranshurs/proof-carrying-agents) already provides a certifying agent-language compiler and separate checker; it explicitly disclaims mechanical verification of the checker and full source-to-intermediate-representation correspondence.
- [Atlas PCA](https://github.com/Atlas-Authorization/pca) addresses delegated proof-carrying agent authority; read its proof boundaries instead of equating a test pass to deployment safety.
- [Assurance Forge](https://github.com/lasrod/assurance-forge) implements and tests parts of SACM 2.3; alpha status and self-assessment differ from independent qualification.
- [CHERI research programme](https://www.cl.cam.ac.uk/research/security/ctsrd/cheri/) gives instruction-level memory protection and formal processor models; it does not prove an application's upstream data or intent is true.

## Mathematical separation of properties

1. **Inference:** Is a claim true in *every* feasible world allowed by the declared fault model? If neither truth nor falsity can be excluded, the result is `UNKNOWN`, not positive authority.
2. **Identity:** Does an independently protected relying party authenticate exact subject, artifact, resource, operation, digest, policy revision, epoch and time? A hash is not a signature; a policy rev is not a content digest.
3. **Continuity:** Can an old snapshot restore a right or replay a completed effect? A monotonic external ledger can prevent this only when the ledger itself cannot be rolled back or bypassed.
4. **Reality:** Did the physical effect occur? A verified program step and receipt are not an independent observation of an external action.
5. **Research validity:** Did a candidate outperform a cheaper baseline using a fixed external dataset and equivalent safety obligations? Synthetic self-agreement is not empirical evidence.

## C4-style research components

```mermaid
flowchart LR
    Agent[Untrusted proposer] --> Candidate[Candidate assurance synthesiser]
    Policy[Protected policy owner] --> RP[Relying-party gate]
    Candidate --> Verifier[Independent evidence verifier]
    Verifier --> RP
    Anchor[Independent monotonic root] <--> RP
    RP --> Resource[Controlled resource]
    Resource --> Observer[Independent outcome observer]
    Observer --> Reconciliation[Reconciliation and defeaters]
    Reconciliation --> Candidate
```

Every arrow is a trust boundary or evidence transformation requiring a separately specified contract. A schematic is not a verified dataflow.

## Eight research tests to run next

1. **Policy-substitution test:** An altered operation list under the same revision must be rejected (prototype now has a named negative test).
2. **Rollback test:** Old local state cannot generate a second synthetic receipt when a separate anchor preserves history (prototype checked).
3. **Split-brain test:** Partition two independent relying parties while both try the same request. If there is no shared linearizable anchor, report the conflict as unresolved.
4. **Forged appraisal test:** Replace a signed verifier result with identical fields and a different signer or claim relation. The relying party must reject it.
5. **Time rollback test:** Prior time watermark can detect regressions, but first-use false time needs a separately qualified source.
6. **Causal-confounding test:** Make two different devices depend on the same firmware, compiler or operator. Apparent diversity must collapse to a shared root in the dependency graph.
7. **Wrong-proof test:** Feed a valid proof about a *different* relation, artifact or policy. Verify binding rejection, not merely cryptographic validity.
8. **Physical discrepancy test:** Simulate a successful computed action while an independent sensor shows failure. Do not promote execution logs into physical truth.

## Decision gates

**Research only:** Publish C++ continuity tests and bounded model with all negative cases. Do not import dependency code before provenance review. Keep WEAR release authority private.

**Independent qualification:** Reproduce upstream base cases; compare with Cedar/OPA/TUF/Sigstore adapters at equal requirements and matched budgets. Model-check TLA+ and check code/model correspondence.

**Field evaluation:** Select one harmless real system for controlled experiments. Measure incorrect permits and denials, state recovery time, observation disagreement and total assurance cost. Do not claim any empirical rate without such tests.

**Potential commercial result:** A priced assurance layer is justified only if independently verified correctness and customer willingness to pay both improve against a simpler managed release process. Neither is established by this repository audit.
