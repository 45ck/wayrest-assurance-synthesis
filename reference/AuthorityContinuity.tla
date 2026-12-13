------------------------ MODULE AuthorityContinuity ------------------------
EXTENDS Naturals, FiniteSets, TLC
CONSTANTS Requests, MaxEpoch
ASSUME /\ Requests # {} /\ MaxEpoch \in Nat
VARIABLES epoch, localEpoch, prepared, applied, localApplied, effectCount
vars == <<epoch, localEpoch, prepared, applied, localApplied, effectCount>>

Init ==
  /\ epoch = 0
  /\ localEpoch = 0
  /\ prepared = {}
  /\ applied = {}
  /\ localApplied = {}
  /\ effectCount = [r \in Requests |-> 0]

Prepare(r) ==
  /\ r \in Requests
  /\ localEpoch = epoch
  /\ r \notin applied
  /\ prepared' = prepared \cup {<<r, epoch>>}
  /\ UNCHANGED <<epoch, localEpoch, applied, localApplied, effectCount>>

Commit(r) ==
  /\ <<r, epoch>> \in prepared
  /\ localEpoch = epoch
  /\ r \notin applied
  /\ applied' = applied \cup {r}
  /\ localApplied' = localApplied \cup {r}
  /\ effectCount' = [effectCount EXCEPT ![r] = @ + 1]
  /\ UNCHANGED <<epoch, localEpoch, prepared>>

Revoke ==
  /\ epoch < MaxEpoch
  /\ epoch' = epoch + 1
  /\ localEpoch' = epoch + 1
  /\ localApplied' = {}
  /\ UNCHANGED <<prepared, applied, effectCount>>

RollbackLocal ==
  /\ localApplied # {} \/ localEpoch # 0
  /\ localEpoch' = 0
  /\ localApplied' = {}
  /\ UNCHANGED <<epoch, prepared, applied, effectCount>>

Recover ==
  /\ localEpoch # epoch
  /\ localEpoch' = epoch
  /\ UNCHANGED <<epoch, prepared, applied, localApplied, effectCount>>

Next ==
  \/ \E r \in Requests : Prepare(r)
  \/ \E r \in Requests : Commit(r)
  \/ Revoke
  \/ RollbackLocal
  \/ Recover

Spec == Init /\ [][Next]_vars
NoDuplicateEffects == \A r \in Requests : effectCount[r] <= 1
AppliedReflectsEffects == \A r \in Requests : (r \in applied) <=> (effectCount[r] = 1)
TypeOK ==
  /\ epoch \in 0..MaxEpoch
  /\ localEpoch \in 0..MaxEpoch
  /\ applied \subseteq Requests
  /\ localApplied \subseteq Requests
  /\ prepared \subseteq (Requests \X (0..MaxEpoch))
  /\ effectCount \in [Requests -> Nat]

\* Deliberately defective variant for an independently checkable counterexample.
\* It trusts localApplied, which may be rolled back without changing applied.
BadCommit(r) ==
  /\ <<r, epoch>> \in prepared
  /\ localEpoch = epoch
  /\ r \notin localApplied
  /\ applied' = applied \cup {r}
  /\ localApplied' = localApplied \cup {r}
  /\ effectCount' = [effectCount EXCEPT ![r] = @ + 1]
  /\ UNCHANGED <<epoch, localEpoch, prepared>>
BrokenNext ==
  \/ \E r \in Requests : Prepare(r)
  \/ \E r \in Requests : BadCommit(r)
  \/ Revoke
  \/ RollbackLocal
  \/ Recover
BrokenSpec == Init /\ [][BrokenNext]_vars
=============================================================================
