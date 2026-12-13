#include "signed_resource.hpp"
#include <openssl/evp.h>
#include <sqlite3.h>
#include <array>
#include <cassert>
#include <filesystem>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <unistd.h>
using namespace wayrest::research::signed_resource;
namespace fs=std::filesystem;

struct KeyPair {
    EVP_PKEY* private_key=nullptr;
    std::array<unsigned char,32> public_key{};
    KeyPair(){
        EVP_PKEY_CTX* c=EVP_PKEY_CTX_new_id(EVP_PKEY_ED25519,nullptr);assert(c);
        assert(EVP_PKEY_keygen_init(c)==1 && EVP_PKEY_keygen(c,&private_key)==1);
        EVP_PKEY_CTX_free(c);
        size_t n=public_key.size();
        assert(EVP_PKEY_get_raw_public_key(private_key,public_key.data(),&n)==1 && n==public_key.size());
    }
    ~KeyPair(){EVP_PKEY_free(private_key);}
    KeyPair(const KeyPair&)=delete;KeyPair& operator=(const KeyPair&)=delete;
};
static std::vector<unsigned char> sign_bytes(const KeyPair& key,const std::vector<unsigned char>& bytes){
    EVP_MD_CTX* ctx=EVP_MD_CTX_new();assert(ctx);
    assert(EVP_DigestSignInit(ctx,nullptr,nullptr,nullptr,key.private_key)==1);
    std::vector<unsigned char> signature(64);size_t n=signature.size();
    assert(EVP_DigestSign(ctx,signature.data(),&n,bytes.data(),bytes.size())==1 && n==64);
    EVP_MD_CTX_free(ctx);return signature;
}
static SignedTicket sign(const KeyPair& key,Ticket t){
    const auto bytes=canonical_ticket(t);
    return {std::move(t),sign_bytes(key,bytes)};
}
static SignedRevocation sign_revoke(const KeyPair& key,Revocation r){
    const auto bytes=canonical_revoke(r);
    return {std::move(r),sign_bytes(key,bytes)};
}
struct Clock final:TimeSource {
    std::optional<TimeInterval> time=TimeInterval{11,11};
    std::optional<TimeInterval> read() override{return time;}
};
struct Witness final:IndependentWitness {
    std::optional<std::string> committed;
    bool available=true;
    bool bootstrap(const std::string& s) override {
        if(!available || committed)return false;
        committed=s;return true;
    }
    bool matches(const std::string& s) override {
        return available && committed && *committed==s;
    }
    bool advance(const std::string& before,const std::string& after) override {
        if(!matches(before))return false;
        committed=after;return true;
    }
};
static Ticket ticket(std::string id="request-1"){
    return {std::move(id),"sandbox-resource","increment","digest-1",0,1,10,100,false,"realm-A"};
}
static Policy policy(){return {"sandbox-resource",1,{"increment"},"realm-A"};}
static Revocation revoke_req(){return {"revoke-1","sandbox-resource","realm-A",0,1,10,100};}
static void cleanup(const std::string& f){fs::remove(f);fs::remove(f+"-wal");fs::remove(f+"-shm");}
static void expect_open_rejected(const std::string& f,const Policy& p,
                                 const KeyPair& signer,const KeyPair& revoker,Clock& clock,Witness& witness){
    bool rejected=false;
    try{SignedResource s(f,p,signer.public_key,revoker.public_key,clock,witness);(void)s;}
    catch(const std::exception&){rejected=true;}
    assert(rejected);
}
static void test_signed_authority(){
    KeyPair signer,other,revoker;
    Clock clock;Witness witness;
    const auto file=(fs::temp_directory_path()/("wayrest-signed-repaired-"+std::to_string(getpid())+".sqlite")).string();
    cleanup(file);
    {
        SignedResource r(file,policy(),signer.public_key,revoker.public_key,clock,witness,OpenMode::ExplicitBootstrap);
        auto good=sign(signer,ticket());
        auto bad=good;bad.ticket.digest="changed";assert(r.apply(bad)==Result::Denied);
        bad=good;bad.ticket.operation="delete";assert(r.apply(bad)==Result::Denied);
        bad=good;bad.ticket.realm="realm-B";assert(r.apply(bad)==Result::Denied);
        bad=good;bad.ticket.epoch=1;assert(r.apply(bad)==Result::Denied);
        bad=good;bad.ticket.expires=99;assert(r.apply(bad)==Result::Denied);
        bad=good;bad.signature[0]^=0x80u;assert(r.apply(bad)==Result::Denied);
        assert(r.apply(sign(other,ticket()))==Result::Denied);
        bad=good;bad.signature.clear();assert(r.apply(bad)==Result::Denied);
        for(std::size_t i=0;i<good.signature.size();++i){
            auto m=good;m.signature[i]^=1u;assert(r.apply(m)==Result::Denied);
        }
        // Clock is obtained from a relying-party dependency, not the caller.
        clock.time=TimeInterval{100,100};
        assert(r.apply(good)==Result::Denied); // expired, even though caller still holds valid signature
        clock.time=std::nullopt;assert(r.apply(good)==Result::Denied);
        clock.time=TimeInterval{10,100};assert(r.apply(good)==Result::Denied); // uncertain expiry
        clock.time=TimeInterval{12,11};assert(r.apply(good)==Result::Denied); // invalid source
        clock.time=TimeInterval{11,11};
        assert(r.apply(good)==Result::Applied);
        assert(r.apply(good)==Result::AlreadyApplied);
        bad=good;bad.signature[3]^=1u;assert(r.apply(bad)==Result::Denied);
        assert(r.state().counter==1);
        auto request=revoke_req();
        const auto forged=sign_revoke(signer,request);
        assert(!r.revoke(forged)); // the approval key has no revocation permission
        auto signed_revocation=sign_revoke(revoker,request);
        assert(r.revoke(signed_revocation));
        assert(!r.revoke(signed_revocation)); // old epoch replay
        auto future=ticket("future");
        assert(r.apply(sign(signer,future))==Result::Denied);
        future.epoch=1;
        clock.time=TimeInterval{13,13};
        assert(r.apply(sign(signer,future))==Result::Applied);
        assert(r.inspect_integrity());
    }
    // A caller cannot replace signer trust without a protected rotation.
    expect_open_rejected(file,policy(),other,revoker,clock,witness);
    expect_open_rejected(file,policy(),signer,other,clock,witness);
    {
        SignedResource valid(file,policy(),signer.public_key,revoker.public_key,clock,witness);
        assert(valid.state().counter==2);
        // Tamper while the protected wrapper is alive, not only across restart.
        sqlite3* db=nullptr;assert(sqlite3_open(file.c_str(),&db)==SQLITE_OK);
        assert(sqlite3_exec(db,"UPDATE receipts SET id='forged-1' WHERE id='request-1'",nullptr,nullptr,nullptr)==SQLITE_OK);
        sqlite3_close(db);
        assert(!valid.inspect_integrity());
        auto post=ticket("fresh-after-tamper");post.epoch=1;
        assert(valid.apply(sign(signer,post))==Result::Denied);
    }
    // The coherent receipt change also prevents re-opening with the same key.
    expect_open_rejected(file,policy(),signer,revoker,clock,witness);
    cleanup(file);
    std::cout<<"PASS signed authority: clock outage/expiry/uncertainty, pinned signer roles, authenticated revocation, "
             <<"64 signature-byte mutations, independent witness detecting coherent tampering\n";
}
static void test_witness_failure_uncertain(){
    KeyPair signer,revoker;Clock clock;Witness witness;
    const auto file=(fs::temp_directory_path()/("wayrest-witness-uncertain-"+std::to_string(getpid())+".sqlite")).string();
    cleanup(file);
    struct FailingWitness final:IndependentWitness {
        Witness& w;bool fail=false;
        explicit FailingWitness(Witness& x):w(x){}
        bool bootstrap(const std::string& s) override{return w.bootstrap(s);}
        bool matches(const std::string& s) override{return w.matches(s);}
        bool advance(const std::string& before,const std::string& after) override {
            if(fail)return false;
            return w.advance(before,after);
        }
    } gate(witness);
    {
        SignedResource r(file,policy(),signer.public_key,revoker.public_key,clock,gate,OpenMode::ExplicitBootstrap);
        gate.fail=true;
        assert(r.apply(sign(signer,ticket()))==Result::UnknownEffect);
        assert(!r.inspect_integrity());
        assert(r.apply(sign(signer,ticket("new")))==Result::Denied);
        assert(r.state().counter==1); // actual SQLite synthetic effect happened despite failed witness update
    }
    cleanup(file);
    std::cout<<"PASS witness failure: UNKNOWN_EFFECT and no subsequent acceptance\n";
}
int main(){test_signed_authority();test_witness_failure_uncertain();}
