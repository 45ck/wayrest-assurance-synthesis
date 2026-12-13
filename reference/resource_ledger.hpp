#pragma once
// EXPERIMENTAL: SQLite resource-side effect ledger, not a trust anchor or network API.
// Exactly-once applies ONLY to the synthetic effect inside the SAME SQLite transaction.
// No cryptographic authentication, trusted clock, physical actuation or off-host quorum.
#include <sqlite3.h>
#include <array>
#include <unistd.h>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <stdexcept>
#include <string>
#include <set>
#include <utility>

namespace wayrest::research::durable {

struct Policy {
    std::string resource;
    std::int64_t revision = 1;
    std::set<std::string> operations;
    std::string realm; // separately provisioned deployment/tenant identity
};
struct Ticket {
    std::string id, resource, operation, digest;
    std::int64_t epoch, revision, issued, expires;
    bool prechecked; // synthetic assumption, NOT verified by this reference
    std::string realm;
};
enum class Result { Applied, AlreadyApplied, Denied, UnknownEffect };
enum class OpenMode { ExistingOnly, ExplicitBootstrap };
enum class CrashPoint { None, AfterReceiptInsert, AfterSyntheticEffect, AfterCommit };
struct Snapshot { std::int64_t epoch, revision, last_time, sequence, counter; bool quarantined; };

class SqliteError final : public std::runtime_error {
public:
    explicit SqliteError(const std::string& msg): std::runtime_error(msg) {}
};

class Statement {
    sqlite3_stmt* stmt_ = nullptr;
    sqlite3* db_ = nullptr;
public:
    Statement(sqlite3* db, const char* sql): db_(db) {
        if(sqlite3_prepare_v2(db,sql,-1,&stmt_,nullptr)!=SQLITE_OK)
            throw SqliteError(sqlite3_errmsg(db));
    }
    ~Statement() {sqlite3_finalize(stmt_);}
    Statement(const Statement&) = delete;
    Statement& operator=(const Statement&) = delete;
    void bind(int i,const std::string& v) {
        if(sqlite3_bind_text(stmt_,i,v.data(),static_cast<int>(v.size()),SQLITE_TRANSIENT)!=SQLITE_OK)
            throw SqliteError(sqlite3_errmsg(db_));
    }
    void bind(int i,std::int64_t v) {
        if(sqlite3_bind_int64(stmt_,i,v)!=SQLITE_OK)
            throw SqliteError(sqlite3_errmsg(db_));
    }
    bool row() {
        int rc=sqlite3_step(stmt_);
        if(rc==SQLITE_ROW) return true;
        if(rc==SQLITE_DONE) return false;
        throw SqliteError(sqlite3_errmsg(db_));
    }
    void done() {if(row()) throw SqliteError("unexpected result row");}
    std::int64_t n(int i) const {return sqlite3_column_int64(stmt_,i);}
    std::string s(int i) const {
        const auto* p=reinterpret_cast<const char*>(sqlite3_column_text(stmt_,i));
        return p ? std::string(p,static_cast<size_t>(sqlite3_column_bytes(stmt_,i))):std::string{};
    }
};

class Resource {
    sqlite3* db_ = nullptr;
    OpenMode open_mode_;
    void exec(const char* sql) {
        char* error=nullptr;
        if(sqlite3_exec(db_,sql,nullptr,nullptr,&error)!=SQLITE_OK){
            std::string msg=error?error:sqlite3_errmsg(db_);sqlite3_free(error);throw SqliteError(msg);
        }
    }
    struct Tx {
        Resource& owner; bool open=true;
        explicit Tx(Resource& r):owner(r){owner.exec("BEGIN IMMEDIATE");}
        void commit(){owner.exec("COMMIT");open=false;}
        ~Tx(){if(open)sqlite3_exec(owner.db_,"ROLLBACK",nullptr,nullptr,nullptr);}
    };
    static std::string safe(const std::string& value) {
        if(value.empty() || value.size()>512) throw std::invalid_argument("invalid name or digest length");
        return value;
    }
    void put_last_time(std::int64_t now) {
        Statement q(db_,"UPDATE state SET last_time = ? WHERE singleton=1");q.bind(1,now);q.done();
    }
    void quarantine() {exec("UPDATE state SET quarantined=1 WHERE singleton=1");}
    bool healthy(Snapshot s) {
        Statement check(db_,"SELECT COUNT(*),COALESCE(MAX(seq),0) FROM receipts");
        if(!check.row()) throw SqliteError("count missing");
        return s.sequence==s.counter && s.counter==check.n(0) && s.sequence==check.n(1);
    }
public:
    explicit Resource(const std::string& path,const Policy& expected, OpenMode mode=OpenMode::ExistingOnly) : open_mode_(mode){
        if(expected.revision<=0 || expected.operations.empty())throw std::invalid_argument("invalid policy");
        safe(expected.resource);
        safe(expected.realm);
        const bool exists=std::filesystem::exists(path);
        if(mode==OpenMode::ExistingOnly && !exists)
            throw SqliteError("missing authority store: explicit bootstrap required");
        if(mode==OpenMode::ExplicitBootstrap && exists)
            throw SqliteError("bootstrap on existing authority store refused");
        for(const auto& op:expected.operations)safe(op);
        if(sqlite3_open_v2(path.c_str(),&db_,SQLITE_OPEN_READWRITE|
                (mode==OpenMode::ExplicitBootstrap?SQLITE_OPEN_CREATE:0)|SQLITE_OPEN_FULLMUTEX,nullptr)!=SQLITE_OK){
            std::string msg=db_?sqlite3_errmsg(db_):"cannot open SQLite";
            if(db_) sqlite3_close(db_);
            db_=nullptr;
            throw SqliteError(msg);
        }
        try {
            sqlite3_busy_timeout(db_,10000);
            exec("PRAGMA journal_mode=WAL");
            exec("PRAGMA synchronous=FULL");
            exec("PRAGMA foreign_keys=ON");
            exec("CREATE TABLE IF NOT EXISTS state (singleton INTEGER PRIMARY KEY CHECK(singleton=1),"
                 " resource TEXT NOT NULL, realm TEXT NOT NULL, revision INTEGER NOT NULL, epoch INTEGER NOT NULL,"
                 " last_time INTEGER NOT NULL, sequence INTEGER NOT NULL, counter INTEGER NOT NULL,"
                 " quarantined INTEGER NOT NULL CHECK(quarantined IN (0,1)))");
            exec("CREATE TABLE IF NOT EXISTS operations(op TEXT PRIMARY KEY NOT NULL)");
            exec("CREATE TABLE IF NOT EXISTS trusted_keys (role TEXT PRIMARY KEY NOT NULL, public_key TEXT NOT NULL)");
            exec("CREATE TABLE IF NOT EXISTS receipts(id TEXT PRIMARY KEY NOT NULL,resource TEXT NOT NULL,"
                 " op TEXT NOT NULL, digest TEXT NOT NULL, seq INTEGER UNIQUE NOT NULL)");
            Tx tx(*this);
            Statement found(db_,"SELECT resource,realm,revision FROM state WHERE singleton=1");
            if(!found.row()){
                if(mode!=OpenMode::ExplicitBootstrap)
                    throw SqliteError("authority store uninitialised");
                Statement put(db_,"INSERT INTO state VALUES(1,?, ?, ?, 0, 0, 0, 0, 0)");
                put.bind(1,expected.resource);put.bind(2,expected.realm);put.bind(3,expected.revision);put.done();
                for(const auto& op:expected.operations){
                    Statement opq(db_,"INSERT INTO operations(op) VALUES(?)");opq.bind(1,op);opq.done();
                }
            }else{
                if(found.s(0)!=expected.resource || found.s(1)!=expected.realm || found.n(2)!=expected.revision)
                    throw std::invalid_argument("policy identity mismatch");
                std::set<std::string> actual;Statement ops(db_,"SELECT op FROM operations");
                while(ops.row())actual.insert(ops.s(0));
                if(actual!=expected.operations)throw std::invalid_argument("permission set substitution");
            }
            tx.commit();
        }catch(...){sqlite3_close(db_);db_=nullptr;throw;}
    }
    Resource(const Resource&)=delete;
    Resource& operator=(const Resource&)=delete;
    ~Resource(){if(db_)sqlite3_close(db_);}
    Snapshot state() {
        Statement q(db_,"SELECT epoch,revision,last_time,sequence,counter,quarantined FROM state WHERE singleton=1");
        if(!q.row())throw SqliteError("missing protected state");
        return {q.n(0),q.n(1),q.n(2),q.n(3),q.n(4),q.n(5)!=0};
    }
    std::int64_t receipts() {
        Statement q(db_,"SELECT COUNT(*) FROM receipts");if(!q.row())throw SqliteError("missing receipt count");return q.n(0);
    }
    Result apply(const Ticket& t,std::int64_t now,CrashPoint crash=CrashPoint::None){
        Tx tx(*this);
        auto s=state();
        if(!healthy(s)){
            quarantine();tx.commit();return Result::Denied;
        }
        if(now<s.last_time){quarantine();tx.commit();return Result::Denied;}
        if(now>s.last_time)put_last_time(now);
        if(s.quarantined || !t.prechecked || t.epoch!=s.epoch || t.revision!=s.revision ||
           t.id.empty() || t.resource.empty() || t.operation.empty() || t.digest.empty() || t.realm.empty() ||
           t.resource.size()>512 || t.operation.size()>512 || t.id.size()>512 || t.digest.size()>512 || t.realm.size()>512 ||
           t.issued<0 || t.expires<=t.issued || now<t.issued || now>=t.expires){
            tx.commit();return Result::Denied;
        }
        {
            Statement check(db_,"SELECT op FROM operations WHERE op=?");check.bind(1,t.operation);
            if(!check.row()) {tx.commit();return Result::Denied;}
        }
        {
            // Check the protected realm BEFORE exposing idempotency state.
            Statement q(db_,"SELECT resource,realm FROM state WHERE singleton=1");
            if(!q.row() || q.s(0)!=t.resource || q.s(1)!=t.realm){tx.commit();return Result::Denied;}
        }
        {
            Statement q(db_,"SELECT resource,op,digest FROM receipts WHERE id=?");q.bind(1,t.id);
            if(q.row()){
                const bool same=q.s(0)==t.resource && q.s(1)==t.operation && q.s(2)==t.digest;
                tx.commit();return same?Result::AlreadyApplied:Result::Denied;
            }
        }
        if(s.sequence==std::numeric_limits<std::int64_t>::max()){
            quarantine();tx.commit();return Result::Denied;
        }
        const auto seq=s.sequence+1;
        {
            Statement ins(db_,"INSERT INTO receipts(id,resource,op,digest,seq) VALUES(?,?,?,?,?)");
            ins.bind(1,t.id);ins.bind(2,t.resource);ins.bind(3,t.operation);ins.bind(4,t.digest);ins.bind(5,seq);ins.done();
        }
        if(crash==CrashPoint::AfterReceiptInsert)::_exit(71);
        {
            Statement effect(db_,"UPDATE state SET sequence=?, counter=counter+1 WHERE singleton=1");
            effect.bind(1,seq);effect.done();
        }
        if(crash==CrashPoint::AfterSyntheticEffect)::_exit(72);
        tx.commit();
        if(crash==CrashPoint::AfterCommit)::_exit(73);
        return Result::Applied;
    }
    bool revoke(std::int64_t now){
        Tx tx(*this);auto s=state();
        if(!healthy(s)) {quarantine();tx.commit();return false;}
        if(now<s.last_time) {quarantine();tx.commit();return false;}
        if(s.quarantined || s.epoch==std::numeric_limits<std::int64_t>::max()){
            quarantine();tx.commit();return false;
        }
        Statement q(db_,"UPDATE state SET epoch=epoch+1,last_time=? WHERE singleton=1");q.bind(1,now);q.done();
        tx.commit();return true;
    }
    // Stored key pin guards accidental/unauthorised key substitution while the DB is intact.
    // It does NOT authenticate this store against a hostile administrator or a full rollback.
    void pin_role(const std::string& role,const std::array<unsigned char,32>& public_key){
        if(role!="approver" && role!="revoker")throw std::invalid_argument("unrecognised signing role");
        static constexpr char hex[]="0123456789abcdef";
        std::string encoded; encoded.reserve(64);
        for(const auto b:public_key){encoded.push_back(hex[b>>4]);encoded.push_back(hex[b&15]);}
        Tx tx(*this);
        Statement q(db_,"SELECT public_key FROM trusted_keys WHERE role=?");q.bind(1,role);
        if(q.row()){
            if(q.s(0)!=encoded)throw std::invalid_argument("signing key substitution");
        }else{
            if(open_mode_!=OpenMode::ExplicitBootstrap)
                throw std::invalid_argument("missing signing role: protected rotation required");
            Statement ins(db_,"INSERT INTO trusted_keys(role,public_key) VALUES(?,?)");
            ins.bind(1,role);ins.bind(2,encoded);ins.done();
        }
        tx.commit();
    }
    // Canonical, exact snapshot for a separately controlled witness. Unlike an SQLite
    // integrity check this contains every receipt identity, value and current authority.
    // A caller must obtain its expected value from an INDEPENDENT trusted channel.
    std::string commitment(){
        std::string out;
        auto add=[&](const std::string& x){out+=std::to_string(x.size());out+=':';out+=x;};
        auto s=state();
        add("Wayrest.Research.ResourceSnapshot.V1");
        add(std::to_string(s.epoch));add(std::to_string(s.revision));
        add(std::to_string(s.last_time));add(std::to_string(s.sequence));
        add(std::to_string(s.counter));add(s.quarantined?"1":"0");
        Statement identity(db_,"SELECT resource,realm FROM state WHERE singleton=1");
        if(!identity.row())throw SqliteError("missing authority identity");
        add(identity.s(0));add(identity.s(1));
        Statement keys(db_,"SELECT role,public_key FROM trusted_keys ORDER BY role");
        while(keys.row()){add(keys.s(0));add(keys.s(1));}
        Statement ops(db_,"SELECT op FROM operations ORDER BY op");
        while(ops.row())add(ops.s(0));
        Statement receipts(db_,"SELECT id,resource,op,digest,seq FROM receipts ORDER BY seq");
        while(receipts.row()){
            add(receipts.s(0));add(receipts.s(1));add(receipts.s(2));
            add(receipts.s(3));add(std::to_string(receipts.n(4)));
        }
        return out;
    }
    bool inspect_integrity() {
        Statement q(db_,"PRAGMA integrity_check");
        if(!q.row() || q.s(0)!="ok")return false;
        return healthy(state());
    }
};
} // namespace wayrest::research::durable
