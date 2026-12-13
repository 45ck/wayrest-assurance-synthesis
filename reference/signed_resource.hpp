#pragma once
// RESEARCH ONLY. A relying-party API that makes time, independent state,
// approval authority and revocation authority explicit dependencies.
// Injected interfaces are NOT evidence that their providers are honest,
// physically independent, monotonic or independently reviewed.
// The raw Resource remains a deliberately unsafe synthetic test component.
#include "resource_ledger.hpp"
#include <openssl/evp.h>
#include <array>
#include <cstdint>
#include <limits>
#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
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
struct Revocation {
    std::string id,resource,realm;
    std::int64_t epoch,revision,issued,expires;
};
struct SignedRevocation {
    Revocation request;
    std::vector<unsigned char> signature;
};

// The entire uncertainty interval must fall within the ticket validity interval.
struct TimeInterval {std::int64_t earliest, latest;};
class TimeSource {
public:
    virtual ~TimeSource() = default;
    virtual std::optional<TimeInterval> read() = 0;
};

// The witness must be administered outside the resource's rollback/fault domain.
// A witness that shares the host/storage/administrator cannot prove independence.
class IndependentWitness {
public:
    virtual ~IndependentWitness() = default;
    virtual bool bootstrap(const std::string& snapshot) = 0;
    virtual bool matches(const std::string& snapshot) = 0;
    virtual bool advance(const std::string& before,const std::string& after) = 0;
};

// Prefix-free, versioned binary encoding, no JSON normalisation or signed ambiguity.
inline void append_u64(std::vector<unsigned char>& out,std::uint64_t v){
    for(int i=7;i>=0;--i)out.push_back(static_cast<unsigned char>((v>>(8*i)) & 0xffu));
}
inline void append_string(std::vector<unsigned char>& out,const std::string& s){
    if(s.empty()||s.size()>512)throw std::invalid_argument("invalid signed field");
    append_u64(out,s.size());out.insert(out.end(),s.begin(),s.end());
}
inline std::vector<unsigned char> canonical_ticket(const Ticket& t){
    if(t.epoch<0 || t.revision<=0 || t.issued<0 || t.expires<=t.issued)
        throw std::invalid_argument("invalid ticket time/revision");
    const std::string domain="Wayrest.Research.DurableAuthority.V1.Ed25519.Approve";
    std::vector<unsigned char> out(domain.begin(),domain.end());
    append_u64(out,6);
    append_string(out,t.realm);append_string(out,t.id);append_string(out,t.resource);append_string(out,t.operation);
    append_string(out,t.digest);append_string(out,"synthetic-effect-v1");
    append_u64(out,static_cast<std::uint64_t>(t.epoch));
    append_u64(out,static_cast<std::uint64_t>(t.revision));
    append_u64(out,static_cast<std::uint64_t>(t.issued));
    append_u64(out,static_cast<std::uint64_t>(t.expires));
    return out;
}
inline std::vector<unsigned char> canonical_revoke(const Revocation& r){
    if(r.epoch<0 || r.revision<=0 || r.issued<0 || r.expires<=r.issued)
        throw std::invalid_argument("invalid revocation time/revision");
    const std::string domain="Wayrest.Research.DurableAuthority.V1.Ed25519.Revoke";
    std::vector<unsigned char> out(domain.begin(),domain.end());
    append_u64(out,3);
    append_string(out,r.id);append_string(out,r.realm);append_string(out,r.resource);
    append_u64(out,static_cast<std::uint64_t>(r.epoch));
    append_u64(out,static_cast<std::uint64_t>(r.revision));
    append_u64(out,static_cast<std::uint64_t>(r.issued));
    append_u64(out,static_cast<std::uint64_t>(r.expires));
    return out;
}

class Verifier {
    EVP_PKEY* public_key_ = nullptr;
public:
    explicit Verifier(const std::array<unsigned char,32>& key){
        public_key_=EVP_PKEY_new_raw_public_key(EVP_PKEY_ED25519,nullptr,key.data(),key.size());
        if(!public_key_)throw std::runtime_error("cannot create Ed25519 verification key");
    }
    Verifier(const Verifier&)=delete;
    Verifier& operator=(const Verifier&)=delete;
    ~Verifier(){EVP_PKEY_free(public_key_);}
    bool verify(const std::vector<unsigned char>& signature,
                const std::vector<unsigned char>& bytes) const {
        if(signature.size()!=64)return false;
        EVP_MD_CTX* ctx=EVP_MD_CTX_new();
        if(!ctx)throw std::runtime_error("cannot create verification context");
        bool ok=false;
        if(EVP_DigestVerifyInit(ctx,nullptr,nullptr,nullptr,public_key_)==1)
            ok=EVP_DigestVerify(ctx,signature.data(),signature.size(),bytes.data(),bytes.size())==1;
        EVP_MD_CTX_free(ctx);
        return ok;
    }
    bool verify(const SignedTicket& st) const {
        try{return verify(st.signature,canonical_ticket(st.ticket));}
        catch(const std::invalid_argument&){return false;}
    }
    bool verify(const SignedRevocation& sr) const {
        try{return verify(sr.signature,canonical_revoke(sr.request));}
        catch(const std::invalid_argument&){return false;}
    }
};

class SignedResource {
    Resource resource_;
    Verifier approver_;
    Verifier revoker_;
    std::string resource_id_, realm_id_;
    std::int64_t revision_;
    TimeSource& time_;
    IndependentWitness& witness_;
    std::mutex mutex_;

    std::optional<std::int64_t> time_inside(std::int64_t issued,std::int64_t expires){
        std::optional<TimeInterval> t;
        try{t=time_.read();}catch(...){return std::nullopt;}
        if(!t || t->earliest<0 || t->latest<t->earliest || t->earliest<issued ||
            t->latest>=expires || t->earliest<resource_.state().last_time)
            return std::nullopt;
        // latest is conservative when the trusted source has an uncertainty interval.
        return t->latest;
    }
public:
    SignedResource(const std::string& path,const Policy& p,
                   const std::array<unsigned char,32>& approval_key,
                   const std::array<unsigned char,32>& revocation_key,
                   TimeSource& trusted_time,IndependentWitness& independent_witness,
                   OpenMode mode=OpenMode::ExistingOnly)
        : resource_(path,p,mode), approver_(approval_key),revoker_(revocation_key),
          resource_id_(p.resource),realm_id_(p.realm),revision_(p.revision),time_(trusted_time),witness_(independent_witness){
        if(approval_key==revocation_key)
            throw std::invalid_argument("approver and revoker must not share a key");
        resource_.pin_role("approver",approval_key);
        resource_.pin_role("revoker",revocation_key);
        const auto current=resource_.commitment();
        if(mode==OpenMode::ExplicitBootstrap){
            if(!witness_.bootstrap(current))throw std::runtime_error("witness bootstrap refused");
        }else if(!witness_.matches(current)){
            throw std::runtime_error("independent witness mismatch or unavailable");
        }
    }
    Result apply(const SignedTicket& signed_ticket){
        std::lock_guard<std::mutex> guard(mutex_);
        if(!approver_.verify(signed_ticket))return Result::Denied;
        const auto now=time_inside(signed_ticket.ticket.issued,signed_ticket.ticket.expires);
        if(!now)return Result::Denied;
        const auto before=resource_.commitment();
        if(!witness_.matches(before))return Result::Denied;
        auto approved=signed_ticket.ticket;
        approved.prechecked=true; // only after independent signature verification
        const auto result=resource_.apply(approved,*now);
        // An independent update is NOT atomic with the SQLite effect transaction.
        // A failure leaves the outcome unknown and blocks subsequent requests.
        if(!witness_.advance(before,resource_.commitment()))return Result::UnknownEffect;
        return result;
    }
    bool revoke(const SignedRevocation& signed_revocation){
        std::lock_guard<std::mutex> guard(mutex_);
        if(!revoker_.verify(signed_revocation))return false;
        const auto& r=signed_revocation.request;
        if(r.resource!=resource_id_ || r.realm!=realm_id_ || r.revision!=revision_ ||
           r.epoch!=resource_.state().epoch)return false;
        const auto now=time_inside(r.issued,r.expires);
        if(!now)return false;
        const auto before=resource_.commitment();
        if(!witness_.matches(before))return false;
        const bool result=resource_.revoke(*now);
        if(!witness_.advance(before,resource_.commitment()))
            throw std::runtime_error("revocation outcome unknown: manual reconciliation needed");
        return result;
    }
    durable::Snapshot state(){return resource_.state();}
    bool inspect_integrity(){return resource_.inspect_integrity() && witness_.matches(resource_.commitment());}
};
} // namespace wayrest::research::signed_resource
