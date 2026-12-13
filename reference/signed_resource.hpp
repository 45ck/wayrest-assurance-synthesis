#pragma once
// A RESEARCH ONLY signature-enforcing interface. Key ownership, role policy,
// time, revocation, evidence provenance and hardware identities remain assumptions.
// No code here can prove a signer appraised evidence correctly.
#include "resource_ledger.hpp"
#include <openssl/evp.h>
#include <array>
#include <cstdint>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace wayrest::research::signed_resource {
using durable::Result;
using durable::Policy;
using durable::Resource;
using durable::Ticket;
using durable::OpenMode;

struct SignedTicket {
    Ticket ticket;
    std::vector<unsigned char> signature;
};

// Prefix-free, versioned encoding, no JSON normalisation or signed ambiguities.
inline void append_u64(std::vector<unsigned char>& out,std::uint64_t v){
    for(int i=7;i>=0;--i)out.push_back(static_cast<unsigned char>((v>>(8*i)) & 0xffu));
}
inline void append_string(std::vector<unsigned char>& out,const std::string& s){
    if(s.empty()||s.size()>512)throw std::invalid_argument("invalid ticket field");
    append_u64(out,s.size());out.insert(out.end(),s.begin(),s.end());
}
inline std::vector<unsigned char> canonical_ticket(const Ticket& t){
    if(t.epoch<0 || t.revision<=0 || t.issued<0 || t.expires<=t.issued)
        throw std::invalid_argument("invalid ticket time/revision");
    const std::string domain="Wayrest.Research.DurableAuthority.V1.Ed25519.Approve";
    std::vector<unsigned char> out(domain.begin(),domain.end());
    append_u64(out,6); // six length-delimited strings
    append_string(out,t.realm);append_string(out,t.id);append_string(out,t.resource);append_string(out,t.operation);
    append_string(out,t.digest);append_string(out,"synthetic-effect-v1");
    append_u64(out,static_cast<std::uint64_t>(t.epoch));
    append_u64(out,static_cast<std::uint64_t>(t.revision));
    append_u64(out,static_cast<std::uint64_t>(t.issued));
    append_u64(out,static_cast<std::uint64_t>(t.expires));
    // Caller-controlled 'prechecked' is deliberately NOT an authority input.
    return out;
}

class Verifier {
    EVP_PKEY* public_key_ = nullptr;
public:
    explicit Verifier(const std::array<unsigned char,32>& public_key){
        public_key_=EVP_PKEY_new_raw_public_key(EVP_PKEY_ED25519,nullptr,public_key.data(),public_key.size());
        if(!public_key_)throw std::runtime_error("cannot create Ed25519 verification key");
    }
    Verifier(const Verifier&)=delete;
    Verifier& operator=(const Verifier&)=delete;
    ~Verifier(){EVP_PKEY_free(public_key_);}
    bool verify(const SignedTicket& signed_ticket) const {
        if(signed_ticket.signature.size()!=64) return false;
        std::vector<unsigned char> bytes;
        try{bytes=canonical_ticket(signed_ticket.ticket);}catch(const std::invalid_argument&){return false;}
        EVP_MD_CTX* ctx=EVP_MD_CTX_new();
        if(!ctx)throw std::runtime_error("cannot create verification context");
        bool ok=false;
        if(EVP_DigestVerifyInit(ctx,nullptr,nullptr,nullptr,public_key_)==1)
            ok=EVP_DigestVerify(ctx,signed_ticket.signature.data(),signed_ticket.signature.size(),bytes.data(),bytes.size())==1;
        EVP_MD_CTX_free(ctx);
        return ok;
    }
};

class SignedResource {
    Resource resource_; // private: callers cannot bypass signature checks through this interface
    Verifier verifier_;
public:
    SignedResource(const std::string& path,const Policy& p,const std::array<unsigned char,32>& key,
                   OpenMode mode=OpenMode::ExistingOnly)
        : resource_(path,p,mode),verifier_(key){}
    Result apply(const SignedTicket& signed_ticket,std::int64_t now){
        if(!verifier_.verify(signed_ticket))return Result::Denied;
        auto approved=signed_ticket.ticket;
        approved.prechecked=true; // generated only after verifying a scoped signature
        return resource_.apply(approved,now);
    }
    bool revoke(std::int64_t now){return resource_.revoke(now);}
    durable::Snapshot state(){return resource_.state();}
    bool inspect_integrity(){return resource_.inspect_integrity();}
};
} // namespace wayrest::research::signed_resource
