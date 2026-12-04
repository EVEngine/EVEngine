#include "policyregistry/PolicyRegistry.h"
#include "common/ValueRead.h"

#include "common/SquirrelBinding.h"
#include "common/SquirrelOwnership.h"
#include "schema/SchemaRegistry.h"

#include <simplesquirrel/simplesquirrel.hpp>

#include <algorithm>
#include <cstdint>
#include <exception>
#include <limits>
#include <stdexcept>
#include <utility>

namespace eve::policyregistry {
namespace {

const eve::Value* field(const eve::Value::Object& object, std::string_view name) {
    const auto it = object.find(std::string(name));
    return it == object.end() ? nullptr : &it->second;
}

bool readString(const eve::Value::Object& object, std::string_view name, std::string& output) {
    auto text = eve::readStringMember(object, name);
    if (!text) return false;
    output = std::move(text.value());
    return true;
}

bool readPositiveSchemaVersion(const eve::Value& value, eve::SchemaVersion& output) {
    const auto* number = value.getIf<std::int64_t>();
    if (!number || *number <= 0 || *number > std::numeric_limits<int>::max()) return false;
    output = eve::SchemaVersion(static_cast<std::uint64_t>(*number));
    return true;
}

bool readInt(const eve::Value& value, int& output) {
    auto parsed = eve::readIntValue(value);
    if (!parsed) return false;
    output = parsed.value();
    return true;
}

bool readUint64String(const eve::Value& value, std::uint64_t& output) {
    auto parsed = eve::scanUnsignedStringValue(value);
    if (!parsed) return false;
    output = parsed.value().value;
    return parsed.value().consumed == parsed.value().size;
}

eve::Value parseStoredJson(std::string_view text) {
    auto parsed = eve::Value::fromJson(text);
    if (!parsed.ok()) std::terminate();
    return std::move(parsed).takeValue();
}

eve::LogicalId policySchema() {
    const auto schema = eve::LogicalId::parse("policyregistry:registry");
    if (!schema) std::terminate();
    return *schema;
}

const eve::SnapshotMigrationChain& policyMigrations() {
    static const eve::SnapshotMigrationChain chain = [] {
        eve::SnapshotMigrationChain result;
        const auto                  registration =
            result.add(policySchema(), eve::SchemaVersion(0), eve::SchemaVersion(1),
                       [](const eve::Value& payload) -> eve::Result<eve::Value> {
                           const auto* object = payload.getIf<eve::Value::Object>();
                           if (!object)
                               return eve::Result<eve::Value>::failure(eve::Diagnostic::error(
                                   eve::DiagnosticCode::ParseError, "policy snapshot payload must be an object"));
                           eve::Value::Object migrated = *object;
                           migrated["version"]         = eve::Value(std::int64_t(1));
                           return eve::Result<eve::Value>::success(eve::Value(std::move(migrated)));
                       });
        if (!registration.ok()) std::terminate();
        return result;
    }();
    return chain;
}

eve::Result<PolicyDescriptor> makeDescriptor(const std::string& domain, const std::string& name, int version,
                                             int priority, bool enabled, ImplementationKind kind,
                                             const std::string& schemaId, const eve::Value& metadataValue) {
    if (domain.empty() || name.empty())
        return eve::Result<PolicyDescriptor>::failure(
            eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument, "policy domain and name must not be empty"));
    if (version <= 0)
        return eve::Result<PolicyDescriptor>::failure(
            eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument, "policy schema version must be positive"));
    if (!metadataValue.isObject())
        return eve::Result<PolicyDescriptor>::failure(
            eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument, "policy metadata must be a JSON object"));
    auto canonical = metadataValue.toJson();
    if (!canonical.ok()) return eve::Result<PolicyDescriptor>::failure(canonical.status());

    if (!schemaId.empty() && eve::schema::SchemaRegistry::resolve(schemaId, version)) {
        const auto errors = eve::schema::SchemaRegistry::validate(schemaId, version, canonical.value());
        if (!errors.empty()) {
            const auto& error = errors.front();
            return eve::Result<PolicyDescriptor>::failure(eve::Diagnostic::error(
                eve::DiagnosticCode::InvalidArgument, error.message, error.path,
                eve::DiagnosticDetails{
                    {"schemaId", schemaId}, {"schemaVersion", std::to_string(version)}, {"validationCode", error.code}},
                "policyregistry.schema"));
        }
    }

    PolicyDescriptor descriptor;
    descriptor.domain       = domain;
    descriptor.name         = name;
    descriptor.version      = eve::SchemaVersion(static_cast<std::uint64_t>(version));
    descriptor.priority     = priority;
    descriptor.enabled      = enabled;
    descriptor.kind         = kind;
    descriptor.schemaId     = schemaId;
    descriptor.metadataJson = std::move(canonical).takeValue();
    return eve::Result<PolicyDescriptor>::success(std::move(descriptor));
}

eve::Result<PolicyDescriptor> makeDescriptor(const std::string& domain, const std::string& name, int version,
                                             int priority, bool enabled, const std::string& kindName,
                                             const std::string& schemaId, const std::string& metadataJson) {
    ImplementationKind kind = ImplementationKind::Builtin;
    if (!parseImplementationKind(kindName, kind))
        return eve::Result<PolicyDescriptor>::failure(
            eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument, "invalid implementation kind"));
    auto metadata = eve::Value::fromJson(metadataJson);
    if (!metadata.ok()) return eve::Result<PolicyDescriptor>::failure(metadata.status());
    return makeDescriptor(domain, name, version, priority, enabled, kind, schemaId, metadata.value());
}

template <typename T>
ssq::Object projectOwnedPolicyObject(HSQUIRRELVM vm, std::unique_ptr<T> value) {
    if (!value) return ssq::Object(vm);
    auto result = eve::script::makeOwnedSquirrelInstance<T>(vm, std::move(value));
    if (!result.ok()) throw std::runtime_error(result.status().describe());
    return std::move(result).takeValue();
}

template <typename T>
ssq::Object copyPolicyObject(HSQUIRRELVM vm, const T* value) {
    return projectOwnedPolicyObject(vm, value ? std::make_unique<T>(*value) : nullptr);
}

eve::Value policyHandleValue(const PolicyHandle& handle) {
    return eve::Value(eve::Value::Object{
        {"domain", handle.domain},
        {"name", handle.name},
        {"generation", eve::Value(static_cast<std::int64_t>(handle.generation.value()))},
    });
}

eve::Value policyDescriptorValue(const PolicyDescriptor& descriptor) {
    return eve::Value(eve::Value::Object{
        {"domain", descriptor.domain},
        {"name", descriptor.name},
        {"version", eve::Value(static_cast<std::int64_t>(descriptor.version.value()))},
        {"priority", eve::Value(descriptor.priority)},
        {"enabled", eve::Value(descriptor.enabled)},
        {"kind", eve::Value(implementationKindName(descriptor.kind))},
        {"schemaId", eve::Value(descriptor.schemaId)},
        {"metadataJson", eve::Value(descriptor.metadataJson)},
        {"generation", eve::Value(static_cast<std::int64_t>(descriptor.generation.value()))},
    });
}

}  // namespace

std::string implementationKindName(ImplementationKind kind) {
    switch (kind) {
        case ImplementationKind::Builtin: return "builtin";
        case ImplementationKind::Script: return "script";
        case ImplementationKind::Batch: return "batch";
    }
    return {};
}

bool parseImplementationKind(const std::string& name, ImplementationKind& kind) {
    if (name == "builtin")
        kind = ImplementationKind::Builtin;
    else if (name == "script")
        kind = ImplementationKind::Script;
    else if (name == "batch")
        kind = ImplementationKind::Batch;
    else
        return false;
    return true;
}

PolicyRegistry::PolicyRegistry(eve::PersistentId instanceId)
    : storage_([](PolicyDescriptor& value, eve::Generation generation) { value.generation = generation; }),
      instanceId_(instanceId) {}

PolicyEvent PolicyRegistry::projectEvent(const Storage::Event& event) {
    PolicyEvent result;
    result.sequence = event.sequence;
    if (event.label == "enabled")
        result.name = "policy_enabled";
    else if (event.operation == eve::RegistryOperation::Insert)
        result.name = "policy_registered";
    else if (event.operation == eve::RegistryOperation::Replace)
        result.name = "policy_replaced";
    else
        result.name = "policy_removed";
    result.domain     = event.key.first;
    result.policyName = event.key.second;
    result.version    = event.data.version;
    result.generation = event.generation;
    result.enabled    = event.data.enabled;
    return result;
}

PolicyHandle PolicyRegistry::projectHandle(const Storage::Handle& handle) {
    return PolicyHandle{handle.key.first, handle.key.second, handle.generation};
}

PolicyRegistry::Storage::Handle PolicyRegistry::storageHandle(const PolicyHandle& handle) {
    return Storage::Handle{Key{handle.domain, handle.name}, handle.generation};
}

void PolicyRegistry::clearEventProjection() const { eventProjection_.clear(); }

eve::Revision PolicyRegistry::currentRevision() const noexcept {
    // Mutations commit the event sequence before synchronously notifying observers.
    const auto elapsed   = storage_.nextEventSequence().value() - revisionSequence_.value();
    const auto available = std::numeric_limits<std::uint64_t>::max() - revision_.value();
    return eve::Revision(revision_.value() + std::min(elapsed, available));
}

eve::Result<PolicyHandle> PolicyRegistry::insert(const std::string& domain, const std::string& name, int version,
                                                 int priority, bool enabled, const std::string& kind,
                                                 const std::string& schemaId, const std::string& metadataJson) {
    auto descriptor = makeDescriptor(domain, name, version, priority, enabled, kind, schemaId, metadataJson);
    if (!descriptor.ok()) {
        return eve::Result<PolicyHandle>::failure(descriptor.status());
    }
    PolicyDescriptor value = std::move(descriptor).takeValue();
    const EventData  data{value.version, value.enabled};
    auto             result = storage_.insert(Key{domain, name}, std::move(value), data);
    if (!result.ok()) {
        return eve::Result<PolicyHandle>::failure(result.status());
    }
    const eve::Status mutationStatus = result.status();
    const auto        handle         = std::move(result).takeValue();
    clearEventProjection();
    return eve::Result<PolicyHandle>::success(projectHandle(handle), mutationStatus);
}

eve::Result<PolicyHandle> PolicyRegistry::replace(const std::string& domain, const std::string& name, int version,
                                                  int priority, bool enabled, const std::string& kind,
                                                  const std::string& schemaId, const std::string& metadataJson) {
    auto descriptor = makeDescriptor(domain, name, version, priority, enabled, kind, schemaId, metadataJson);
    if (!descriptor.ok()) {
        return eve::Result<PolicyHandle>::failure(descriptor.status());
    }
    PolicyDescriptor value = std::move(descriptor).takeValue();
    const EventData  data{value.version, value.enabled};
    auto             result = storage_.replace(Key{domain, name}, std::move(value), data);
    if (!result.ok()) {
        return eve::Result<PolicyHandle>::failure(result.status());
    }
    const eve::Status mutationStatus = result.status();
    const auto        handle         = std::move(result).takeValue();
    clearEventProjection();
    return eve::Result<PolicyHandle>::success(projectHandle(handle), mutationStatus);
}

eve::Result<PolicyHandle> PolicyRegistry::remove(const std::string& domain, const std::string& name) {
    const Key key{domain, name};
    auto      current = storage_.resolve(key);
    if (!current.ok()) {
        return eve::Result<PolicyHandle>::failure(current.status());
    }
    const auto&     descriptor = current.value().get();
    const EventData data{descriptor.version, descriptor.enabled};
    auto            result = storage_.remove(key, data);
    if (!result.ok()) {
        return eve::Result<PolicyHandle>::failure(result.status());
    }
    const eve::Status mutationStatus = result.status();
    const auto        handle         = std::move(result).takeValue();
    clearEventProjection();
    return eve::Result<PolicyHandle>::success(projectHandle(handle), mutationStatus);
}

eve::Result<PolicyHandle> PolicyRegistry::enable(const std::string& domain, const std::string& name, bool enabled) {
    const Key key{domain, name};
    auto      current = storage_.resolve(key);
    if (!current.ok()) {
        return eve::Result<PolicyHandle>::failure(current.status());
    }
    PolicyDescriptor value = current.value().get();
    if (value.enabled == enabled) {
        auto handle = storage_.handle(key);
        if (!handle.ok()) {
            return eve::Result<PolicyHandle>::failure(handle.status());
        }
        return eve::Result<PolicyHandle>::success(projectHandle(handle.value()),
                                                  eve::Status::success(eve::StatusCode::NoOp));
    }
    value.enabled = enabled;
    const EventData data{value.version, value.enabled};
    auto            result = storage_.replace(key, std::move(value), data, "enabled");
    if (!result.ok()) {
        return eve::Result<PolicyHandle>::failure(result.status());
    }
    const eve::Status mutationStatus = result.status();
    const auto        handle         = std::move(result).takeValue();
    clearEventProjection();
    return eve::Result<PolicyHandle>::success(projectHandle(handle), mutationStatus);
}

eve::ResultRef<const PolicyDescriptor> PolicyRegistry::resolve(const std::string& domain,
                                                               const std::string& name) const {
    auto result = storage_.resolve(Key{domain, name});
    if (!result.ok()) return eve::ResultRef<const PolicyDescriptor>::failure(result.status());
    return eve::ResultRef<const PolicyDescriptor>::success(std::cref(result.value().get()));
}

eve::ResultRef<const PolicyDescriptor> PolicyRegistry::resolveHandle(const PolicyHandle& handle) const {
    auto result = storage_.resolve(storageHandle(handle));
    if (!result.ok()) return eve::ResultRef<const PolicyDescriptor>::failure(result.status());
    return eve::ResultRef<const PolicyDescriptor>::success(std::cref(result.value().get()));
}

eve::Result<PolicyHandle> PolicyRegistry::handle(const std::string& domain, const std::string& name) const {
    auto result = storage_.handle(Key{domain, name});
    if (!result.ok()) return eve::Result<PolicyHandle>::failure(result.status());
    return eve::Result<PolicyHandle>::success(projectHandle(result.value()));
}

eve::Result<eve::Generation> PolicyRegistry::generationOf(const std::string& domain, const std::string& name) const {
    return storage_.generationOf(Key{domain, name});
}

bool PolicyRegistry::isTombstone(const std::string& domain, const std::string& name) const noexcept {
    return storage_.isTombstone(Key{domain, name});
}

bool PolicyRegistry::isStale(const PolicyHandle& handle) const noexcept {
    return storage_.isStale(storageHandle(handle));
}

const PolicyDescriptor* PolicyRegistry::select(const std::string& domain) const {
    const PolicyDescriptor* selected = nullptr;
    storage_.visitFrom(Key{domain, {}}, [&](const Key& key, const Storage::Entry& entry) {
        if (key.first != domain) return false;
        const auto& candidate = entry.value;
        // Iteration is lexical, so leave the first entry selected on ties.
        if (candidate && candidate->enabled && (!selected || candidate->priority > selected->priority))
            selected = &*candidate;
        return true;
    });
    return selected;
}

int PolicyRegistry::size() const { return static_cast<int>(storage_.size()); }

int PolicyRegistry::countDomain(const std::string& domain) const {
    int count = 0;
    storage_.visitFrom(Key{domain, {}}, [&](const Key& key, const Storage::Entry& entry) {
        if (key.first != domain) return false;
        if (entry.value) ++count;
        return true;
    });
    return count;
}

const PolicyDescriptor* PolicyRegistry::at(int index) const {
    if (index < 0) return nullptr;
    return storage_.at(static_cast<std::size_t>(index));
}

const PolicyDescriptor* PolicyRegistry::atDomain(const std::string& domain, int index) const {
    if (index < 0) return nullptr;
    const PolicyDescriptor* selected = nullptr;
    storage_.visitFrom(Key{domain, {}}, [&](const Key& key, const Storage::Entry& entry) {
        if (key.first != domain) return false;
        if (entry.value && index-- == 0) {
            selected = &*entry.value;
            return false;
        }
        return true;
    });
    return selected;
}

int PolicyRegistry::eventCount() const { return static_cast<int>(storage_.eventCount()); }

const PolicyEvent* PolicyRegistry::eventAt(int index) const {
    if (index < 0 || static_cast<std::size_t>(index) >= storage_.eventCount()) return nullptr;
    if (eventProjection_.size() != storage_.eventCount()) {
        eventProjection_.clear();
        eventProjection_.reserve(storage_.eventCount());
        for (std::size_t i = 0; i < storage_.eventCount(); ++i)
            eventProjection_.push_back(projectEvent(*storage_.eventAt(i)));
    }
    return &eventProjection_[static_cast<std::size_t>(index)];
}

void PolicyRegistry::clearEvents() {
    revision_         = currentRevision();
    revisionSequence_ = storage_.nextEventSequence();
    storage_.clearEvents();
    clearEventProjection();
    if (const auto next = revision_.incremented()) revision_ = *next;
}

eve::Value PolicyRegistry::snapshotPayload() const {
    eve::Value::Array descriptors;
    eve::Value::Array events;
    eve::Value::Array generations;
    descriptors.reserve(storage_.size());
    events.reserve(storage_.eventCount());

    storage_.visitFrom(Key{}, [&](const Key& key, const Storage::Entry& entry) {
        eve::Value::Object generation;
        generation.emplace("domain", eve::Value(key.first));
        generation.emplace("generation", eve::Value(std::to_string(entry.generation.value())));
        generation.emplace("name", eve::Value(key.second));
        generations.emplace_back(std::move(generation));

        if (!entry.value) return true;
        const auto&        descriptor = *entry.value;
        eve::Value::Object item;
        item.emplace("domain", eve::Value(descriptor.domain));
        item.emplace("enabled", eve::Value(descriptor.enabled));
        item.emplace("generation", eve::Value(std::to_string(entry.generation.value())));
        item.emplace("kind", eve::Value(implementationKindName(descriptor.kind)));
        item.emplace("metadata", parseStoredJson(descriptor.metadataJson));
        item.emplace("name", eve::Value(descriptor.name));
        item.emplace("priority", eve::Value(static_cast<std::int64_t>(descriptor.priority)));
        item.emplace("schemaId", eve::Value(descriptor.schemaId));
        item.emplace("version", eve::Value(static_cast<std::int64_t>(descriptor.version.value())));
        descriptors.emplace_back(std::move(item));
        return true;
    });

    for (std::size_t index = 0; index < storage_.eventCount(); ++index) {
        const auto         event = projectEvent(*storage_.eventAt(index));
        eve::Value::Object item;
        item.emplace("domain", eve::Value(event.domain));
        item.emplace("enabled", eve::Value(event.enabled));
        item.emplace("generation", eve::Value(std::to_string(event.generation.value())));
        item.emplace("name", eve::Value(event.name));
        item.emplace("policyName", eve::Value(event.policyName));
        item.emplace("sequence", eve::Value(std::to_string(event.sequence.value())));
        item.emplace("version", eve::Value(static_cast<std::int64_t>(event.version.value())));
        events.emplace_back(std::move(item));
    }

    eve::Value::Object root;
    root.emplace("descriptors", eve::Value(std::move(descriptors)));
    root.emplace("events", eve::Value(std::move(events)));
    root.emplace("generations", eve::Value(std::move(generations)));
    root.emplace("nextEventSequence", eve::Value(std::to_string(storage_.nextEventSequence().value())));
    root.emplace("version", eve::Value(std::int64_t(1)));
    return eve::Value(std::move(root));
}

std::string PolicyRegistry::snapshotJson() const {
    auto encoded = snapshotPayload().toJson();
    if (!encoded.ok()) std::terminate();
    return std::move(encoded).takeValue();
}

eve::Result<void> PolicyRegistry::restoreJson(const std::string& json) {
    auto parsed = eve::Value::fromJson(json);
    if (!parsed.ok()) {
        return eve::Result<void>::failure(parsed.status());
    }
    return restorePayload(parsed.value());
}

eve::Result<void> PolicyRegistry::restorePayload(const eve::Value& value) {
    const auto* root = value.getIf<eve::Value::Object>();
    if (!root) {
        return eve::Result<void>::failure(
            eve::Diagnostic::error(eve::DiagnosticCode::ParseError, "policy snapshot must be an object"));
    }
    const auto*   snapshotVersion   = field(*root, "version");
    const auto*   versionNumber     = snapshotVersion ? snapshotVersion->getIf<std::int64_t>() : nullptr;
    const auto*   descriptorValue   = field(*root, "descriptors");
    const auto*   generationValue   = field(*root, "generations");
    const auto*   eventValue        = field(*root, "events");
    const auto*   nextSequenceValue = field(*root, "nextEventSequence");
    const auto*   descriptorArray   = descriptorValue ? descriptorValue->getIf<eve::Value::Array>() : nullptr;
    const auto*   generationArray   = generationValue ? generationValue->getIf<eve::Value::Array>() : nullptr;
    const auto*   eventArray        = eventValue ? eventValue->getIf<eve::Value::Array>() : nullptr;
    std::uint64_t nextSequence      = 0;
    if (!versionNumber || *versionNumber != 1 || !descriptorArray || !generationArray || !eventArray ||
        !nextSequenceValue || !readUint64String(*nextSequenceValue, nextSequence) || nextSequence == 0) {
        return eve::Result<void>::failure(
            eve::Diagnostic::error(eve::DiagnosticCode::ParseError, "invalid policy snapshot fields"));
    }

    Storage::State candidate;
    for (std::size_t index = 0; index < generationArray->size(); ++index) {
        const auto*   item = (*generationArray)[index].getIf<eve::Value::Object>();
        std::string   domain;
        std::string   name;
        std::uint64_t generation      = 0;
        const auto*   generationField = item ? field(*item, "generation") : nullptr;
        if (!item || !readString(*item, "domain", domain) || !readString(*item, "name", name) || domain.empty() ||
            name.empty() || !generationField || !readUint64String(*generationField, generation) || generation == 0 ||
            !candidate.entries.emplace(Key{domain, name}, Storage::Entry{eve::Generation(generation), std::nullopt})
                 .second) {
            return eve::Result<void>::failure(eve::Diagnostic::error(
                eve::DiagnosticCode::ParseError, "invalid policy generation at index " + std::to_string(index)));
        }
    }

    for (std::size_t index = 0; index < descriptorArray->size(); ++index) {
        const auto*        item = (*descriptorArray)[index].getIf<eve::Value::Object>();
        std::string        domain;
        std::string        name;
        std::string        kindName;
        std::string        schemaId;
        eve::SchemaVersion version;
        int                priority        = 0;
        std::uint64_t      generation      = 0;
        bool               enabled         = false;
        const auto*        versionField    = item ? field(*item, "version") : nullptr;
        const auto*        priorityField   = item ? field(*item, "priority") : nullptr;
        const auto*        enabledField    = item ? field(*item, "enabled") : nullptr;
        const auto*        generationField = item ? field(*item, "generation") : nullptr;
        const auto*        metadata        = item ? field(*item, "metadata") : nullptr;
        ImplementationKind kind            = ImplementationKind::Builtin;
        if (!item || !readString(*item, "domain", domain) || !readString(*item, "name", name) || !versionField ||
            !readPositiveSchemaVersion(*versionField, version) || !priorityField ||
            !readInt(*priorityField, priority) || !enabledField || !enabledField->isBool() || !generationField ||
            !readUint64String(*generationField, generation) || generation == 0 ||
            !readString(*item, "kind", kindName) || !parseImplementationKind(kindName, kind) || !metadata ||
            !readString(*item, "schemaId", schemaId)) {
            return eve::Result<void>::failure(eve::Diagnostic::error(
                eve::DiagnosticCode::ParseError, "invalid policy descriptor at index " + std::to_string(index)));
        }
        enabled    = *enabledField->getIf<bool>();
        auto entry = candidate.entries.find(Key{domain, name});
        if (entry == candidate.entries.end() || entry->second.generation != eve::Generation(generation) ||
            entry->second.value.has_value()) {
            return eve::Result<void>::failure(
                eve::Diagnostic::error(eve::DiagnosticCode::InvariantViolation,
                                       "inconsistent policy generation at index " + std::to_string(index)));
        }
        auto descriptor = makeDescriptor(domain, name, static_cast<int>(version.value()), priority, enabled, kind,
                                         schemaId, *metadata);
        if (!descriptor.ok()) return eve::Result<void>::failure(descriptor.status());
        descriptor.value().generation = eve::Generation(generation);
        entry->second.value           = std::move(descriptor).takeValue();
    }

    for (std::size_t index = 0; index < eventArray->size(); ++index) {
        const auto*        item = (*eventArray)[index].getIf<eve::Value::Object>();
        std::string        name;
        std::string        domain;
        std::string        policyName;
        std::uint64_t      sequence        = 0;
        std::uint64_t      generation      = 0;
        const auto*        sequenceField   = item ? field(*item, "sequence") : nullptr;
        const auto*        generationField = item ? field(*item, "generation") : nullptr;
        const auto*        enabledField    = item ? field(*item, "enabled") : nullptr;
        const auto*        versionField    = item ? field(*item, "version") : nullptr;
        eve::SchemaVersion version{1};
        if (!item || !readString(*item, "name", name) || !readString(*item, "domain", domain) ||
            !readString(*item, "policyName", policyName) || domain.empty() || policyName.empty() ||
            (name != "policy_registered" && name != "policy_replaced" && name != "policy_removed" &&
             name != "policy_enabled") ||
            !sequenceField || !readUint64String(*sequenceField, sequence) || sequence == 0 || !generationField ||
            !readUint64String(*generationField, generation) || generation == 0 || !enabledField ||
            !enabledField->isBool()) {
            return eve::Result<void>::failure(eve::Diagnostic::error(
                eve::DiagnosticCode::ParseError, "invalid policy event at index " + std::to_string(index)));
        }
        if (versionField && !readPositiveSchemaVersion(*versionField, version)) {
            return eve::Result<void>::failure(eve::Diagnostic::error(
                eve::DiagnosticCode::ParseError, "invalid policy event version at index " + std::to_string(index)));
        }
        const bool            removed = name == "policy_removed";
        const bool            enabled = *enabledField->getIf<bool>();
        const auto            entry   = candidate.entries.find(Key{domain, policyName});
        const eve::Generation eventGeneration(generation);
        if (entry == candidate.entries.end() || eventGeneration > entry->second.generation ||
            (eventGeneration == entry->second.generation && removed == entry->second.value.has_value())) {
            return eve::Result<void>::failure(eve::Diagnostic::error(
                eve::DiagnosticCode::InvariantViolation,
                "policy event does not match its registry entry at index " + std::to_string(index)));
        }
        if (eventGeneration == entry->second.generation && entry->second.value) {
            const auto& live = *entry->second.value;
            if (enabled != live.enabled || (versionField && version != live.version))
                return eve::Result<void>::failure(eve::Diagnostic::error(
                    eve::DiagnosticCode::InvariantViolation,
                    "policy event metadata does not match its current entry at index " + std::to_string(index)));
            version = live.version;
        }
        Storage::Event event;
        event.sequence = eve::EventSequence(sequence);
        event.operation =
            removed ? eve::RegistryOperation::Remove
                    : (name == "policy_registered" ? eve::RegistryOperation::Insert : eve::RegistryOperation::Replace);
        event.key          = Key{domain, policyName};
        event.generation   = eventGeneration;
        event.tombstone    = removed;
        event.label        = name == "policy_enabled" ? "enabled" : std::string{};
        event.data.version = version;
        event.data.enabled = enabled;
        candidate.events.push_back(std::move(event));
    }
    candidate.nextEventSequence = eve::EventSequence(nextSequence);

    auto restored = storage_.restoreState(std::move(candidate));
    if (!restored.ok()) {
        return eve::Result<void>::failure(restored.status());
    }
    clearEventProjection();
    revision_ = eve::Revision(nextSequence - 1);
    revisionSequence_ = eve::EventSequence(nextSequence);
    tick_     = eve::SimulationTick{};
    return eve::Result<void>::success(eve::Status::success(eve::StatusCode::Applied));
}

eve::Result<eve::SnapshotEnvelope> PolicyRegistry::snapshot(const eve::SnapshotHashProvider& hashProvider) const {
    return eve::makeSnapshotEnvelope("policyregistry.registry", policySchema(), eve::SchemaVersion(1), instanceId_,
                                     currentRevision(), tick_, snapshotPayload(), hashProvider);
}

eve::Result<void> PolicyRegistry::restoreSnapshot(const eve::SnapshotEnvelope&     source,
                                                  const eve::SnapshotHashProvider& hashProvider) {
    if (source.type != "policyregistry.registry" || source.schema != policySchema())
        return eve::Result<void>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::InvalidArgument, "snapshot does not belong to policyregistry::PolicyRegistry"));
    if (!instanceId_.isNil() && source.instanceId != instanceId_)
        return eve::Result<void>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::Conflict, "snapshot instanceId does not match policyregistry::PolicyRegistry"));
    auto migrated = policyMigrations().migrate(source, eve::SchemaVersion(1), hashProvider);
    if (!migrated.ok()) return eve::Result<void>::failure(migrated.status());
    const auto& candidate = migrated.value();
    auto        metadata  = eve::validateSnapshotPayloadMetadata(candidate.payload, candidate.revision, candidate.tick);
    if (!metadata.ok()) return eve::Result<void>::failure(metadata.status());
    auto restored = restorePayload(candidate.payload);
    if (!restored.ok()) return eve::Result<void>::failure(restored.status());
    instanceId_           = candidate.instanceId;
    revision_             = candidate.revision;
    tick_                 = candidate.tick;
    return eve::Result<void>::success();
}

eve::Result<std::string> PolicyRegistry::snapshotEnvelopeJson(const eve::SnapshotHashProvider& hashProvider) const {
    auto value = snapshot(hashProvider);
    if (!value.ok()) return eve::Result<std::string>::failure(value.status());
    return std::move(value).andThen(
        [](eve::SnapshotEnvelope&& envelope) { return eve::serializeSnapshotEnvelope(envelope); });
}

eve::Result<void> PolicyRegistry::restoreSnapshotJson(std::string_view                 json,
                                                      const eve::SnapshotHashProvider& hashProvider) {
    auto source = eve::parseSnapshotEnvelope(json, hashProvider);
    if (!source.ok()) return eve::Result<void>::failure(source.status());
    return restoreSnapshot(std::move(source).takeValue(), hashProvider);
}

eve::Subscription PolicyRegistry::subscribe(std::function<void(const PolicyEvent&)> callback) {
    return storage_.subscribe([callback = std::move(callback)](const Storage::Event& event) {
        if (!callback) return;
        const PolicyEvent projection = PolicyRegistry::projectEvent(event);
        callback(projection);
    });
}

std::unique_ptr<PolicyRegistry> PolicyRegistryModule::newRegistry() { return std::make_unique<PolicyRegistry>(); }

Module_IMPL(PolicyRegistryModule, new PolicyRegistryModule());

void PolicyRegistryModule::expose(ssq::Table& table) {
    const HSQUIRRELVM vm         = table.getHandle();
    auto              descriptor = table.addClass<PolicyDescriptor>(
        "PolicyDescriptor", std::function<PolicyDescriptor*()>([]() -> PolicyDescriptor* {
            throw std::runtime_error("PolicyDescriptor values come from a PolicyRegistry query");
        }),
        false);
    descriptor.addFunc("getDomain", [](PolicyDescriptor* v) { return v ? v->domain : std::string{}; });
    descriptor.addFunc("getName", [](PolicyDescriptor* v) { return v ? v->name : std::string{}; });
    descriptor.addFunc("getVersion", [](PolicyDescriptor* v) {
        return v ? static_cast<std::int64_t>(v->version.value()) : std::int64_t{0};
    });
    descriptor.addFunc("getPriority", [](PolicyDescriptor* v) { return v ? v->priority : 0; });
    descriptor.addFunc("isEnabled", [](PolicyDescriptor* v) { return v && v->enabled; });
    descriptor.addFunc("getKind",
                       [](PolicyDescriptor* v) { return v ? implementationKindName(v->kind) : std::string{}; });
    descriptor.addFunc("getSchemaId", [](PolicyDescriptor* v) { return v ? v->schemaId : std::string{}; });
    descriptor.addFunc("getMetadataJson", [](PolicyDescriptor* v) { return v ? v->metadataJson : std::string{}; });
    descriptor.addFunc("getGeneration", [](PolicyDescriptor* v) {
        return v ? static_cast<std::int64_t>(v->generation.value()) : std::int64_t{0};
    });

    auto event =
        table.addClass<PolicyEvent>("PolicyEvent", std::function<PolicyEvent*()>([]() -> PolicyEvent* {
                                        throw std::runtime_error("PolicyEvent values come from a PolicyRegistry query");
                                    }),
                                    false);
    event.addFunc("getSequence",
                  [](PolicyEvent* v) { return v ? static_cast<std::int64_t>(v->sequence.value()) : std::int64_t{0}; });
    event.addFunc("getName", [](PolicyEvent* v) { return v ? v->name : std::string{}; });
    event.addFunc("getDomain", [](PolicyEvent* v) { return v ? v->domain : std::string{}; });
    event.addFunc("getPolicyName", [](PolicyEvent* v) { return v ? v->policyName : std::string{}; });
    event.addFunc("getVersion",
                  [](PolicyEvent* v) { return v ? static_cast<std::int64_t>(v->version.value()) : std::int64_t{0}; });
    event.addFunc("getGeneration", [](PolicyEvent* v) {
        return v ? static_cast<std::int64_t>(v->generation.value()) : std::int64_t{0};
    });
    event.addFunc("isEnabled", [](PolicyEvent* v) { return v && v->enabled; });

    auto registry = table.addClass<PolicyRegistry>(
        "PolicyRegistry", std::function<PolicyRegistry*()>([]() -> PolicyRegistry* {
            throw std::runtime_error("PolicyRegistry instances are created with newRegistry");
        }),
        false);
    registry.addFunc("insert", [vm](PolicyRegistry* value, const std::string& domain, const std::string& policyName,
                                    int version, int priority, bool enabled, const std::string& kind,
                                    const std::string& schemaId, const std::string& metadataJson) {
        if (!value)
            return eve::script::projectResult(
                vm,
                eve::Result<PolicyHandle>::failure(eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument,
                                                                          "policy registry must not be null",
                                                                          "registry", {}, "policyregistry")),
                [](PolicyHandle&& handle) { return policyHandleValue(handle); });
        return eve::script::projectResult(
            vm, value->insert(domain, policyName, version, priority, enabled, kind, schemaId, metadataJson),
            [](PolicyHandle&& handle) { return policyHandleValue(handle); });
    });
    registry.addFunc("replace", [vm](PolicyRegistry* value, const std::string& domain, const std::string& policyName,
                                     int version, int priority, bool enabled, const std::string& kind,
                                     const std::string& schemaId, const std::string& metadataJson) {
        if (!value)
            return eve::script::projectResult(
                vm,
                eve::Result<PolicyHandle>::failure(eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument,
                                                                          "policy registry must not be null",
                                                                          "registry", {}, "policyregistry")),
                [](PolicyHandle&& handle) { return policyHandleValue(handle); });
        return eve::script::projectResult(
            vm, value->replace(domain, policyName, version, priority, enabled, kind, schemaId, metadataJson),
            [](PolicyHandle&& handle) { return policyHandleValue(handle); });
    });
    registry.addFunc("remove", [vm](PolicyRegistry* value, const std::string& domain, const std::string& policyName) {
        if (!value)
            return eve::script::projectResult(
                vm,
                eve::Result<PolicyHandle>::failure(eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument,
                                                                          "policy registry must not be null",
                                                                          "registry", {}, "policyregistry")),
                [](PolicyHandle&& handle) { return policyHandleValue(handle); });
        return eve::script::projectResult(vm, value->remove(domain, policyName),
                                          [](PolicyHandle&& handle) { return policyHandleValue(handle); });
    });
    registry.addFunc(
        "enable", [vm](PolicyRegistry* value, const std::string& domain, const std::string& policyName, bool enabled) {
            if (!value)
                return eve::script::projectResult(
                    vm,
                    eve::Result<PolicyHandle>::failure(eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument,
                                                                              "policy registry must not be null",
                                                                              "registry", {}, "policyregistry")),
                    [](PolicyHandle&& handle) { return policyHandleValue(handle); });
            return eve::script::projectResult(vm, value->enable(domain, policyName, enabled),
                                              [](PolicyHandle&& handle) { return policyHandleValue(handle); });
        });
    registry.addFunc("resolve", [vm](PolicyRegistry* value, const std::string& domain, const std::string& policyName) {
        if (!value)
            return eve::script::projectResult(
                vm,
                eve::Result<std::reference_wrapper<const PolicyDescriptor>>::failure(
                    eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument, "policy registry must not be null",
                                           "registry", {}, "policyregistry")),
                [](std::reference_wrapper<const PolicyDescriptor>&& descriptor) {
                    return policyDescriptorValue(descriptor.get());
                });
        return eve::script::projectResult(vm, value->resolve(domain, policyName),
                                          [](std::reference_wrapper<const PolicyDescriptor>&& descriptor) {
                                              return policyDescriptorValue(descriptor.get());
                                          });
    });
    registry.addFunc("resolveHandle", [vm](PolicyRegistry* value, const std::string& domain,
                                           const std::string& policyName, std::int64_t generation) {
        using DescriptorRef = std::reference_wrapper<const PolicyDescriptor>;
        if (!value)
            return eve::script::projectResult(
                vm,
                eve::Result<DescriptorRef>::failure(eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument,
                                                                           "policy registry must not be null",
                                                                           "registry", {}, "policyregistry")),
                [](DescriptorRef&& descriptor) { return policyDescriptorValue(descriptor.get()); });
        if (generation <= 0)
            return eve::script::projectResult(
                vm,
                eve::Result<DescriptorRef>::failure(eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument,
                                                                           "policy generation must be positive",
                                                                           "generation", {}, "policyregistry")),
                [](DescriptorRef&& descriptor) { return policyDescriptorValue(descriptor.get()); });
        return eve::script::projectResult(
            vm,
            value->resolveHandle(
                PolicyHandle{domain, policyName, eve::Generation(static_cast<std::uint64_t>(generation))}),
            [](DescriptorRef&& descriptor) { return policyDescriptorValue(descriptor.get()); });
    });
    registry.addFunc("handle", [vm](PolicyRegistry* value, const std::string& domain, const std::string& policyName) {
        if (!value)
            return eve::script::projectResult(
                vm,
                eve::Result<PolicyHandle>::failure(eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument,
                                                                          "policy registry must not be null",
                                                                          "registry", {}, "policyregistry")),
                [](PolicyHandle&& handle) { return policyHandleValue(handle); });
        return eve::script::projectResult(vm, value->handle(domain, policyName),
                                          [](PolicyHandle&& handle) { return policyHandleValue(handle); });
    });
    registry.addFunc("select", [vm](PolicyRegistry* v, const std::string& d) {
        return copyPolicyObject(vm, v ? v->select(d) : nullptr);
    });
    registry.addFunc("size", &PolicyRegistry::size);
    registry.addFunc("countDomain", &PolicyRegistry::countDomain);
    registry.addFunc("at", [vm](PolicyRegistry* v, int i) { return copyPolicyObject(vm, v ? v->at(i) : nullptr); });
    registry.addFunc("atDomain", [vm](PolicyRegistry* v, const std::string& d, int i) {
        return copyPolicyObject(vm, v ? v->atDomain(d, i) : nullptr);
    });
    registry.addFunc("eventCount", &PolicyRegistry::eventCount);
    registry.addFunc("eventAt",
                     [vm](PolicyRegistry* v, int i) { return copyPolicyObject(vm, v ? v->eventAt(i) : nullptr); });
    registry.addFunc("clearEvents", &PolicyRegistry::clearEvents);
    registry.addFunc("snapshotJson", &PolicyRegistry::snapshotJson);
    registry.addFunc("restoreJson", [vm](PolicyRegistry* value, const std::string& json) {
        if (!value)
            return eve::script::projectResult(
                vm, eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument,
                                                                      "policy registry must not be null", "registry",
                                                                      {}, "policyregistry")));
        return eve::script::projectResult(vm, value->restoreJson(json));
    });
    registry.addFunc("generationOf", [vm](PolicyRegistry* value, const std::string& domain,
                                          const std::string& policyName) {
        if (!value)
            return eve::script::projectResult(
                vm,
                eve::Result<eve::Generation>::failure(eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument,
                                                                             "policy registry must not be null",
                                                                             "registry", {}, "policyregistry")),
                [](eve::Generation generation) { return eve::Value(static_cast<std::int64_t>(generation.value())); });
        return eve::script::projectResult(vm, value->generationOf(domain, policyName), [](eve::Generation generation) {
            return eve::Value(static_cast<std::int64_t>(generation.value()));
        });
    });

    auto cls = table.addClass(name, PolicyRegistryModule::create, false);
    expose(cls);
}

void PolicyRegistryModule::expose(ssq::Class& cls) {
    cls.addFunc("getName", &PolicyRegistryModule::getName);
    const HSQUIRRELVM vm = cls.getHandle();
    cls.addFunc("newRegistry", [vm](PolicyRegistryModule* module) {
        if (!module) throw std::runtime_error("policy registry module must not be null");
        return projectOwnedPolicyObject(vm, module->newRegistry());
    });
}

}  // namespace eve::policyregistry
