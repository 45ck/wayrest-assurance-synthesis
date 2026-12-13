// WEAR-TC-13: isolated research counterexamples for version TC12 commit 2ab90c2.
// Intentionally demonstrates unsafe behavior; does not qualify exploitation of a real service.
#include "signed_resource.hpp"
#include <openssl/evp.h>
#include <sqlite3.h>
#include <array>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <unistd.h>
#include <vector>
using namespace wayrest::research::signed_resource;
namespace fs=std::filesystem;
namespace d=wayrest::research::durable;

struct LocalKey {
    EVP_PKEY* key=nullptr;
    std::array<unsigned char,32> pub{};
    LocalKey(){
        auto ctx=EVP_PKEY_CTX_new_id(EVP_PKEY_ED25519,nullptr);
        if(!ctx)throw std::runtime_error("ctx");
        int rc=EVP_PKEY_keygen_init(ctx);
        if(rc==1)rc=EVP_PKEY_keygen(ctx,&key);
        EVP_PKEY_CTX_free(ctx);
        size_t n=pub.size();
        if(rc!=1 || EVP_PKEY_get_raw_public_key(key,pub.data(),&n)!=1 || n!=pub.size())
            throw std::runtime_error("keygen");
    }
    ~LocalKey(){EVP_PKEY_free(key);}
    LocalKey(const LocalKey&)=delete;
    LocalKey& operator=(const LocalKey&)=delete;
};
static SignedTicket sign(const LocalKey& signer,d::Ticket t){
    const auto bytes=canonical_ticket(t);
    auto ctx=EVP_MD_CTX_new();
    if(!ctx)throw std::runtime_error("sign ctx");
    int rc=EVP_DigestSignInit(ctx,nullptr,nullptr,nullptr,signer.key);
    std::vector<unsigned char> sig(64);
    size_t n=sig.size();
    if(rc==1)rc=EVP_DigestSign(ctx,sig.data(),&n,bytes.data(),bytes.size());
    EVP_MD_CTX_free(ctx);
    if(rc!=1 || n!=64)throw std::runtime_error("sign error");
    return {std::move(t),std::move(sig)};
}
static d::Policy policy(){return {"sandbox-resource",1,{"increment"},"realm-A"};}
static d::Ticket ticket(const std::string& id="request-A"){
    return {id,"sandbox-resource","increment","digest-A",0,1,10,100,false,"realm-A"};
}
static void cleanup(const std::string& p){fs::remove(p);fs::remove(p+"-wal");fs::remove(p+"-shm");}
static std::string tmp(const std::string& tag){return (fs::temp_directory_path()/("wear-tc13-"+tag+"-"+std::to_string(getpid())+".sqlite")).string();}
static void require(bool b,const char* msg){if(!b)throw std::runtime_error(msg);}
static void clock_and_key_and_revoke(){
    LocalKey keyA,keyB;
    const auto p=tmp("authority");cleanup(p);
    {
        SignedResource r(p,policy(),keyA.pub,d::OpenMode::ExplicitBootstrap);
        // Test simulates a later real time, but attacker supplies 11 instead.
        const auto result=r.apply(sign(keyA,ticket()),11);
        require(result==Result::Applied,"clock counterexample not reproduced");
        std::cout<<"EXPECTED-UNSAFE TC13-CLOCK: signed expiry=100; caller supplies now=11; accepted=Applied, no independent clock consulted\n";
    }
    {
        SignedResource r(p,policy(),keyB.pub);
        require(r.apply(sign(keyB,ticket("key-B-ticket")),12)==Result::Applied,"key-swap counterexample not reproduced");
        std::cout<<"EXPECTED-UNSAFE TC13-KEY: new arbitrary public key accepted after restart with unchanged revision/epoch\n";
        require(r.revoke(9223372036854775806LL),"revocation case not reproduced");
        require(r.apply(sign(keyB,ticket("after-revoke")),15)==Result::Denied,"clock high-watermark did not deny");
        std::cout<<"EXPECTED-UNSAFE TC13-REVOKE: role-less local revoke() succeeds with arbitrary future time, later ticket denied\n";
    }
    cleanup(p);
}
static void coherent_tamper(){
    const auto p=tmp("tamper");cleanup(p);
    d::Ticket t=ticket();t.prechecked=true;
    {
        d::Resource r(p,policy(),d::OpenMode::ExplicitBootstrap);
        require(r.apply(t,11)==d::Result::Applied,"initial receipt not created");
    }
    sqlite3* db=nullptr;
    if(sqlite3_open(p.c_str(),&db)!=SQLITE_OK)throw std::runtime_error("open ledger");
    char* err=nullptr;
    const int rc=sqlite3_exec(db,"UPDATE receipts SET id='forged-A' WHERE id='request-A'",nullptr,nullptr,&err);
    if(rc!=SQLITE_OK){std::string msg=err?err:"sqlite error";sqlite3_free(err);sqlite3_close(db);throw std::runtime_error(msg);}
    sqlite3_close(db);
    {
        d::Resource r(p,policy());
        require(r.inspect_integrity(),"test needs coherent tamper to pass weak integrity check");
        require(r.apply(t,12)==d::Result::Applied,"duplicate counterexample not reproduced");
        require(r.state().counter==2,"duplicate counter wrong");
        std::cout<<"EXPECTED-UNSAFE TC13-COHERENT: modified receipt ID; inspect_integrity=true; same signed request accepted again; counter=2\n";
    }
    cleanup(p);
}
int main(){
    try{clock_and_key_and_revoke();coherent_tamper();std::cout<<"PASS: four expected research failures reproduced; NO SECURITY GUARANTEE\n";}
    catch(const std::exception& e){std::cerr<<"REPRODUCTION FAILED: "<<e.what()<<"\n";return 1;}
}
