#include "continuity.hpp"
#include <atomic>
#include <cassert>
#include <iostream>
#include <thread>
#include <vector>

using namespace wayrest::research;
static Policy policy(std::string resource="example", std::uint64_t rev=1) {
    return {std::move(resource),rev,{"noop","preview"}};
}
static Request request(std::string id="r1", std::string resource="example", std::string digest="sha256:synthetic") {
    return {std::move(id),std::move(resource),"noop",std::move(digest)};
}
static void reject_prepare(Gate& gate, const Request& r, EvidenceStatus s,
                           std::uint64_t now=10, std::uint64_t duration=10) {
    bool rejected=false;
    try { [[maybe_unused]] auto t=gate.prepare(r,s,now,duration); }
    catch(const std::invalid_argument&) { rejected=true; }
    assert(rejected);
}
static void test_supported_and_retry() {
    auto anchor=std::make_shared<Anchor>(policy()); Gate g(anchor,policy());
    auto t=g.prepare(request(),EvidenceStatus::Supported,10,10);
    auto first=g.commit(t,11); assert(first.status==CommitStatus::Applied && first.sequence==1);
    auto second=g.commit(t,12); assert(second.status==CommitStatus::AlreadyApplied && second.sequence==1);
    assert(g.committed_count()==1);
}
static void test_fail_closed_evidence_and_policy() {
    auto anchor=std::make_shared<Anchor>(policy()); Gate g(anchor,policy());
    for(auto s:{EvidenceStatus::Unknown,EvidenceStatus::Inconsistent,EvidenceStatus::Refuted})
        reject_prepare(g,request(),s);
    reject_prepare(g,request("r2","different"),EvidenceStatus::Supported);
    Request invalid=request("r3"); invalid.operation="delete";
    reject_prepare(g,invalid,EvidenceStatus::Supported);
    reject_prepare(g,request("r4"),EvidenceStatus::Supported,10,0);
    assert(g.committed_count()==0);
}
static void test_reject_policy_substitution() {
    auto a=std::make_shared<Anchor>(policy());
    bool rejected=false;
    try { Gate widened(a,{"example",1,{"noop","preview","delete"}}); }
    catch(const std::invalid_argument&) { rejected=true; }
    assert(rejected); // no same-revision privilege expansion
}
static void test_expiry_and_time() {
    auto anchor=std::make_shared<Anchor>(policy()); Gate g(anchor,policy());
    auto t=g.prepare(request(),EvidenceStatus::Supported,10,3);
    assert(g.commit(t,13).status==CommitStatus::Denied); // exclusive expiry
    assert(g.commit(t,14).status==CommitStatus::Denied);
    assert(g.committed_count()==0);
    assert(g.commit(t,11).status==CommitStatus::Denied); // time rollback quarantines
    assert(g.quarantined());
}
static void test_revocation_blocks_prepared_ticket() {
    auto anchor=std::make_shared<Anchor>(policy()); Gate g(anchor,policy());
    auto t=g.prepare(request(),EvidenceStatus::Supported,10,100);
    assert(g.revoke(11));
    assert(g.commit(t,12).status==CommitStatus::Denied);
    assert(g.committed_count()==0);
}
static void test_revised_policy_blocks_stale_ticket() {
    auto anchor=std::make_shared<Anchor>(policy()); Gate g(anchor,policy());
    auto t=g.prepare(request(),EvidenceStatus::Supported,10,100);
    assert(g.revise_policy({"example",2,{"preview"}},11));
    assert(g.commit(t,12).status==CommitStatus::Denied);
    reject_prepare(g,request("r2"),EvidenceStatus::Supported,13,3);
}
static void test_rollback_does_not_duplicate_effect() {
    auto anchor=std::make_shared<Anchor>(policy()); Gate g(anchor,policy());
    auto t=g.prepare(request(),EvidenceStatus::Supported,10,100);
    auto snapshot=g.snapshot();
    assert(g.commit(t,11).status==CommitStatus::Applied);
    g.restore_local_for_test(snapshot); // local rollback, independent anchor preserved
    assert(g.commit(t,12).status==CommitStatus::AlreadyApplied);
    assert(g.committed_count()==1);
    reject_prepare(g,request(),EvidenceStatus::Supported,13,10);
}
static void test_revocation_rolls_back_locally_but_not_at_anchor() {
    auto anchor=std::make_shared<Anchor>(policy()); Gate g(anchor,policy());
    auto t=g.prepare(request(),EvidenceStatus::Supported,10,100);
    auto snapshot=g.snapshot();
    assert(g.revoke(11));
    g.restore_local_for_test(snapshot);
    assert(g.commit(t,12).status==CommitStatus::Denied);
    assert(!g.revoke(13));
    assert(g.committed_count()==0);
    Gate restarted(anchor,policy());
    assert(restarted.current_epoch()==1);
    auto renewed=restarted.prepare(request(),EvidenceStatus::Supported,14,10);
    assert(restarted.commit(renewed,15).status==CommitStatus::Applied);
}
static void test_wrong_resource_bound_at_relying_party() {
    auto first_anchor=std::make_shared<Anchor>(policy()); Gate first(first_anchor,policy());
    auto t=first.prepare(request(),EvidenceStatus::Supported,10,100);
    auto other_policy=policy("another"); auto other_anchor=std::make_shared<Anchor>(other_policy);
    Gate other(other_anchor,other_policy);
    assert(other.commit(t,11).status==CommitStatus::Denied);
    assert(other.committed_count()==0);
}
static void test_concurrent_commit_is_single_effect() {
    auto anchor=std::make_shared<Anchor>(policy()); Gate g(anchor,policy());
    auto t=g.prepare(request(),EvidenceStatus::Supported,10,100);
    std::atomic<int> applied{0}, repeated{0};
    std::vector<std::thread> workers;
    for(int i=0;i<32;++i) workers.emplace_back([&]{
        auto d=g.commit(t,11);
        if(d.status==CommitStatus::Applied) ++applied;
        else if(d.status==CommitStatus::AlreadyApplied) ++repeated;
    });
    for(auto& w:workers) w.join();
    assert(applied==1 && repeated==31 && g.committed_count()==1);
}
static void test_restarted_gate_preserves_epoch_and_history() {
    auto a=std::make_shared<Anchor>(policy());
    auto p=policy();
    Gate original(a,p);
    auto t=original.prepare(request(),EvidenceStatus::Supported,10,100);
    assert(original.commit(t,11).status==CommitStatus::Applied);
    Gate restarted(a,p);
    assert(restarted.commit(t,12).status==CommitStatus::AlreadyApplied);
    assert(restarted.committed_count()==1);
}
static void test_sequence_stress_invariant() {
    auto a=std::make_shared<Anchor>(policy()); Gate g(a,policy());
    for(int i=0;i<1500;++i){
        auto id=std::string("req-")+std::to_string(i);
        auto t=g.prepare(request(id),EvidenceStatus::Supported,static_cast<std::uint64_t>(20+i*3),2);
        auto first=g.commit(t,static_cast<std::uint64_t>(21+i*3));
        assert(first.status==CommitStatus::Applied);
        assert(g.commit(t,static_cast<std::uint64_t>(21+i*3)).status==CommitStatus::AlreadyApplied);
        assert(g.committed_count()==static_cast<std::size_t>(i+1));
        assert(first.sequence==static_cast<std::uint64_t>(i+1));
    }
}
int main(){
    test_supported_and_retry();test_fail_closed_evidence_and_policy();test_reject_policy_substitution();test_expiry_and_time();
    test_revocation_blocks_prepared_ticket();test_revised_policy_blocks_stale_ticket();
    test_rollback_does_not_duplicate_effect();test_revocation_rolls_back_locally_but_not_at_anchor();
    test_wrong_resource_bound_at_relying_party();test_concurrent_commit_is_single_effect();
    test_restarted_gate_preserves_epoch_and_history();test_sequence_stress_invariant();
    std::cout << "12/12 named tests passed; 1500 sequential synthetic commits; 32 concurrent attempts.\n";
}
