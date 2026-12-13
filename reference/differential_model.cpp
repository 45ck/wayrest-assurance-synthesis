// Independently authored sequential reference model versus persistent SQLite behavior.
// Generates deterministic action histories; prints the shortest prefix on mismatch.
// Not a proof of concurrent linearizability or third-party execution.
#include "resource_ledger.hpp"
#include <cassert>
#include <filesystem>
#include <iostream>
#include <map>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>
#include <unistd.h>
namespace fs=std::filesystem;
using namespace wayrest::research::durable;
struct Model {
    std::int64_t epoch=0,last=0; bool quarantine=false;
    std::map<std::string,std::string> consumed;
    Result apply(const Ticket& t,std::int64_t now){
        if(now<last){quarantine=true;return Result::Denied;}
        last=now;
        if(quarantine || !t.prechecked || t.epoch!=epoch || t.revision!=1 ||
           t.resource!="sandbox-resource" || t.operation!="increment" || t.realm!="realm-A" ||
           t.id.empty()||t.digest.empty()||t.expires<=t.issued ||
           now<t.issued || now>=t.expires)return Result::Denied;
        auto found=consumed.find(t.id);
        if(found!=consumed.end())return found->second==t.digest?Result::AlreadyApplied:Result::Denied;
        consumed[t.id]=t.digest;return Result::Applied;
    }
    bool revoke(std::int64_t now){
        if(now<last){quarantine=true;return false;}
        last=now;
        if(quarantine)return false;
        epoch++;return true;
    }
};
static const char* label(Result r){
    return r==Result::Applied?"Applied":r==Result::AlreadyApplied?"AlreadyApplied":"Denied";
}
int main(){
    constexpr int runs=4,steps=350;
    std::int64_t totalApplied=0;
    for(int run=0;run<runs;++run){
        std::mt19937_64 rng(0xA5511ULL + static_cast<unsigned>(run)*97ULL);
        auto path=(fs::temp_directory_path()/("wayrest-differential-"+std::to_string(getpid())+"-"+std::to_string(run)+".db")).string();
        fs::remove(path);
        std::vector<std::string> history;
        Model expected;
        {
            Resource actual(path,{"sandbox-resource",1,{"increment"},"realm-A"},OpenMode::ExplicitBootstrap);
            for(int i=0;i<steps;++i){
                const std::int64_t now=10+2*i;
                const int kind=static_cast<int>(rng()%20);
                if(kind==0){
                    bool x=expected.revoke(now),y=actual.revoke(now);
                    history.push_back("revoke(now="+std::to_string(now)+")");
                    if(x!=y)throw std::runtime_error("revoke mismatch at "+history.back());
                }else{
                    auto id=std::string("id-")+std::to_string(rng()%90);
                    auto digest=std::string("hash-")+std::to_string(rng()%3);
                    Ticket t{id,"sandbox-resource","increment",digest,expected.epoch,1,10,10000,true,"realm-A"};
                    if(kind==1)t.epoch--;
                    if(kind==2)t.revision=0;
                    if(kind==3)t.operation="unknown";
                    if(kind==4)t.resource="different";
                    if(kind==5)t.prechecked=false;
                    if(kind==6)t.expires=now;
                    if(kind==7)t.issued=now+1;
                    if(kind==8)t.digest="";
                    if(kind==9)t.realm="realm-B";
                    auto a=expected.apply(t,now),b=actual.apply(t,now);
                    history.push_back("apply("+id+", " + digest + ", now="+std::to_string(now)+", kind="+std::to_string(kind)+")");
                    if(a!=b){
                        std::cerr<<"DIFFERENTIAL FAILURE seed="<<run<<" step="<<i<<" expected="<<label(a)<<" actual="<<label(b)<<"\n";
                        for(auto& action:history)std::cerr<<action<<"\n";
                        return 3;
                    }
                    if(a==Result::Applied)++totalApplied;
                }
                auto s=actual.state();
                if(s.epoch!=expected.epoch || s.counter!=static_cast<std::int64_t>(expected.consumed.size()) ||
                   s.quarantined!=expected.quarantine || s.last_time!=expected.last || !actual.inspect_integrity()){
                    std::cerr<<"DIFFERENTIAL STATE FAILURE seed="<<run<<" step="<<i<<"\n";
                    for(auto& action:history)std::cerr<<action<<"\n";
                    return 4;
                }
            }
        }
        {Resource restarted(path,{"sandbox-resource",1,{"increment"},"realm-A"});
            assert(restarted.state().counter==static_cast<std::int64_t>(expected.consumed.size()));}
        fs::remove(path);fs::remove(path+"-wal");fs::remove(path+"-shm");
    }
    std::cout<<"PASS differential model: "<<runs*steps<<" generated stateful steps; "
             <<totalApplied<<" unique committed effects; four persistent recoveries\n";
}
