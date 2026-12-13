// Real SQLite transaction boundary and process failure tests for a synthetic effect.
// Run only on disposable local files. No third-party systems are touched.
#include "resource_ledger.hpp"
#include <cassert>
#include <csignal>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>
namespace fs=std::filesystem;
using namespace wayrest::research::durable;

static Policy policy(){return {"sandbox-resource",1,{"increment"},"realm-A"};}
static Ticket ticket(std::string id="request-A",std::string digest="digest-A"){
    return {std::move(id),"sandbox-resource","increment",std::move(digest),0,1,10,10000,true,"realm-A"};
}
static std::string dbpath(const std::string& name){
    return (fs::temp_directory_path() / ("wayrest-durable-"+std::to_string(getpid())+"-"+name+".sqlite")).string();
}
static void cleanup(const std::string& p){
    fs::remove(p);fs::remove(p+"-shm");fs::remove(p+"-wal");
}
static void test_restart_and_idempotency(){
    auto path=dbpath("restart");cleanup(path);
    bool missing_refused=false;
    try {Resource missing(path,policy());}catch(const SqliteError&){missing_refused=true;}
    assert(missing_refused);
    {
        Resource r(path,policy(),OpenMode::ExplicitBootstrap);assert(r.apply(ticket(),11)==Result::Applied);
        assert(r.state().counter==1);assert(r.inspect_integrity());
    }
    {
        Resource r(path,policy());assert(r.apply(ticket(),12)==Result::AlreadyApplied);
        auto wrong_realm=ticket();wrong_realm.realm="realm-B";
        assert(r.apply(wrong_realm,13)==Result::Denied); // known-bad: idempotency cross-realm leak
        assert(r.apply(ticket("request-A","different"),14)==Result::Denied);
        assert(r.state().counter==1);assert(r.receipts()==1);
    }
    cleanup(path);
}
static void test_persisted_revocation(){
    auto path=dbpath("revocation");cleanup(path);
    {
        Resource r(path,policy(),OpenMode::ExplicitBootstrap);assert(r.revoke(10));
        assert(r.state().epoch==1);
    }
    {
        Resource r(path,policy());assert(r.apply(ticket(),11)==Result::Denied);
        auto next=ticket("epoch1");next.epoch=1;
        assert(r.apply(next,12)==Result::Applied);
        assert(r.state().counter==1);
    }
    cleanup(path);
}
static void test_permission_and_clock(){
    auto path=dbpath("policy");cleanup(path);
    {Resource r(path,policy(),OpenMode::ExplicitBootstrap);assert(r.apply(ticket(),11)==Result::Applied);}
    bool rejected=false;
    try{Resource bad(path,{"sandbox-resource",1,{"increment","delete"},"realm-A"});}catch(const std::invalid_argument&){rejected=true;}
    assert(rejected);
    {
        Resource r(path,policy());auto invalid=ticket("other");invalid.prechecked=false;
        assert(r.apply(invalid,12)==Result::Denied);
        invalid.prechecked=true;invalid.operation="delete";
        assert(r.apply(invalid,12)==Result::Denied);
        invalid.operation="increment";invalid.expires=12;
        assert(r.apply(invalid,12)==Result::Denied);
        invalid.expires=100;
        assert(r.apply(invalid,10)==Result::Denied); // backward time quarantines
        assert(r.state().quarantined);assert(r.apply(invalid,13)==Result::Denied);
    }
    cleanup(path);
}
static void test_tamper_detects_inconsistent_counts(){
    auto path=dbpath("tamper");cleanup(path);
    {
        Resource r(path,policy(),OpenMode::ExplicitBootstrap);assert(r.apply(ticket(),11)==Result::Applied);
    }
    sqlite3* db=nullptr;assert(sqlite3_open(path.c_str(),&db)==SQLITE_OK);
    char* err=nullptr;assert(sqlite3_exec(db,"UPDATE state SET counter=99",nullptr,nullptr,&err)==SQLITE_OK);
    sqlite3_close(db);
    {
        Resource r(path,policy());assert(!r.inspect_integrity());
        assert(r.apply(ticket("new"),12)==Result::Denied);assert(r.state().quarantined);
    }
    cleanup(path);
}
static void test_crash_before_commit_rolls_back(){
    for(auto [point,expected]:std::vector<std::pair<CrashPoint,int>>{{CrashPoint::AfterReceiptInsert,71}, {CrashPoint::AfterSyntheticEffect,72},{CrashPoint::AfterCommit,73}}){
        auto path=dbpath("crash-"+std::to_string(expected));cleanup(path);
        {Resource initial(path,policy(),OpenMode::ExplicitBootstrap);}
        pid_t child=fork();assert(child>=0);
        if(child==0){Resource r(path,policy());(void)r.apply(ticket(),11,point);::_exit(80);}
        int status=0;assert(waitpid(child,&status,0)==child);
        assert(WIFEXITED(status) && WEXITSTATUS(status)==expected);
        {
            Resource r(path,policy());
            const bool committed=(point==CrashPoint::AfterCommit);
            assert(r.inspect_integrity());
            assert(r.state().counter==(committed?1:0));
            assert(r.receipts()==(committed?1:0));
            const auto result=r.apply(ticket(),12);
            assert(result==(committed?Result::AlreadyApplied:Result::Applied));
            assert(r.state().counter==1);
        }
        cleanup(path);
    }
}
static void test_multi_process_contention(){
    auto path=dbpath("contention");cleanup(path);
    {Resource r(path,policy(),OpenMode::ExplicitBootstrap);}
    constexpr int children=20;
    std::vector<pid_t> pids;
    for(int i=0;i<children;++i){
        pid_t pid=fork();assert(pid>=0);
        if(pid==0){
            try{
                Resource r(path,policy());
                auto got=r.apply(ticket(),11);
                ::_exit(got==Result::Applied?20:(got==Result::AlreadyApplied?21:25));
            }catch(...){::_exit(29);}
        }
        pids.push_back(pid);
    }
    int applied=0,already=0;
    for(auto pid:pids){
        int s=0;assert(waitpid(pid,&s,0)==pid && WIFEXITED(s));
        if(WEXITSTATUS(s)==20)++applied;
        if(WEXITSTATUS(s)==21)++already;
        assert(WEXITSTATUS(s)==20 || WEXITSTATUS(s)==21);
    }
    {
        Resource r(path,policy());assert(r.inspect_integrity());
        assert(applied==1 && already==children-1 && r.state().counter==1);
    }
    std::cout << "20 concurrent processes: 1 applied, 19 idempotent acknowledgements\n";
    cleanup(path);
}
static void test_many_independent_commits(){
    auto path=dbpath("stress");cleanup(path);
    {
        Resource r(path,policy(),OpenMode::ExplicitBootstrap);
        for(int i=0;i<200;++i){
            const auto id=std::string("req-")+std::to_string(i);
            assert(r.apply(ticket(id),11 + 3*i)==Result::Applied);
            assert(r.apply(ticket(id),12 + 3*i)==Result::AlreadyApplied);
        }
        assert(r.state().counter==200 && r.receipts()==200 && r.inspect_integrity());
    }
    {Resource r(path,policy());assert(r.state().counter==200 && r.inspect_integrity());}
    cleanup(path);
}
static void expected_broken_split_brain(){
    // Two isolated replicas each have a distinct authoritative store. This is NOT safe.
    // It is a red-team trace, deliberately not treated as a passing security property.
    auto left=dbpath("split-L"),right=dbpath("split-R");cleanup(left);cleanup(right);
    {Resource r(left,policy(),OpenMode::ExplicitBootstrap);}
    fs::copy_file(left,right,fs::copy_options::overwrite_existing);
    int effects=0;
    {Resource a(left,policy());if(a.apply(ticket(),11)==Result::Applied)++effects;}
    {Resource b(right,policy());if(b.apply(ticket(),11)==Result::Applied)++effects;}
    assert(effects==2);
    std::cout<<"EXPECTED COUNTEREXAMPLE: two independent authoritative replicas each applied the same request (2 effects).\n";
    cleanup(left);cleanup(right);
}
static void expected_broken_anchor_rollback(){
    auto live=dbpath("restore-live"),old=dbpath("restore-old");cleanup(live);cleanup(old);
    {Resource r(live,policy(),OpenMode::ExplicitBootstrap);}
    fs::copy_file(live,old,fs::copy_options::overwrite_existing);
    {Resource r(live,policy());assert(r.apply(ticket(),11)==Result::Applied);}
    // Test-only rollback of the *authority* itself (not just local client state).
    fs::copy_file(old,live,fs::copy_options::overwrite_existing);
    {Resource r(live,policy());assert(r.apply(ticket(),11)==Result::Applied);}
    std::cout<<"EXPECTED COUNTEREXAMPLE: rollback of the authority store allowed a duplicate effect.\n";
    cleanup(live);cleanup(old);
}
int main(){
    test_restart_and_idempotency();test_persisted_revocation();test_permission_and_clock();
    test_tamper_detects_inconsistent_counts();test_crash_before_commit_rolls_back();
    test_multi_process_contention();test_many_independent_commits();
    expected_broken_split_brain();expected_broken_anchor_rollback();
    std::cout<<"PASS: 9 named scenarios, 200 distinct durable commits, three forced process crashes\n";
}
