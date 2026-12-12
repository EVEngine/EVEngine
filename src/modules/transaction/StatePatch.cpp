#include "transaction/StatePatch.h"

#include "common/Capability.h"
#include "common/Exception.h"
#include "common/Json.h"
#include "common/SquirrelBinding.h"
#include "common/SquirrelOwnership.h"
#include "common/StateAccess.h"
#include "common/Value.h"
#include "transaction/StatePatchStateAccessAdapter.h"

#include <simplesquirrel/simplesquirrel.hpp>

#include <algorithm>
#include <exception>
#include <functional>
#include <iomanip>
#include <iterator>
#include <limits>
#include <sstream>
#include <type_traits>

namespace eve::statepatch {
namespace {

template <class Value>
ssq::Object scriptSnapshot(HSQUIRRELVM vm, const Value* value) {
    if (!value) return ssq::Object(vm);
    auto owned = eve::script::makeOwnedSquirrelInstance<Value>(vm, std::make_unique<Value>(*value));
    if (!owned) throw eve::Exception("%s", owned.status().describe().c_str());
    return std::move(owned).takeValue();
}

eve::Result<void> staleOwner(const char* target) {
    return eve::Result<void>::failure(eve::Diagnostic::error(
        eve::DiagnosticCode::StaleHandle, "Transaction module is no longer loaded", target, {}, "statepatch.squirrel"));
}

/** @brief Script-owned handle proxy; the state store remains module-owned. */
struct ScriptStateStore {
    ScriptStateStore(StateStoreHandleRef value, const std::shared_ptr<StateStoreRegistry>& registry)
        : reference(value), owner(registry) {}
    ~ScriptStateStore() noexcept { release().ignore("script state-patch store proxy destruction"); }

    eve::script::Borrowed<Store> resolve() const noexcept {
        auto registry = owner.lock();
        return registry ? registry->resolve(reference) : eve::script::Borrowed<Store>();
    }
    bool isStale() const noexcept {
        auto registry = owner.lock();
        return !registry || registry->isStale(reference);
    }
    eve::Result<void> release() const {
        auto registry = owner.lock();
        return registry ? registry->release(reference) : staleOwner("store");
    }

    StateStoreHandleRef reference;
    std::weak_ptr<StateStoreRegistry> owner;
};

/** @brief Script-owned batch proxy; the Store remains the authoritative owner. */
struct ScriptStateBatch {
    ScriptStateBatch(StateBatchHandleRef value, const std::shared_ptr<StateStoreRegistry>& registry)
        : reference(value), owner(registry) {}
    ~ScriptStateBatch() noexcept { release().ignore("script state-patch batch proxy destruction"); }

    eve::script::Borrowed<PatchBatch> resolve() const noexcept {
        auto registry = owner.lock();
        return registry ? registry->resolveBatch(reference) : eve::script::Borrowed<PatchBatch>();
    }
    bool isStale() const noexcept {
        auto registry = owner.lock();
        return !registry || registry->isBatchStale(reference);
    }
    eve::Result<void> release() const {
        auto registry = owner.lock();
        return registry ? registry->releaseBatch(reference) : staleOwner("batch");
    }

    StateBatchHandleRef reference;
    std::weak_ptr<StateStoreRegistry> owner;
};

template <class Ref, class Proxy>
ssq::Table makeOwnedProxy(HSQUIRRELVM vm, eve::Result<Ref>&& reference,
                          const std::shared_ptr<StateStoreRegistry>& owner) {
    if (!reference) return eve::script::projectStatusResult(vm, reference.status());
    const Ref ref    = std::move(reference).takeValue();
    auto      object = eve::script::makeOwnedSquirrelInstance<Proxy>(vm, std::make_unique<Proxy>(ref, owner));
    if (!object) {
        const eve::Status status = object.status();
        object.ignore("failed to create owned state-patch proxy");
        return eve::script::projectStatusResult(vm, status);
    }
    ssq::Object owned = std::move(object).takeValue();
    auto        result = eve::script::projectStatusResult(vm, eve::Status::success(eve::StatusCode::Applied));
    result.set("value", owned);
    result.set("ownership", std::string("owned"));
    result.set("ownerEpoch", static_cast<std::int64_t>(ref.ownerEpoch));
    result.set("handle", static_cast<std::int64_t>(ref.packed()));
    return result;
}

std::string quote(const std::string& value) {
    return eve::json::quoteString(value, eve::json::StringEscapeStyle::Canonical);
}

std::string canonicalJson(const eve::json::Value& value) {
    if (value.isNull()) return "null";
    if (value.isBool()) return value.asBool() ? "true" : "false";
    if (value.isNumber()) {
        if (value.isInt64()) return std::to_string(value.asInt64());
        auto number = eve::Value(value.asDouble()).toJson().expect("parsed JSON number must serialize");
        // Keep the Store's existing equivalence between integral spellings such as 1 and 1.0.
        if (number.ends_with(".0")) number.resize(number.size() - 2);
        return number;
    }
    if (value.isString()) return quote(value.asString());
    if (value.isArray()) {
        std::string out = "[";
        for (size_t i = 0; i < value.size(); ++i) {
            if (i) out += ',';
            out += canonicalJson(value.at(i));
        }
        return out + ']';
    }
    if (value.isObject()) {
        auto keys = value.keys();
        std::sort(keys.begin(), keys.end());
        std::string out = "{";
        for (size_t i = 0; i < keys.size(); ++i) {
            if (i) out += ',';
            out += quote(keys[i]) + ':' + canonicalJson(value.get(keys[i].c_str()));
        }
        return out + '}';
    }
    return {};
}

bool normalize(const std::string& input, std::string& output) {
    auto document = eve::json::Document::parse(input);
    if (!document.valid()) return false;
    output = canonicalJson(document.root());
    return true;
}

bool parseU64(const eve::json::Value& value, uint64_t& output) {
    if (!value.isString()) return false;
    auto parsed = eve::json::scanUnsignedInteger(value.asString(), eve::json::UnsignedIntegerSyntax::LegacyStoull);
    if (!parsed) return false;
    output = parsed.value().value;
    return parsed.value().consumed == parsed.value().size;
}

eve::LogicalId statePatchSchema() {
    const auto schema = eve::LogicalId::parse("statepatch:store");
    if (!schema) std::terminate();
    return *schema;
}

const eve::SnapshotMigrationChain& statePatchMigrations() {
    static const eve::SnapshotMigrationChain chain = [] {
        eve::SnapshotMigrationChain result;
        const auto                  registration =
            result.add(statePatchSchema(), eve::SchemaVersion(0), eve::SchemaVersion(1),
                       [](const eve::Value& payload) -> eve::Result<eve::Value> {
                           const auto* object = payload.getIf<eve::Value::Object>();
                           if (!object)
                               return eve::Result<eve::Value>::failure(eve::Diagnostic::error(
                                   eve::DiagnosticCode::ParseError, "state patch payload must be an object"));
                           eve::Value::Object migrated = *object;
                           if (!migrated.contains("version")) migrated.emplace("version", eve::Value(std::int64_t(1)));
                           return eve::Result<eve::Value>::success(eve::Value(std::move(migrated)));
                       });
        if (!registration.ok()) std::terminate();
        return result;
    }();
    return chain;
}

}  // namespace

Store::Store(eve::PersistentId instanceId) : instanceId_(instanceId) {}

PatchAppendStatus PatchBatch::set(const std::string& subject, const std::string& key, const std::string& jsonValue) {
    std::string value;
    const bool  valid = normalize(jsonValue, value);
    operations_.push_back({false, subject, key, value, std::nullopt, valid ? "" : "value must be valid JSON"});
    return valid ? PatchAppendStatus::Appended : PatchAppendStatus::InvalidJson;
}

PatchAppendStatus PatchBatch::setExpected(const std::string& subject, const std::string& key,
                                          const std::string& jsonValue, const std::string& expectedJson) {
    std::string value;
    std::string expected;
    const bool  valueValid    = normalize(jsonValue, value);
    const bool  expectedValid = normalize(expectedJson, expected);
    std::string error;
    if (!valueValid) error = "value must be valid JSON";
    if (!expectedValid)
        error = error.empty() ? "expected value must be valid JSON" : error + "; expected value must be valid JSON";
    operations_.push_back({false, subject, key, value, expected, error});
    return valueValid && expectedValid ? PatchAppendStatus::Appended : PatchAppendStatus::InvalidJson;
}

PatchAppendStatus PatchBatch::remove(const std::string& subject, const std::string& key) {
    operations_.push_back({true, subject, key, {}, std::nullopt, {}});
    return PatchAppendStatus::Appended;
}

PatchAppendStatus PatchBatch::removeExpected(const std::string& subject, const std::string& key,
                                             const std::string& expectedJson) {
    std::string expected;
    const bool  valid = normalize(expectedJson, expected);
    operations_.push_back({true, subject, key, {}, expected, valid ? "" : "expected value must be valid JSON"});
    return valid ? PatchAppendStatus::Appended : PatchAppendStatus::InvalidJson;
}

void PatchBatch::clear() {
    operations_.clear();
    result_ = {};
}

int PatchBatch::size() const { return static_cast<int>(operations_.size()); }

const PatchResult& PatchBatch::result() const { return result_; }

eve::Result<PatchBatchHandleRef> Store::newBatch() { return batches_.emplace(std::make_unique<PatchBatch>()); }

eve::script::Borrowed<PatchBatch> Store::resolveBatch(PatchBatchHandleRef reference) noexcept {
    return batches_.resolve(reference);
}

eve::Result<void> Store::releaseBatch(PatchBatchHandleRef reference) { return batches_.erase(reference); }

bool Store::isBatchStale(PatchBatchHandleRef reference) const noexcept {
    if (!reference.isValid()) return false;
    return batches_.isStale(reference);
}

namespace {

eve::Result<PatchCommitInfo> patchCommitFailure(const PatchResult& result) {
    eve::StatusCode              statusCode     = eve::StatusCode::Failed;
    eve::DiagnosticCode          diagnosticCode = eve::DiagnosticCode::Failed;
    std::vector<eve::Diagnostic> diagnostics;
    for (const auto& error : result.errors) {
        if (error.code == "conflict") {
            statusCode     = eve::StatusCode::Conflict;
            diagnosticCode = eve::DiagnosticCode::Conflict;
        } else if (statusCode == eve::StatusCode::Failed && error.code.starts_with("invalid_")) {
            statusCode     = eve::StatusCode::Rejected;
            diagnosticCode = eve::DiagnosticCode::InvalidArgument;
        }
        eve::DiagnosticDetails details;
        details.emplace_back("rule", error.code);
        details.emplace_back("operationIndex", std::to_string(error.operationIndex));
        if (!error.subject.empty()) details.emplace_back("subject", error.subject);
        if (!error.key.empty()) details.emplace_back("key", error.key);
        diagnostics.push_back(eve::Diagnostic::error(
            diagnosticCode, error.message.empty() ? "state patch batch was rejected" : error.message,
            "statepatch[" + std::to_string(error.operationIndex) + "]", std::move(details), "statepatch.commit"));
    }
    if (diagnostics.empty())
        diagnostics.push_back(eve::Diagnostic::error(eve::DiagnosticCode::Failed,
                                                     "state patch batch could not be prepared", "statepatch", {},
                                                     "statepatch.commit"));
    return eve::Result<PatchCommitInfo>::failure(eve::Status(statusCode, std::move(diagnostics)));
}

}  // namespace

eve::Result<PatchCommitInfo> Store::commit(PatchBatch* batch) {
    if (!batch)
        return eve::Result<PatchCommitInfo>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::InvalidArgument, "patch batch must not be null", "batch", {}, "statepatch.commit"));
    batch->result_                = {};
    batch->result_.revisionBefore = revision_;
    batch->result_.revisionAfter  = revision_;
    Values staged                 = values_;
    decltype(dirty_) touched;
    for (size_t i = 0; i < batch->operations_.size(); ++i) {
        const auto& operation = batch->operations_[i];
        auto        fail      = [&](const std::string& code, const std::string& message) {
            batch->result_.errors.push_back({static_cast<int>(i), operation.subject, operation.key, code, message});
        };
        if (operation.subject.empty()) fail("invalid_subject", "subject must not be empty");
        if (operation.key.empty()) fail("invalid_key", "key must not be empty");
        if (!operation.inputError.empty()) fail("invalid_json", operation.inputError);
        if (!batch->result_.errors.empty() && batch->result_.errors.back().operationIndex == static_cast<int>(i))
            continue;
        const auto subjectIt = staged.find(operation.subject);
        const auto valueIt   = subjectIt == staged.end() ? std::map<std::string, Value>::const_iterator{}
                                                         : subjectIt->second.find(operation.key);
        const bool exists    = subjectIt != staged.end() && valueIt != subjectIt->second.end();
        if (operation.expected && (!exists || valueIt->second.json != *operation.expected)) {
            fail("conflict", "current value does not match expected JSON");
            continue;
        }
        touched.emplace(operation.subject, operation.key);
        if (operation.remove) {
            if (exists) {
                staged[operation.subject].erase(operation.key);
                if (staged[operation.subject].empty()) staged.erase(operation.subject);
            }
        } else {
            staged[operation.subject][operation.key].json = operation.value;
        }
    }
    if (!batch->result_.errors.empty()) return patchCommitFailure(batch->result_);

    std::vector<ChangeEvent> changes;
    for (auto entry = touched.begin(); entry != touched.end();) {
        const auto& [subject, key] = *entry;
        const auto oldSubject = values_.find(subject);
        const auto newSubject = staged.find(subject);
        const auto oldValue =
            oldSubject == values_.end() ? std::map<std::string, Value>::const_iterator{} : oldSubject->second.find(key);
        const auto newValue =
            newSubject == staged.end() ? std::map<std::string, Value>::const_iterator{} : newSubject->second.find(key);
        const bool had = oldSubject != values_.end() && oldValue != oldSubject->second.end();
        const bool has = newSubject != staged.end() && newValue != newSubject->second.end();
        if (had == has && (!had || oldValue->second.json == newValue->second.json)) {
            entry = touched.erase(entry);
            continue;
        }
        changes.push_back(
            {0, 0, subject, key, had ? oldValue->second.json : "", has ? newValue->second.json : "", !has});
        ++entry;
    }
    if (!changes.empty()) {
        if (revision_ == std::numeric_limits<uint64_t>::max() ||
            nextSequence_ > std::numeric_limits<uint64_t>::max() - changes.size()) {
            batch->result_.errors.push_back({-1, {}, {}, "revision_exhausted", "revision or event sequence exhausted"});
            return patchCommitFailure(batch->result_);
        }
        const auto nextRevision = revision_ + 1;
        auto       sequence     = nextSequence_;
        for (auto& change : changes) {
            if (!change.removed) staged.at(change.subject).at(change.key).revision = nextRevision;
            change.sequence = sequence++;
            change.revision = nextRevision;
        }
        // The batched append preserves the usual vector growth and is the last operation that can allocate.
        static_assert(std::is_nothrow_move_constructible_v<ChangeEvent>);
        events_.insert(events_.end(), std::make_move_iterator(changes.begin()), std::make_move_iterator(changes.end()));
        dirty_.merge(touched);
        values_.swap(staged);
        revision_     = nextRevision;
        nextSequence_ = sequence;
    }
    batch->result_.success       = true;
    batch->result_.changedCount  = static_cast<int>(changes.size());
    batch->result_.revisionAfter = revision_;
    PatchCommitInfo info{batch->result_.changedCount, batch->result_.revisionBefore, batch->result_.revisionAfter};
    return eve::Result<PatchCommitInfo>::success(
        info, eve::Status::success(info.changedCount == 0 ? eve::StatusCode::NoOp : eve::StatusCode::Applied));
}

bool Store::has(const std::string& subject, const std::string& key) const {
    const auto found = values_.find(subject);
    return found != values_.end() && found->second.find(key) != found->second.end();
}

std::string Store::get(const std::string& subject, const std::string& key) const {
    const auto found = values_.find(subject);
    if (found == values_.end()) return {};
    const auto value = found->second.find(key);
    return value == found->second.end() ? std::string{} : value->second.json;
}

uint64_t Store::valueRevision(const std::string& subject, const std::string& key) const {
    const auto found = values_.find(subject);
    if (found == values_.end()) return 0;
    const auto value = found->second.find(key);
    return value == found->second.end() ? 0 : value->second.revision;
}

uint64_t Store::revision() const { return revision_; }

int Store::querySubjects() {
    query_.clear();
    for (const auto& [subject, entries] : values_) query_.push_back(subject);
    return static_cast<int>(query_.size());
}

int Store::queryKeys(const std::string& subject) {
    query_.clear();
    const auto found = values_.find(subject);
    if (found != values_.end())
        for (const auto& [key, value] : found->second) query_.push_back(key);
    return static_cast<int>(query_.size());
}

std::string Store::queryAt(int index) const {
    return index >= 0 && static_cast<size_t>(index) < query_.size() ? query_[static_cast<size_t>(index)]
                                                                    : std::string{};
}

int Store::queryDirty() {
    dirtyQuery_.assign(dirty_.begin(), dirty_.end());
    return static_cast<int>(dirtyQuery_.size());
}

std::string Store::dirtySubjectAt(int index) const {
    return index >= 0 && static_cast<size_t>(index) < dirtyQuery_.size() ? dirtyQuery_[static_cast<size_t>(index)].first
                                                                         : std::string{};
}

std::string Store::dirtyKeyAt(int index) const {
    return index >= 0 && static_cast<size_t>(index) < dirtyQuery_.size()
               ? dirtyQuery_[static_cast<size_t>(index)].second
               : std::string{};
}

void Store::clearDirty() {
    dirty_.clear();
    dirtyQuery_.clear();
}

int Store::eventCount() const { return static_cast<int>(events_.size()); }

const ChangeEvent* Store::eventAt(int index) const {
    return index >= 0 && static_cast<size_t>(index) < events_.size() ? &events_[static_cast<size_t>(index)] : nullptr;
}

void Store::clearEvents() { events_.clear(); }

std::string Store::snapshotJson() const {
    std::ostringstream out;
    out << "{\"version\":1,\"revision\":" << quote(std::to_string(revision_))
        << ",\"nextSequence\":" << quote(std::to_string(nextSequence_)) << ",\"values\":[";
    bool first = true;
    for (const auto& [subject, entries] : values_)
        for (const auto& [key, value] : entries) {
            if (!first) out << ',';
            first = false;
            out << "{\"subject\":" << quote(subject) << ",\"key\":" << quote(key)
                << ",\"revision\":" << quote(std::to_string(value.revision)) << ",\"value\":" << value.json << '}';
        }
    out << "],\"dirty\":[";
    first = true;
    for (const auto& [subject, key] : dirty_) {
        if (!first) out << ',';
        first = false;
        out << "[" << quote(subject) << ',' << quote(key) << ']';
    }
    return out.str() + "]}";
}

eve::Result<void> Store::restoreJson(const std::string& json) {
    std::string parseError;
    auto        document = eve::json::Document::parse(json, &parseError);
    if (!document.valid())
        return eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::ParseError, parseError.empty() ? "invalid state patch snapshot" : parseError,
                                                             "$", {}, "statepatch.store.restoreJson"));

    const auto root = document.root();
    if (!root.isObject()) return eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::ParseError, "snapshot root must be an object",
                                                             "$", {}, "statepatch.store.restoreJson"));

    uint64_t restoredRevision = 0;
    uint64_t restoredSequence = 0;
    if (root.getInt("version") != 1) return eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::ParseError, "unsupported state patch snapshot version",
                                                             "$.version", {}, "statepatch.store.restoreJson"));
    if (!parseU64(root.get("revision"), restoredRevision))
        return eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::ParseError, "snapshot revision must be a decimal string",
                                                             "$.revision", {}, "statepatch.store.restoreJson"));
    if (!parseU64(root.get("nextSequence"), restoredSequence) || restoredSequence == 0)
        return eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::ParseError, "snapshot nextSequence must be a non-zero decimal string",
                                                             "$.nextSequence", {}, "statepatch.store.restoreJson"));

    const auto values = root.get("values");
    const auto dirty  = root.get("dirty");
    if (!values.isArray() || !dirty.isArray()) {
        return eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::ParseError, "values and dirty must be arrays",
                                                             "$", {}, "statepatch.store.restoreJson"));
    }
    Values                                        restoredValues;
    std::set<std::pair<std::string, std::string>> restoredDirty;
    for (size_t i = 0; i < values.size(); ++i) {
        const auto item          = values.at(i);
        uint64_t   valueRevision = 0;
        if (!item.isObject() || item.getString("subject").empty() || item.getString("key").empty() ||
            !parseU64(item.get("revision"), valueRevision) || valueRevision > restoredRevision || !item.get("value")) {
            return eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::ParseError, "invalid value at index " + std::to_string(i),
                                                             "$.values[" + std::to_string(i) + "]", {}, "statepatch.store.restoreJson"));
        }
        const auto subject = item.getString("subject");
        const auto key     = item.getString("key");
        if (restoredValues[subject].contains(key)) {
            return eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::ParseError, "duplicate subject and key",
                                                             "$.values[" + std::to_string(i) + "]", {}, "statepatch.store.restoreJson"));
        }
        restoredValues[subject][key] = {canonicalJson(item.get("value")), valueRevision};
    }
    for (size_t i = 0; i < dirty.size(); ++i) {
        const auto item = dirty.at(i);
        if (!item.isArray() || item.size() != 2 || !item.at(0).isString() || !item.at(1).isString() ||
            item.at(0).asString().empty() || item.at(1).asString().empty()) {
            return eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::ParseError, "invalid dirty key at index " + std::to_string(i),
                                                             "$.dirty[" + std::to_string(i) + "]", {}, "statepatch.store.restoreJson"));
        }
        restoredDirty.emplace(item.at(0).asString(), item.at(1).asString());
    }
    values_       = std::move(restoredValues);
    dirty_        = std::move(restoredDirty);
    revision_     = restoredRevision;
    nextSequence_ = restoredSequence;
    events_.clear();
    query_.clear();
    dirtyQuery_.clear();
    batches_.clear();
    return eve::Result<void>::success();
}

eve::Result<eve::SnapshotEnvelope> Store::snapshot(const eve::SnapshotHashProvider& hashProvider) const {
    auto payload = eve::Value::fromJson(snapshotJson());
    if (!payload.ok()) return eve::Result<eve::SnapshotEnvelope>::failure(payload.status());
    return eve::makeSnapshotEnvelope("statepatch.store", statePatchSchema(), eve::SchemaVersion(1), instanceId_,
                                     eve::Revision(revision_), tick_, std::move(payload).takeValue(), hashProvider);
}

eve::Result<void> Store::restoreSnapshot(const eve::SnapshotEnvelope&     source,
                                         const eve::SnapshotHashProvider& hashProvider) {
    if (source.type != "statepatch.store" || source.schema != statePatchSchema())
        return eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument,
                                                                 "snapshot does not belong to statepatch::Store"));
    if (!instanceId_.isNil() && source.instanceId != instanceId_)
        return eve::Result<void>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::Conflict, "snapshot instanceId does not match statepatch::Store"));
    auto migrated = statePatchMigrations().migrate(source, eve::SchemaVersion(1), hashProvider);
    if (!migrated.ok()) return eve::Result<void>::failure(migrated.status());
    const auto& candidateEnvelope = migrated.value();
    auto        metadata = eve::validateSnapshotPayloadMetadata(candidateEnvelope.payload, candidateEnvelope.revision,
                                                                candidateEnvelope.tick);
    if (!metadata.ok()) return eve::Result<void>::failure(metadata.status());
    auto payload = candidateEnvelope.payload.toJson();
    if (!payload.ok()) return eve::Result<void>::failure(payload.status());

    Store candidate(instanceId_);
    auto  restored = candidate.restoreJson(std::move(payload).takeValue());
    if (!restored.ok()) return eve::Result<void>::failure(restored.status());
    if (candidate.revision_ != candidateEnvelope.revision.value())
        return eve::Result<void>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::Conflict, "state patch payload revision disagrees with snapshot envelope"));
    candidate.instanceId_ = candidateEnvelope.instanceId;
    candidate.tick_       = candidateEnvelope.tick;
    *this                 = std::move(candidate);
    return eve::Result<void>::success();
}

eve::Result<std::string> Store::snapshotEnvelopeJson(const eve::SnapshotHashProvider& hashProvider) const {
    auto value = snapshot(hashProvider);
    if (!value.ok()) return eve::Result<std::string>::failure(value.status());
    return std::move(value).andThen(
        [](eve::SnapshotEnvelope&& envelope) { return eve::serializeSnapshotEnvelope(envelope); });
}

eve::Result<void> Store::restoreSnapshotJson(std::string_view json, const eve::SnapshotHashProvider& hashProvider) {
    auto source = eve::parseSnapshotEnvelope(json, hashProvider);
    if (!source.ok()) return eve::Result<void>::failure(source.status());
    return restoreSnapshot(std::move(source).takeValue(), hashProvider);
}

void Store::copyTransactionStateFrom(const Store& source) {
    values_       = source.values_;
    revision_     = source.revision_;
    nextSequence_ = source.nextSequence_;
    dirty_        = source.dirty_;
    events_       = source.events_;
    query_.clear();
    dirtyQuery_.clear();
    batches_.clear();
}

void Store::swapTransactionState(Store& other) noexcept {
    values_.swap(other.values_);
    std::swap(revision_, other.revision_);
    std::swap(nextSequence_, other.nextSequence_);
    dirty_.swap(other.dirty_);
    events_.swap(other.events_);
    query_.clear();
    dirtyQuery_.clear();
    other.query_.clear();
    other.dirtyQuery_.clear();
}

bool Store::transactionStateEquals(const Store& other) const {
    if (revision_ != other.revision_ || nextSequence_ != other.nextSequence_ || dirty_ != other.dirty_ ||
        values_ != other.values_ || events_.size() != other.events_.size())
        return false;
    for (size_t i = 0; i < events_.size(); ++i) {
        const auto& left  = events_[i];
        const auto& right = other.events_[i];
        if (left.sequence != right.sequence || left.revision != right.revision || left.subject != right.subject ||
            left.key != right.key || left.oldJson != right.oldJson || left.newJson != right.newJson ||
            left.removed != right.removed)
            return false;
    }
    return true;
}

bool StoreTransactionParticipant::contextMatches(const transaction::TransactionContext& context) const noexcept {
    return context.transactionId() == transactionId_ && context.correlationId() == correlationId_ &&
           context.causationId() == causationId_;
}

eve::Result<void> StoreTransactionParticipant::lifecycleFailure(std::string_view operation) const {
    return eve::Result<void>::failure(eve::Diagnostic::error(
        eve::DiagnosticCode::PreconditionViolation,
        "statepatch participant cannot " + std::string(operation) + " in its current lifecycle phase",
        "statepatch.lifecycle"));
}

eve::Result<void> StoreTransactionParticipant::contextFailure(const transaction::TransactionContext& context) const {
    (void)context;
    return eve::Result<void>::failure(eve::Diagnostic::error(
        eve::DiagnosticCode::Conflict, "transaction context changed between participant lifecycle calls",
        "statepatch.context"));
}

eve::Result<void> StoreTransactionParticipant::prepare(const transaction::TransactionContext& context) {
    if (phase_ != Phase::Idle) return lifecycleFailure("prepare");
    if (context.transactionId().empty())
        return eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument,
                                                                 "transaction id must not be empty", "transactionId"));

    transactionId_ = context.transactionId();
    correlationId_ = context.correlationId();
    causationId_   = context.causationId();
    before_        = std::make_unique<Store>();
    before_->copyTransactionStateFrom(store_);
    prepared_ = std::make_unique<Store>();
    prepared_->copyTransactionStateFrom(*before_);

    auto committed = prepared_->commit(&batch_);
    if (!committed.ok()) {
        auto result = eve::Result<void>::failure(committed.status());
        before_.reset();
        prepared_.reset();
        phase_ = Phase::Failed;
        return result;
    }

    expectedAfter_ = std::make_unique<Store>();
    expectedAfter_->copyTransactionStateFrom(*prepared_);
    phase_ = Phase::Prepared;
    return eve::Result<void>::success();
}

eve::Result<void> StoreTransactionParticipant::commit(const transaction::TransactionContext& context) {
    if (phase_ != Phase::Prepared) return lifecycleFailure("commit");
    if (!contextMatches(context)) return contextFailure(context);
    if (!before_ || !prepared_ || !expectedAfter_ || !store_.transactionStateEquals(*before_))
        return eve::Result<void>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::Conflict, "state patch store changed after prepare", "statepatch.store"));

    store_.swapTransactionState(*prepared_);
    before_.reset();
    phase_ = Phase::Committed;
    return eve::Result<void>::success(eve::Status::success(eve::StatusCode::Applied));
}

eve::Result<void> StoreTransactionParticipant::rollback(const transaction::TransactionContext& context) {
    if (phase_ != Phase::Prepared) return lifecycleFailure("rollback");
    if (!contextMatches(context)) return contextFailure(context);
    before_.reset();
    prepared_.reset();
    expectedAfter_.reset();
    phase_ = Phase::RolledBack;
    return eve::Result<void>::success(eve::Status::success(eve::StatusCode::Applied));
}

eve::Result<void> StoreTransactionParticipant::compensate(const transaction::TransactionContext& context) {
    if (phase_ != Phase::Committed) return lifecycleFailure("compensate");
    if (!contextMatches(context)) return contextFailure(context);
    if (!prepared_ || !expectedAfter_ || !store_.transactionStateEquals(*expectedAfter_))
        return eve::Result<void>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::Conflict, "state patch store changed before compensation", "statepatch.store"));

    store_.swapTransactionState(*prepared_);
    expectedAfter_.reset();
    phase_ = Phase::Compensated;
    return eve::Result<void>::success(eve::Status::success(eve::StatusCode::Applied));
}

StateStoreRegistry::StateStoreRegistry() = default;

StateStoreRegistry::~StateStoreRegistry() {
    while (!worldAdapters_.empty()) detachWorldAdapter(*worldAdapters_.begin()->first);
}

void StateStoreRegistry::attachWorldAdapter(Store& store) {
    if (worldAdapters_.contains(&store)) return;
    const auto owner   = worldAdapters_.emplace(&store, std::make_unique<StatePatchStateAdapter>(store)).first;
    auto*      adapter = owner->second.get();
    try {
        eve::cap::addListener<eve::IStateQuery>(static_cast<eve::IStateQuery*>(adapter));
        eve::cap::addListener<eve::IStateMutation>(static_cast<eve::IStateMutation*>(adapter));
    } catch (...) {
        detachWorldAdapter(store);
        throw;
    }
}

void StateStoreRegistry::detachWorldAdapter(Store& store) {
    const auto found = worldAdapters_.find(&store);
    if (found == worldAdapters_.end()) return;
    eve::cap::removeListener<eve::IStateQuery>(static_cast<eve::IStateQuery*>(found->second.get()));
    eve::cap::removeListener<eve::IStateMutation>(static_cast<eve::IStateMutation*>(found->second.get()));
    worldAdapters_.erase(found);
}

eve::Result<StateStoreHandleRef> StateStoreRegistry::newStore() {
    auto created = stores_.emplace(std::make_unique<Store>());
    if (!created) return created;
    auto ref = std::move(created).takeValue();
    auto store = stores_.pin(ref);
    if (!store) {
        stores_.erase(ref).ignore("rollback unpinned StatePatch store");
        return eve::Result<StateStoreHandleRef>::failure(store.status());
    }
    try {
        attachWorldAdapter(*store.value().get());
    } catch (const std::exception& error) {
        stores_.erase(ref).ignore("rollback unregistered StatePatch store");
        return eve::Result<StateStoreHandleRef>::failure(
            eve::Diagnostic::error(eve::DiagnosticCode::Failed, error.what(), "store", {}, "statepatch"));
    }
    return eve::Result<StateStoreHandleRef>::success(ref, eve::Status::success(eve::StatusCode::Applied));
}

eve::script::Borrowed<PatchBatch> StateStoreRegistry::resolveBatch(StateBatchHandleRef reference) noexcept {
    auto store = resolve(reference.store);
    return store.isBound() ? store->resolveBatch(reference.batch) : eve::script::Borrowed<PatchBatch>();
}

eve::Result<void> StateStoreRegistry::releaseBatch(StateBatchHandleRef reference) {
    auto store = resolve(reference.store);
    if (!store.isBound())
        return eve::Result<void>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::StaleHandle, "owning state store is stale", "store", {}, "statepatch.squirrel"));
    return store->releaseBatch(reference.batch);
}

bool StateStoreRegistry::isBatchStale(StateBatchHandleRef reference) noexcept {
    if (!reference.isValid()) return false;
    auto store = resolve(reference.store);
    return !store.isBound() || store->isBatchStale(reference.batch);
}

eve::script::Borrowed<Store> StateStoreRegistry::resolve(StateStoreHandleRef reference) noexcept {
    return stores_.resolve(reference);
}

eve::Result<void> StateStoreRegistry::release(StateStoreHandleRef reference) {
    auto store = stores_.pin(reference);
    if (!store) return eve::Result<void>::failure(store.status());
    // Invalidate the handle first. The pin retains the store until both listeners are detached.
    auto removed = stores_.erase(reference);
    if (removed.ok()) detachWorldAdapter(*store.value().get());
    return removed;
}

bool StateStoreRegistry::isStale(StateStoreHandleRef reference) noexcept {
    return reference.isValid() && stores_.isStale(reference);
}

void StateStoreRegistry::expose(ssq::Table& table) {
    const HSQUIRRELVM vm = table.getHandle();
    auto error = table.addClass<PatchError>("PatchError", std::function<PatchError*()>([] { return nullptr; }), false);
    error.addFunc("getOperationIndex", [](PatchError* e) { return e ? e->operationIndex : -1; });
    error.addFunc("getSubject", [](PatchError* e) { return e ? e->subject : std::string{}; });
    error.addFunc("getKey", [](PatchError* e) { return e ? e->key : std::string{}; });
    error.addFunc("getCode", [](PatchError* e) { return e ? e->code : std::string{}; });
    error.addFunc("getMessage", [](PatchError* e) { return e ? e->message : std::string{}; });

    auto result =
        table.addClass<PatchResult>("PatchResult", std::function<PatchResult*()>([] { return nullptr; }), false);
    result.addFunc("isSuccess", [](PatchResult* r) { return r && r->success; });
    result.addFunc("getChangedCount", [](PatchResult* r) { return r ? r->changedCount : 0; });
    result.addFunc("getRevisionBefore", [](PatchResult* r) { return r ? static_cast<int64_t>(r->revisionBefore) : 0; });
    result.addFunc("getRevisionAfter", [](PatchResult* r) { return r ? static_cast<int64_t>(r->revisionAfter) : 0; });
    result.addFunc("errorCount", [](PatchResult* r) { return r ? static_cast<int>(r->errors.size()) : 0; });
    result.addFunc("errorAt", [vm](PatchResult* r, int index) -> ssq::Object {
        return scriptSnapshot(vm, r && index >= 0 && static_cast<size_t>(index) < r->errors.size()
                                      ? &r->errors[static_cast<size_t>(index)]
                                      : nullptr);
    });

    auto event =
        table.addClass<ChangeEvent>("StateChangeEvent", std::function<ChangeEvent*()>([] { return nullptr; }), false);
    event.addFunc("getSequence", [](ChangeEvent* e) { return e ? static_cast<int64_t>(e->sequence) : 0; });
    event.addFunc("getRevision", [](ChangeEvent* e) { return e ? static_cast<int64_t>(e->revision) : 0; });
    event.addFunc("getSubject", [](ChangeEvent* e) { return e ? e->subject : std::string{}; });
    event.addFunc("getKey", [](ChangeEvent* e) { return e ? e->key : std::string{}; });
    event.addFunc("getOldJson", [](ChangeEvent* e) { return e ? e->oldJson : std::string{}; });
    event.addFunc("getNewJson", [](ChangeEvent* e) { return e ? e->newJson : std::string{}; });
    event.addFunc("isRemoved", [](ChangeEvent* e) { return e && e->removed; });

    auto batch = table.addClass<PatchBatch>("PatchBatch", std::function<PatchBatch*()>([] { return nullptr; }), false);
    batch.addFunc(
        "set", [](PatchBatch* value, const std::string& subject, const std::string& key, const std::string& jsonValue) {
            return value->set(subject, key, jsonValue) == PatchAppendStatus::Appended;
        });
    batch.addFunc("setExpected", [](PatchBatch* value, const std::string& subject, const std::string& key,
                                    const std::string& jsonValue, const std::string& expectedJson) {
        return value->setExpected(subject, key, jsonValue, expectedJson) == PatchAppendStatus::Appended;
    });
    batch.addFunc("remove", [](PatchBatch* value, const std::string& subject, const std::string& key) {
        return value->remove(subject, key) == PatchAppendStatus::Appended;
    });
    batch.addFunc("removeExpected", [](PatchBatch* value, const std::string& subject, const std::string& key,
                                       const std::string& expectedJson) {
        return value->removeExpected(subject, key, expectedJson) == PatchAppendStatus::Appended;
    });
    batch.addFunc("clear", &PatchBatch::clear);
    batch.addFunc("size", &PatchBatch::size);
    batch.addFunc("result",
                  [vm](PatchBatch* b) -> ssq::Object { return scriptSnapshot(vm, b ? &b->result() : nullptr); });

    auto ownedBatch = table.addClass<ScriptStateBatch>(
        "StateBatchProxy", std::function<ScriptStateBatch*()>([] { return nullptr; }), true);
    ownedBatch.addFunc("ownership", [](ScriptStateBatch*) { return std::string("owned"); });
    ownedBatch.addFunc("ownerEpoch", [](ScriptStateBatch* value) {
        return value ? static_cast<int64_t>(value->reference.ownerEpoch) : int64_t{0};
    });
    ownedBatch.addFunc("handle", [](ScriptStateBatch* value) {
        return value ? static_cast<int64_t>(value->reference.packed()) : int64_t{0};
    });
    ownedBatch.addFunc("isStale", [](ScriptStateBatch* value) { return !value || value->isStale(); });
    ownedBatch.addFunc("release", [vm](ScriptStateBatch* value) {
        if (!value)
            return eve::script::projectResult(
                vm, eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument,
                                                                      "owned state batch proxy must not be null",
                                                                      "batch", {}, "statepatch.squirrel")));
        return eve::script::projectResult(vm, value->release());
    });
    ownedBatch.addFunc("set", [vm](ScriptStateBatch* value, const std::string& subject, const std::string& key,
                                   const std::string& jsonValue) {
        auto view = value ? value->resolve() : eve::script::Borrowed<PatchBatch>();
        if (!view.isBound())
            return eve::script::projectResult(
                vm,
                eve::Result<bool>::failure(eve::Diagnostic::error(
                    eve::DiagnosticCode::StaleHandle, std::string("owned state-patch ") + "batch" + " handle is stale",
                    "batch", {}, "statepatch.squirrel")),
                [](bool value) { return eve::Value(value); });
        return eve::script::projectResult(
            vm, eve::Result<bool>::success(view->set(subject, key, jsonValue) == PatchAppendStatus::Appended),
            [](bool value) { return eve::Value(value); });
    });
    ownedBatch.addFunc("remove", [vm](ScriptStateBatch* value, const std::string& subject, const std::string& key) {
        auto view = value ? value->resolve() : eve::script::Borrowed<PatchBatch>();
        if (!view.isBound())
            return eve::script::projectResult(
                vm,
                eve::Result<bool>::failure(eve::Diagnostic::error(
                    eve::DiagnosticCode::StaleHandle, std::string("owned state-patch ") + "batch" + " handle is stale",
                    "batch", {}, "statepatch.squirrel")),
                [](bool value) { return eve::Value(value); });
        return eve::script::projectResult(
            vm, eve::Result<bool>::success(view->remove(subject, key) == PatchAppendStatus::Appended),
            [](bool value) { return eve::Value(value); });
    });
    ownedBatch.addFunc("setExpected", [vm](ScriptStateBatch* value, const std::string& subject, const std::string& key,
                                           const std::string& jsonValue, const std::string& expectedJson) {
        auto view = value ? value->resolve() : eve::script::Borrowed<PatchBatch>();
        if (!view.isBound())
            return eve::script::projectResult(
                vm,
                eve::Result<bool>::failure(eve::Diagnostic::error(
                    eve::DiagnosticCode::StaleHandle, std::string("owned state-patch ") + "batch" + " handle is stale",
                    "batch", {}, "statepatch.squirrel")),
                [](bool value) { return eve::Value(value); });
        return eve::script::projectResult(
            vm,
            eve::Result<bool>::success(view->setExpected(subject, key, jsonValue, expectedJson) ==
                                       PatchAppendStatus::Appended),
            [](bool result) { return eve::Value(result); });
    });
    ownedBatch.addFunc("removeExpected", [vm](ScriptStateBatch* value, const std::string& subject,
                                              const std::string& key, const std::string& expectedJson) {
        auto view = value ? value->resolve() : eve::script::Borrowed<PatchBatch>();
        if (!view.isBound())
            return eve::script::projectResult(
                vm,
                eve::Result<bool>::failure(eve::Diagnostic::error(
                    eve::DiagnosticCode::StaleHandle, std::string("owned state-patch ") + "batch" + " handle is stale",
                    "batch", {}, "statepatch.squirrel")),
                [](bool value) { return eve::Value(value); });
        return eve::script::projectResult(
            vm,
            eve::Result<bool>::success(view->removeExpected(subject, key, expectedJson) == PatchAppendStatus::Appended),
            [](bool result) { return eve::Value(result); });
    });
    ownedBatch.addFunc("clear", [](ScriptStateBatch* value) {
        auto view = value ? value->resolve() : eve::script::Borrowed<PatchBatch>();
        if (view.isBound()) view->clear();
    });
    ownedBatch.addFunc("size", [](ScriptStateBatch* value) {
        auto view = value ? value->resolve() : eve::script::Borrowed<PatchBatch>();
        return view.isBound() ? view->size() : 0;
    });
    ownedBatch.addFunc("result", [vm](ScriptStateBatch* value) -> ssq::Object {
        auto view = value ? value->resolve() : eve::script::Borrowed<PatchBatch>();
        return scriptSnapshot(vm, view.isBound() ? &view->result() : nullptr);
    });

    auto store = table.addClass<Store>("StateStore", std::function<Store*()>([] { return nullptr; }), false);
    store.addFunc("commit", [vm](Store* value, PatchBatch* batch) {
        if (!value)
            return eve::script::projectResult(
                vm, eve::Result<PatchCommitInfo>::failure(eve::Diagnostic::error(
                        eve::DiagnosticCode::InvalidArgument, "state store must not be null", "store", {},
                        "statepatch.squirrel")),
                [](const PatchCommitInfo& info) {
                    return eve::Value(eve::Value::Object{{"changedCount", eve::Value(static_cast<std::int64_t>(info.changedCount))},
                                                         {"revisionBefore", eve::Value(static_cast<std::int64_t>(info.revisionBefore))},
                                                         {"revisionAfter", eve::Value(static_cast<std::int64_t>(info.revisionAfter))}});
                });
        return eve::script::projectResult(
            vm, value->commit(batch), [](const PatchCommitInfo& info) {
                return eve::Value(eve::Value::Object{{"changedCount", eve::Value(static_cast<std::int64_t>(info.changedCount))},
                                                     {"revisionBefore", eve::Value(static_cast<std::int64_t>(info.revisionBefore))},
                                                     {"revisionAfter", eve::Value(static_cast<std::int64_t>(info.revisionAfter))}});
            });
    });
    store.addFunc("has", &Store::has);
    store.addFunc("get", &Store::get);
    store.addFunc("valueRevision", [](Store* s, const std::string& subject, const std::string& key) {
        return s ? static_cast<int64_t>(s->valueRevision(subject, key)) : 0;
    });
    store.addFunc("revision", [](Store* s) { return s ? static_cast<int64_t>(s->revision()) : 0; });
    store.addFunc("querySubjects", &Store::querySubjects);
    store.addFunc("queryKeys", &Store::queryKeys);
    store.addFunc("queryAt", &Store::queryAt);
    store.addFunc("queryDirty", &Store::queryDirty);
    store.addFunc("dirtySubjectAt", &Store::dirtySubjectAt);
    store.addFunc("dirtyKeyAt", &Store::dirtyKeyAt);
    store.addFunc("clearDirty", &Store::clearDirty);
    store.addFunc("eventCount", &Store::eventCount);
    store.addFunc("eventAt", [vm](Store* s, int index) -> ssq::Object {
        return scriptSnapshot(vm, s ? s->eventAt(index) : nullptr);
    });
    store.addFunc("clearEvents", &Store::clearEvents);
    store.addFunc("snapshotJson", &Store::snapshotJson);
    store.addFunc("restoreJson", [vm](Store* value, const std::string& json) {
        if (!value)
            return eve::script::projectResult(
                vm, eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument,
                                                                      "state store must not be null", "store", {},
                                                                      "statepatch.squirrel")));
        return eve::script::projectResult(vm, value->restoreJson(json));
    });

    auto ownedStore = table.addClass<ScriptStateStore>(
        "StateStoreProxy", std::function<ScriptStateStore*()>([] { return nullptr; }), true);
    ownedStore.addFunc("ownership", [](ScriptStateStore*) { return std::string("owned"); });
    ownedStore.addFunc("ownerEpoch", [](ScriptStateStore* value) {
        return value ? static_cast<int64_t>(value->reference.ownerEpoch) : int64_t{0};
    });
    ownedStore.addFunc("handle", [](ScriptStateStore* value) {
        return value ? static_cast<int64_t>(value->reference.packed()) : int64_t{0};
    });
    ownedStore.addFunc("isStale", [](ScriptStateStore* value) { return !value || value->isStale(); });
    ownedStore.addFunc("release", [vm](ScriptStateStore* value) {
        if (!value)
            return eve::script::projectResult(
                vm, eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument,
                                                                      "owned state store proxy must not be null",
                                                                      "store", {}, "statepatch.squirrel")));
        return eve::script::projectResult(vm, value->release());
    });
    ownedStore.addFunc("commit", [vm](ScriptStateStore* value, ScriptStateBatch* batch) {
        auto projectInfo = [](const PatchCommitInfo& info) {
            return eve::Value(eve::Value::Object{{"changedCount", eve::Value(static_cast<std::int64_t>(info.changedCount))},
                                                 {"revisionBefore", eve::Value(static_cast<std::int64_t>(info.revisionBefore))},
                                                 {"revisionAfter", eve::Value(static_cast<std::int64_t>(info.revisionAfter))}});
        };
        if (!value || !batch || !(batch->reference.store == value->reference))
            return eve::script::projectResult(
                vm, eve::Result<PatchCommitInfo>::failure(eve::Diagnostic::error(
                        eve::DiagnosticCode::InvalidArgument, "owned state store/batch commit arguments are invalid",
                        "commit", {}, "statepatch.squirrel")),
                projectInfo);
        auto store  = value->resolve();
        auto staged = batch->resolve();
        if (!store.isBound() || !staged.isBound())
            return eve::script::projectResult(
                vm, eve::Result<PatchCommitInfo>::failure(eve::Diagnostic::error(
                        eve::DiagnosticCode::StaleHandle, "owned state-patch store or batch handle is stale", "commit",
                        {}, "statepatch.squirrel")),
                projectInfo);
        return eve::script::projectResult(vm, store->commit(staged.get()), projectInfo);
    });
    ownedStore.addFunc("revision", [](ScriptStateStore* value) {
        auto view = value ? value->resolve() : eve::script::Borrowed<Store>();
        return view.isBound() ? static_cast<int64_t>(view->revision()) : int64_t{0};
    });
    ownedStore.addFunc("has", [](ScriptStateStore* value, const std::string& subject, const std::string& key) {
        auto view = value ? value->resolve() : eve::script::Borrowed<Store>();
        return view.isBound() && view->has(subject, key);
    });
    ownedStore.addFunc("get", [](ScriptStateStore* value, const std::string& subject, const std::string& key) {
        auto view = value ? value->resolve() : eve::script::Borrowed<Store>();
        return view.isBound() ? view->get(subject, key) : std::string{};
    });
    ownedStore.addFunc("valueRevision",
                       [](ScriptStateStore* value, const std::string& subject, const std::string& key) {
                           auto view = value ? value->resolve() : eve::script::Borrowed<Store>();
                           return view.isBound() ? static_cast<int64_t>(view->valueRevision(subject, key)) : int64_t{0};
                       });
    ownedStore.addFunc("querySubjects", [](ScriptStateStore* value) {
        auto view = value ? value->resolve() : eve::script::Borrowed<Store>();
        return view.isBound() ? view->querySubjects() : 0;
    });
    ownedStore.addFunc("queryKeys", [](ScriptStateStore* value, const std::string& subject) {
        auto view = value ? value->resolve() : eve::script::Borrowed<Store>();
        return view.isBound() ? view->queryKeys(subject) : 0;
    });
    ownedStore.addFunc("queryAt", [](ScriptStateStore* value, int index) {
        auto view = value ? value->resolve() : eve::script::Borrowed<Store>();
        return view.isBound() ? view->queryAt(index) : std::string{};
    });
    ownedStore.addFunc("queryDirty", [](ScriptStateStore* value) {
        auto view = value ? value->resolve() : eve::script::Borrowed<Store>();
        return view.isBound() ? view->queryDirty() : 0;
    });
    ownedStore.addFunc("dirtySubjectAt", [](ScriptStateStore* value, int index) {
        auto view = value ? value->resolve() : eve::script::Borrowed<Store>();
        return view.isBound() ? view->dirtySubjectAt(index) : std::string{};
    });
    ownedStore.addFunc("dirtyKeyAt", [](ScriptStateStore* value, int index) {
        auto view = value ? value->resolve() : eve::script::Borrowed<Store>();
        return view.isBound() ? view->dirtyKeyAt(index) : std::string{};
    });
    ownedStore.addFunc("clearDirty", [](ScriptStateStore* value) {
        auto view = value ? value->resolve() : eve::script::Borrowed<Store>();
        if (view.isBound()) view->clearDirty();
    });
    ownedStore.addFunc("eventCount", [](ScriptStateStore* value) {
        auto view = value ? value->resolve() : eve::script::Borrowed<Store>();
        return view.isBound() ? view->eventCount() : 0;
    });
    ownedStore.addFunc("eventAt", [vm](ScriptStateStore* value, int index) -> ssq::Object {
        auto view = value ? value->resolve() : eve::script::Borrowed<Store>();
        return scriptSnapshot(vm, view.isBound() ? view->eventAt(index) : nullptr);
    });
    ownedStore.addFunc("clearEvents", [](ScriptStateStore* value) {
        auto view = value ? value->resolve() : eve::script::Borrowed<Store>();
        if (view.isBound()) view->clearEvents();
    });
    ownedStore.addFunc("snapshotJson", [](ScriptStateStore* value) {
        auto view = value ? value->resolve() : eve::script::Borrowed<Store>();
        return view.isBound() ? view->snapshotJson() : std::string{};
    });
    ownedStore.addFunc("restoreJson", [vm](ScriptStateStore* value, const std::string& json) {
        auto view = value ? value->resolve() : eve::script::Borrowed<Store>();
        if (!view.isBound())
            return eve::script::projectResult(
                vm, eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::StaleHandle,
                                                                      "owned state-patch store handle is stale",
                                                                      "store", {}, "statepatch.squirrel")));
        return eve::script::projectResult(vm, view->restoreJson(json));
    });
    ownedStore.addFunc("newBatch", [vm](ScriptStateStore* value) -> ssq::Table {
        if (!value)
            return eve::script::projectStatusResult(
                vm, eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument,
                                                                      "owned state store proxy must not be null",
                                                                      "store", {}, "statepatch.squirrel"))
                        .status());
        auto owner = value->owner.lock();
        auto store = owner ? owner->resolve(value->reference) : eve::script::Borrowed<Store>();
        if (!store.isBound())
            return eve::script::projectStatusResult(
                vm, eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::StaleHandle,
                                                                      "owned state-patch store handle is stale",
                                                                      "store", {}, "statepatch.squirrel"))
                        .status());
        auto batch = store->newBatch();
        if (!batch) return eve::script::projectStatusResult(vm, batch.status());
        const auto          batchRef = std::move(batch).takeValue();
        StateBatchHandleRef reference{value->reference, batchRef, batchRef.ownerEpoch};
        return makeOwnedProxy<StateBatchHandleRef, ScriptStateBatch>(
            vm, eve::Result<StateBatchHandleRef>::success(reference), owner);
    });
}

void StateStoreRegistry::expose(ssq::Class& cls) {
    cls.addFunc("newStateStore", [vm = cls.getHandle()](transaction::Transaction* module) -> ssq::Table {
        return makeOwnedProxy<StateStoreHandleRef, ScriptStateStore>(vm, module->stateStores_->newStore(),
                                                                     module->stateStores_);
    });
}

}  // namespace eve::statepatch
