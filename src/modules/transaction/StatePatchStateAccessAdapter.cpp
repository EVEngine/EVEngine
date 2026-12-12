#include "transaction/StatePatchStateAccessAdapter.h"
#include "common/ValueRead.h"

#include "transaction/Transaction.h"

#include <array>
#include <cmath>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <utility>

namespace eve::statepatch {
namespace {

eve::Result<eve::MutationReceipt> failure(eve::DiagnosticCode code, std::string message, std::string path = {}) {
    return eve::Result<eve::MutationReceipt>::failure(
        eve::Diagnostic::error(code, std::move(message), std::move(path)));
}

using StoredValue = std::optional<eve::Value>;

eve::Result<StoredValue> readJsonValue(const Store& store, const std::string& subject, const std::string& key) {
    const std::string json = store.get(subject, key);
    if (json.empty()) return eve::Result<StoredValue>::success(std::nullopt);
    auto parsed = eve::Value::fromJson(json);
    if (!parsed) return eve::Result<StoredValue>::failure(parsed.status());
    return eve::Result<StoredValue>::success(std::move(parsed).takeValue());
}

eve::Result<eve::Value> addNumbers(const eve::Value& base, const eve::Value& delta, const std::string& path) {
    const auto* integerBase  = base.getIf<std::int64_t>();
    const auto* integerDelta = delta.getIf<std::int64_t>();
    if (integerBase && integerDelta) {
        if ((*integerDelta > 0 && *integerBase > std::numeric_limits<std::int64_t>::max() - *integerDelta) ||
            (*integerDelta < 0 && *integerBase < std::numeric_limits<std::int64_t>::min() - *integerDelta))
            return eve::Result<eve::Value>::failure(eve::Diagnostic::error(
                eve::DiagnosticCode::InvalidArgument, "AddNumber result exceeds Int64 range", path));
        return eve::Result<eve::Value>::success(eve::Value::integer(*integerBase + *integerDelta));
    }

    const auto parsedDelta = eve::readNumericDoubleValue(delta);
    if (!parsedDelta || !std::isfinite(parsedDelta.value()))
        return eve::Result<eve::Value>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::InvalidArgument, "AddNumber requires a finite numeric value", path + ".value"));
    const auto parsedBase = eve::readNumericDoubleValue(base);
    if (!parsedBase || !std::isfinite(parsedBase.value()))
        return eve::Result<eve::Value>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::InvalidArgument, "AddNumber cannot add to a non-numeric state value", path));
    const double total = parsedBase.value() + parsedDelta.value();
    if (!std::isfinite(total))
        return eve::Result<eve::Value>::failure(
            eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument, "AddNumber result must be finite", path));
    return eve::Result<eve::Value>::success(eve::Value(total));
}

std::string tagKey(std::string_view tag) { return "tag." + std::string(tag); }

}  // namespace

std::optional<eve::Value> StatePatchStateAdapter::value(std::string_view subject, std::string_view key) const {
    auto result = readJsonValue(store_, std::string(subject), std::string(key));
    if (!result) return std::nullopt;
    return std::move(result).takeValue();
}

std::optional<bool> StatePatchStateAdapter::hasTag(std::string_view subject, std::string_view tag) const {
    if (subject.empty() || tag.empty()) return std::nullopt;
    const auto value = readJsonValue(store_, std::string(subject), tagKey(tag));
    if (!value) return std::nullopt;
    if (!value.value()) return false;
    const eve::Value& parsed = *value.value();
    if (!parsed.isBool()) return std::nullopt;
    return parsed.asBool();
}

std::optional<eve::Value> StatePatchStateAdapter::state(std::string_view subject, std::string_view key) const {
    return value(subject, key);
}

eve::Result<eve::MutationReceipt> StatePatchStateAdapter::apply(std::span<const eve::StateMutation> mutations,
                                                                const eve::MutationContext&         context) {
    if (context.transactionId.empty())
        return failure(eve::DiagnosticCode::InvalidArgument, "persistent dialogue mutations require a transaction id",
                       "transactionId");

    using Key = std::pair<std::string, std::string>;
    std::map<Key, std::optional<eve::Value>> pending;
    auto                                     batchReference = store_.newBatch();
    if (!batchReference) return eve::Result<eve::MutationReceipt>::failure(batchReference.status());
    const PatchBatchHandleRef batchHandle = std::move(batchReference).takeValue();
    auto                      batch       = store_.resolveBatch(batchHandle);
    if (!batch.isBound())
        return failure(eve::DiagnosticCode::StaleHandle, "StatePatch patch batch became stale during allocation",
                       "batch");
    struct BatchLease {
        Store&              store;
        PatchBatchHandleRef handle;
        ~BatchLease() { store.releaseBatch(handle).ignore("release StatePatch adapter batch"); }
    } batchLease{store_, batchHandle};

    for (std::size_t index = 0; index < mutations.size(); ++index) {
        const auto&       mutation = mutations[index];
        const std::string path     = "mutations[" + std::to_string(index) + "]";
        if (!mutation.persistent)
            return failure(eve::DiagnosticCode::Unsupported, "StatePatch adapter accepts persistent mutations only",
                           path);
        if (mutation.subject.empty() || mutation.key.empty())
            return failure(eve::DiagnosticCode::InvalidArgument, "persistent mutation requires subject and key", path);

        const std::string sourceKey = mutation.key;
        const std::string key =
            mutation.kind == eve::MutationKind::AddTag || mutation.kind == eve::MutationKind::RemoveTag
                ? tagKey(sourceKey)
                : sourceKey;
        const Key pendingKey{mutation.subject, key};
        bool appended = false;
        switch (mutation.kind) {
            case eve::MutationKind::Set: {
                auto json = mutation.value.toJson();
                if (!json)
                    return failure(json.error() ? json.error()->code() : eve::DiagnosticCode::SerializationError,
                                   json.error() ? json.error()->message() : "state value cannot be serialized",
                                   path + ".value");
                appended = batch->set(mutation.subject, key, json.value()) == PatchAppendStatus::Appended;
                if (appended) pending[pendingKey] = mutation.value;
                break;
            }
            case eve::MutationKind::Remove:
                appended = batch->remove(mutation.subject, key) == PatchAppendStatus::Appended;
                if (appended) pending[pendingKey] = std::nullopt;
                break;
            case eve::MutationKind::AddTag:
                appended = batch->set(mutation.subject, key, "true") == PatchAppendStatus::Appended;
                if (appended) pending[pendingKey] = eve::Value(true);
                break;
            case eve::MutationKind::RemoveTag:
                appended = batch->remove(mutation.subject, key) == PatchAppendStatus::Appended;
                if (appended) pending[pendingKey] = std::nullopt;
                break;
            case eve::MutationKind::AddNumber: {
                const auto staged   = pending.find(pendingKey);
                const auto existing = staged != pending.end() ? eve::Result<StoredValue>::success(staged->second)
                                                              : readJsonValue(store_, mutation.subject, key);
                if (!existing) return eve::Result<eve::MutationReceipt>::failure(existing.status());
                const eve::Value zero  = eve::Value::integer(0);
                const auto       total = addNumbers(existing.value() ? *existing.value() : zero, mutation.value, path);
                if (!total) return eve::Result<eve::MutationReceipt>::failure(total.status());
                const eve::Value& result = total.value();
                auto             json = result.toJson();
                if (!json)
                    return failure(eve::DiagnosticCode::SerializationError, "AddNumber result cannot be serialized",
                                   path);
                appended = batch->set(mutation.subject, key, json.value()) == PatchAppendStatus::Appended;
                if (appended) pending[pendingKey] = result;
                break;
            }
        }
        if (!appended) return failure(eve::DiagnosticCode::Failed, "StatePatch rejected a mutation", path);
    }

    eve::transaction::TransactionContext transaction(context.transactionId, context.correlationId, context.causationId);
    StoreTransactionParticipant          participant(store_, *batch);
    std::array<eve::transaction::ITransactionParticipant*, 1> participants{&participant};
    eve::transaction::Coordinator                             coordinator;
    auto committed = coordinator.execute(transaction, participants);
    if (!committed) return eve::Result<eve::MutationReceipt>::failure(committed.status());

    const PatchResult& summary = batch->result();
    return eve::Result<eve::MutationReceipt>::success(
        eve::MutationReceipt{context.transactionId, static_cast<std::size_t>(summary.changedCount)},
        eve::Status::success(summary.changedCount == 0 ? eve::StatusCode::NoOp : eve::StatusCode::Applied));
}

}  // namespace eve::statepatch
