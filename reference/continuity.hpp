#pragma once
// Synthetic, in-process authority continuity model. Not an authentication or physical execution boundary.
#include <cstdint>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>

namespace wayrest::research {

enum class EvidenceStatus { Supported, Refuted, Unknown, Inconsistent };
enum class CommitStatus { Applied, AlreadyApplied, Denied };

struct Request {
    std::string id;
    std::string resource;
    std::string operation;
    std::string effect_digest;
    bool operator==(const Request&) const = default;
};

struct Policy {
    std::string resource;
    std::uint64_t revision;
    std::set<std::string> operations;
};

struct LocalSnapshot { std::uint64_t epoch; std::uint64_t policy_revision; };
struct Receipt { Request request; std::uint64_t sequence; bool operator==(const Receipt&) const = default; };
struct Decision { CommitStatus status; std::uint64_t sequence; };

class Ticket {
    friend class Gate;
    Request request_;
    std::uint64_t epoch_;
    std::uint64_t policy_revision_;
    std::uint64_t issued_at_;
    std::uint64_t expires_at_;
    Ticket(Request request, std::uint64_t epoch, std::uint64_t rev, std::uint64_t issued,
           std::uint64_t expires)
        : request_(std::move(request)), epoch_(epoch), policy_revision_(rev),
          issued_at_(issued), expires_at_(expires) {}
public:
    const Request& request() const { return request_; }
};

// The anchor MUST be stored and governed independently of any rollback-prone local snapshot.
// This type only models that independence: it offers no hardware, cryptographic, or persistence guarantee.
class Anchor {
    friend class Gate;
    mutable std::mutex mu_;
    std::string resource_;
    std::set<std::string> operations_;
    std::uint64_t epoch_ = 0;
    std::uint64_t policy_revision_;
    std::uint64_t last_time_ = 0;
    std::uint64_t next_sequence_ = 0;
    bool quarantined_ = false;
    std::map<std::string, Receipt> applied_;
public:
    explicit Anchor(const Policy& policy) : resource_(policy.resource), operations_(policy.operations), policy_revision_(policy.revision) {
        if (resource_.empty() || policy_revision_ == 0 || policy.operations.empty())
            throw std::invalid_argument("invalid initial policy");
    }
};

class Gate {
    std::shared_ptr<Anchor> anchor_;
    mutable std::mutex mu_;
    Policy policy_;
    LocalSnapshot local_;
    // Always acquire anchor_::mu_ before Gate::mu_. All mutations are serialized by the anchor.
    bool ready_locked() const {
        return !anchor_->quarantined_ && local_.epoch == anchor_->epoch_ &&
               local_.policy_revision == anchor_->policy_revision_ &&
               policy_.revision == anchor_->policy_revision_ &&
               policy_.resource == anchor_->resource_ &&
               policy_.operations == anchor_->operations_;
    }
    bool time_locked(std::uint64_t now) {
        if (now < anchor_->last_time_) { anchor_->quarantined_ = true; return false; }
        anchor_->last_time_ = now;
        return true;
    }
public:
    Gate(std::shared_ptr<Anchor> anchor, Policy policy)
        : anchor_(std::move(anchor)), policy_(std::move(policy)), local_{0, 0} {
        if (!anchor_) throw std::invalid_argument("missing external anchor");
        std::scoped_lock lock(anchor_->mu_, mu_);
        if (policy_.resource != anchor_->resource_ ||
            policy_.revision != anchor_->policy_revision_ || policy_.operations != anchor_->operations_ ||
            policy_.operations.empty())
            throw std::invalid_argument("policy-anchor mismatch");
        local_ = {anchor_->epoch_, anchor_->policy_revision_};
    }
    Ticket prepare(const Request& request, EvidenceStatus appraisal,
                   std::uint64_t now, std::uint64_t duration) {
        std::scoped_lock lock(anchor_->mu_, mu_);
        if (!time_locked(now) || !ready_locked() || request.id.empty() ||
            request.resource != policy_.resource || request.operation.empty() ||
            request.effect_digest.empty() || !policy_.operations.count(request.operation) ||
            appraisal != EvidenceStatus::Supported || duration == 0 ||
            duration > std::numeric_limits<std::uint64_t>::max() - now)
            throw std::invalid_argument("not eligible to prepare");
        // Request IDs are globally single-use in this anchor, including across restored snapshots.
        if (anchor_->applied_.count(request.id))
            throw std::invalid_argument("request ID already applied");
        return Ticket(request, anchor_->epoch_, anchor_->policy_revision_, now, now + duration);
    }
    Decision commit(const Ticket& ticket, std::uint64_t now) {
        std::scoped_lock lock(anchor_->mu_, mu_);
        if (!time_locked(now) || !ready_locked() || ticket.epoch_ != anchor_->epoch_ ||
            ticket.policy_revision_ != anchor_->policy_revision_ ||
            ticket.request_.resource != policy_.resource ||
            !policy_.operations.count(ticket.request_.operation) ||
            now < ticket.issued_at_ || now >= ticket.expires_at_)
            return {CommitStatus::Denied, 0};
        auto it = anchor_->applied_.find(ticket.request_.id);
        if (it != anchor_->applied_.end()) {
            if (it->second.request == ticket.request_)
                return {CommitStatus::AlreadyApplied, it->second.sequence};
            return {CommitStatus::Denied, 0};
        }
        if (anchor_->next_sequence_ == std::numeric_limits<std::uint64_t>::max()) {
            anchor_->quarantined_ = true;
            return {CommitStatus::Denied, 0};
        }
        auto sequence = ++anchor_->next_sequence_;
        anchor_->applied_.emplace(ticket.request_.id, Receipt{ticket.request_, sequence});
        return {CommitStatus::Applied, sequence};
    }
    bool revoke(std::uint64_t now) {
        std::scoped_lock lock(anchor_->mu_, mu_);
        if (!time_locked(now) || !ready_locked()) return false;
        if (anchor_->epoch_ == std::numeric_limits<std::uint64_t>::max()) {
            anchor_->quarantined_ = true; return false;
        }
        local_.epoch = ++anchor_->epoch_;
        return true;
    }
    bool revise_policy(Policy next, std::uint64_t now) {
        std::scoped_lock lock(anchor_->mu_, mu_);
        if (!time_locked(now) || !ready_locked() || next.resource != policy_.resource ||
            next.revision <= anchor_->policy_revision_ || next.operations.empty()) return false;
        anchor_->policy_revision_ = next.revision;
        anchor_->operations_ = next.operations;
        local_.policy_revision = next.revision;
        policy_ = std::move(next);
        return true;
    }
    LocalSnapshot snapshot() const {
        std::scoped_lock lock(mu_); return local_;
    }
    void restore_local_for_test(LocalSnapshot snapshot) {
        std::scoped_lock lock(mu_); local_ = snapshot;
    }
    std::size_t committed_count() const {
        std::scoped_lock lock(anchor_->mu_); return anchor_->applied_.size();
    }
    std::uint64_t current_epoch() const {
        std::scoped_lock lock(anchor_->mu_); return anchor_->epoch_;
    }
    bool quarantined() const {
        std::scoped_lock lock(anchor_->mu_); return anchor_->quarantined_;
    }
};
} // namespace wayrest::research
