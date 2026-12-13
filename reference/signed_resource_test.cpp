#include "signed_resource.hpp"
#include <openssl/evp.h>
#include <array>
#include <cassert>
#include <filesystem>
#include <iostream>
#include <memory>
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
static SignedTicket sign(const KeyPair& key,Ticket t){
    auto bytes=canonical_ticket(t);
    EVP_MD_CTX* ctx=EVP_MD_CTX_new();assert(ctx);
    assert(EVP_DigestSignInit(ctx,nullptr,nullptr,nullptr,key.private_key)==1);
    SignedTicket result{std::move(t),std::vector<unsigned char>(64)};
    size_t n=result.signature.size();
    assert(EVP_DigestSign(ctx,result.signature.data(),&n,bytes.data(),bytes.size())==1 && n==64);
    EVP_MD_CTX_free(ctx);return result;
}
static Ticket ticket(){return {"request-1","sandbox-resource","increment","digest-1",0,1,10,100,true,"realm-A"};}
static Policy policy(){return {"sandbox-resource",1,{"increment"},"realm-A"};}
int main(){
    KeyPair signer,attacker;
    auto file=(fs::temp_directory_path()/("wayrest-signed-"+std::to_string(getpid())+".sqlite")).string();
    fs::remove(file);fs::remove(file+"-wal");fs::remove(file+"-shm");
    {
        SignedResource r(file,policy(),signer.public_key,OpenMode::ExplicitBootstrap);
        auto good=sign(signer,ticket());
        auto bad=good;
        bad.ticket.digest="changed";
        assert(r.apply(bad,11)==Result::Denied);
        bad=good;bad.ticket.operation="delete";assert(r.apply(bad,11)==Result::Denied);
        bad=good;bad.ticket.realm="realm-B";assert(r.apply(bad,11)==Result::Denied);
        bad=good;bad.ticket.epoch=1;assert(r.apply(bad,11)==Result::Denied);
        bad=good;bad.ticket.expires=99;assert(r.apply(bad,11)==Result::Denied);
        bad=good;bad.signature[0]^=0x80u;assert(r.apply(bad,11)==Result::Denied);
        auto forged=sign(attacker,ticket());assert(r.apply(forged,11)==Result::Denied);
        auto different_realm=ticket();different_realm.id="wrong-realm";different_realm.realm="realm-B";
        assert(r.apply(sign(signer,different_realm),11)==Result::Denied);
        bad=good;bad.signature.clear();assert(r.apply(bad,11)==Result::Denied);
        for(std::size_t i=0;i<good.signature.size();++i){
            auto bit_mutant=good;bit_mutant.signature[i]^=1u;
            assert(r.apply(bit_mutant,11)==Result::Denied);
        }
        bad=good;bad.ticket.prechecked=false;
        assert(r.apply(bad,11)==Result::Applied); // bool alone is not authority: signature controls admission
        assert(r.apply(good,12)==Result::AlreadyApplied);
        bad=good;bad.signature[3]^=0x01u;
        assert(r.apply(bad,12)==Result::Denied); // no replay bypass of signature verification
        assert(r.state().counter==1);
        assert(r.revoke(13));
        auto later=ticket();later.id="new";
        auto signed_later=sign(signer,later);
        assert(r.apply(signed_later,14)==Result::Denied); // signed but revoked epoch
        later.epoch=1;signed_later=sign(signer,later);
        assert(r.apply(signed_later,15)==Result::Applied);
        assert(r.state().counter==2 && r.inspect_integrity());
    }
    {
        SignedResource restarted(file,policy(),signer.public_key);
        assert(restarted.state().counter==2);
        auto old=sign(signer,ticket());assert(restarted.apply(old,16)==Result::Denied);
    }
    fs::remove(file);fs::remove(file+"-wal");fs::remove(file+"-shm");
    std::cout<<"PASS signed-ticket checks (including 64 signature-byte mutations): wrong digest/operation/epoch/expiry/key/signature, unsigned,"
                " valid, duplicate, revocation, renewed signature, restart; ephemeral test keys only\n";
}
