#include "effects/Effects.h"

#include "common/Exception.h"
#include "common/SquirrelBinding.h"

#include <simplesquirrel/simplesquirrel.hpp>

#include <cstdint>
#include <functional>
#include <utility>

namespace eve::effects {

namespace {

/** @brief Script-owned proxy; the effect container remains module-owned. */
struct ScriptEffectContainer {
    explicit ScriptEffectContainer(EffectContainerHandleRef value) : reference(value) {}
    ~ScriptEffectContainer() noexcept {
        Effects::release(reference).ignore("script effect container proxy destruction");
    }
    EffectContainerHandleRef reference;
};

struct ScriptEffect {
    EffectContainerHandleRef container;
    EffectHandle             handle;
};

struct ScriptEffectPayload {
    ScriptEffect effect;
};

Effect* resolveEffect(const ScriptEffect* reference) {
    if (!reference) return nullptr;
    const auto container = Effects::resolve(reference->container);
    if (!container.isBound() || container->generation() != reference->handle.containerGeneration) return nullptr;
    return container->find(reference->handle.instanceId);
}

EffectPayload* resolvePayload(ScriptEffectPayload* reference) {
    if (!reference) return nullptr;
    auto* effect = resolveEffect(&reference->effect);
    return effect ? &effect->payload : nullptr;
}

eve::Result<void> staleEffect() {
    return eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::StaleHandle, "effect handle is stale",
                                                             "effect", {}, "effects.squirrel"));
}

template <class T>
ssq::Object ownedChild(HSQUIRRELVM vm, T value) {
    auto owned = eve::script::makeOwnedSquirrelInstance<T>(vm, std::make_unique<T>(std::move(value)));
    if (!owned) throw eve::Exception("%s", owned.status().describe().c_str());
    return std::move(owned).takeValue();
}

template <class Lookup, class... Args>
ssq::Object projectEffect(HSQUIRRELVM vm, ScriptEffectContainer* value, Lookup lookup, const Args&... arguments) {
    if (!value) return ssq::Object(vm);
    const auto container = Effects::resolve(value->reference);
    if (!container.isBound()) return ssq::Object(vm);
    const auto* effect = std::invoke(lookup, *container, arguments...);
    if (!effect) return ssq::Object(vm);
    return ownedChild(vm, ScriptEffect{value->reference, EffectHandle{effect->id, container->generation()}});
}

eve::Result<EffectDefinition> effectDefinitionFromBinding(const std::string& type, int priority, float duration,
                                                          const std::string& stackKey,
                                                          const std::string& policyNameValue) {
    StackPolicy policy;
    if (!parsePolicy(policyNameValue, policy))
        return eve::Result<EffectDefinition>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::InvalidArgument, "unknown effect stack policy", "policy", {}, "effects.squirrel"));

    EffectDefinition definition;
    definition.id       = type;
    definition.stackKey = stackKey;
    definition.priority = priority;
    definition.duration = duration;
    switch (policy) {
        case StackPolicy::Replace: definition.policy.stackMode = StackMode::Replace; break;
        case StackPolicy::Stack: definition.policy.stackMode = StackMode::NewInstance; break;
        case StackPolicy::Refresh: definition.policy.stackMode = StackMode::Reuse; break;
    }
    auto validation = definition.validate();
    if (!validation.ok()) return eve::Result<EffectDefinition>::failure(validation.status());
    return eve::Result<EffectDefinition>::success(std::move(definition));
}

eve::Value effectUpdateProjection(const EffectUpdateSummary& summary) {
    return eve::Value(eve::Value::Object{
        {"expired", eve::Value(static_cast<std::int64_t>(summary.expired))},
        {"elapsedSeconds", eve::Value(summary.elapsedSeconds)},
        {"tick", eve::Value(static_cast<std::int64_t>(summary.tick.value()))},
    });
}

ssq::Table makeOwnedContainer(HSQUIRRELVM vm, eve::Result<EffectContainerHandleRef> reference) {
    if (!reference) return eve::script::projectStatusResult(vm, reference.status());
    const auto ref = std::move(reference).takeValue();
    auto       object =
        eve::script::makeOwnedSquirrelInstance<ScriptEffectContainer>(vm, std::make_unique<ScriptEffectContainer>(ref));
    if (!object) return eve::script::projectStatusResult(vm, object.status());
    ssq::Object owned = std::move(object).takeValue();
    auto        result = eve::script::projectStatusResult(vm, eve::Status::success(eve::StatusCode::Applied));
    result.set("value", owned);
    result.set("ownership", std::string("owned"));
    result.set("ownerEpoch", static_cast<std::int64_t>(ref.ownerEpoch));
    result.set("handle", static_cast<std::int64_t>(ref.packed()));
    return result;
}

}  // namespace

eve::Result<EffectContainerHandleRef> Effects::newContainer() {
    Effects* module = Effects::create();
    return module->containers_.emplace(std::make_unique<EffectContainer>());
}

eve::script::Borrowed<EffectContainer> Effects::resolve(EffectContainerHandleRef reference) noexcept {
    Effects* module = ModuleManager::getInstance<Effects>("Effects");
    if (!module) return {};
    return module->containers_.resolve(reference);
}

eve::Result<void> Effects::release(EffectContainerHandleRef reference) {
    Effects* module = ModuleManager::getInstance<Effects>("Effects");
    if (!module)
        return eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::StaleHandle,
                                                                 "Effects module is no longer loaded", "container", {},
                                                                 "effects.squirrel"));
    return module->containers_.erase(reference);
}

bool Effects::isStale(EffectContainerHandleRef reference) noexcept {
    if (!reference.isValid()) return false;
    Effects* module = ModuleManager::getInstance<Effects>("Effects");
    return !module || module->containers_.isStale(reference);
}

Module_IMPL(Effects, new Effects());

void Effects::expose(ssq::Table& table) {
    const HSQUIRRELVM vm      = table.getHandle();
    auto              payload = table.addClass<ScriptEffectPayload>(
        "EffectPayload", std::function<ScriptEffectPayload*()>([]() -> ScriptEffectPayload* { return nullptr; }),
        false);
    payload.addFunc("setString", [](ScriptEffectPayload* value, const std::string& key, const std::string& text) {
        if (auto* target = resolvePayload(value)) target->setString(key, text);
    });
    payload.addFunc("setNumber", [](ScriptEffectPayload* value, const std::string& key, float number) {
        if (auto* target = resolvePayload(value)) target->setNumber(key, number);
    });
    payload.addFunc("setBool", [](ScriptEffectPayload* value, const std::string& key, bool flag) {
        if (auto* target = resolvePayload(value)) target->setBool(key, flag);
    });
    payload.addFunc("setNull", [](ScriptEffectPayload* value, const std::string& key) {
        if (auto* target = resolvePayload(value)) target->setNull(key);
    });
    payload.addFunc("setJson", [vm](ScriptEffectPayload* value, const std::string& key, const std::string& json) {
        auto* target = resolvePayload(value);
        return eve::script::projectResult(vm, target ? target->setJson(key, json) : staleEffect());
    });
    payload.addFunc("has", [](ScriptEffectPayload* value, const std::string& key) {
        const auto* target = resolvePayload(value);
        return target && target->has(key);
    });
    payload.addFunc("erase", [vm](ScriptEffectPayload* value, const std::string& key) {
        auto* target = resolvePayload(value);
        return eve::script::projectResult(vm, target ? target->erase(key) : staleEffect());
    });
    payload.addFunc("getJson", [](ScriptEffectPayload* value, const std::string& key) {
        const auto* target = resolvePayload(value);
        return target ? target->getJson(key) : std::string{};
    });
    payload.addFunc("toJson", [](ScriptEffectPayload* value) {
        const auto* target = resolvePayload(value);
        return target ? target->toJson() : std::string{};
    });
    payload.addFunc("clear", [](ScriptEffectPayload* value) {
        if (auto* target = resolvePayload(value)) target->clear();
    });

    auto effect = table.addClass<ScriptEffect>(
        "Effect", std::function<ScriptEffect*()>([]() -> ScriptEffect* { return nullptr; }), false);
    effect.addFunc("getId", [](ScriptEffect* value) -> std::string {
        const auto* target = resolveEffect(value);
        return target ? target->id : std::string{};
    });
    effect.addFunc("getSubject", [](ScriptEffect* value) -> std::string {
        const auto* target = resolveEffect(value);
        return target ? target->subject : std::string{};
    });
    effect.addFunc("getType", [](ScriptEffect* value) -> std::string {
        const auto* target = resolveEffect(value);
        return target ? target->type : std::string{};
    });
    effect.addFunc("getSource", [](ScriptEffect* value) -> std::string {
        const auto* target = resolveEffect(value);
        return target ? target->source : std::string{};
    });
    effect.addFunc("getStackKey", [](ScriptEffect* value) -> std::string {
        const auto* target = resolveEffect(value);
        return target ? target->stackKey : std::string{};
    });
    effect.addFunc("getPriority", [](ScriptEffect* value) -> int {
        const auto* target = resolveEffect(value);
        return target ? target->priority : 0;
    });
    effect.addFunc("getDuration", [](ScriptEffect* value) -> float {
        const auto* target = resolveEffect(value);
        return target ? static_cast<float>(target->duration) : 0.f;
    });
    effect.addFunc("getRemaining", [](ScriptEffect* value) -> float {
        const auto* target = resolveEffect(value);
        return target ? static_cast<float>(target->remaining) : 0.f;
    });
    effect.addFunc("getMagnitude", [](ScriptEffect* value) -> float {
        const auto* target = resolveEffect(value);
        return target ? static_cast<float>(target->magnitude) : 0.f;
    });
    effect.addFunc("getStackCount", [](ScriptEffect* value) -> int {
        const auto* target = resolveEffect(value);
        return target ? static_cast<int>(target->stackCount) : 0;
    });
    effect.addFunc("tagCount", [](ScriptEffect* value) {
        const auto* target = resolveEffect(value);
        return target ? target->tagCount() : 0;
    });
    effect.addFunc("getPayload", [vm](ScriptEffect* value) {
        return resolveEffect(value) ? ownedChild(vm, ScriptEffectPayload{*value}) : ssq::Object(vm);
    });
    effect.addFunc("addTag", [vm](ScriptEffect* value, const std::string& tag) {
        auto* target = resolveEffect(value);
        return eve::script::projectResult(vm, target ? target->addTag(tag) : staleEffect());
    });
    effect.addFunc("removeTag", [vm](ScriptEffect* value, const std::string& tag) {
        auto* target = resolveEffect(value);
        return eve::script::projectResult(vm, target ? target->removeTag(tag) : staleEffect());
    });
    effect.addFunc("hasTag", [](ScriptEffect* value, const std::string& tag) {
        const auto* target = resolveEffect(value);
        return target && target->hasTag(tag);
    });
    effect.addFunc("tagAt", [](ScriptEffect* value, int index) {
        const auto* target = resolveEffect(value);
        return target ? target->tagAt(index) : std::string{};
    });

    auto event = table.addClass<EffectEvent>(
        "EffectEvent", std::function<EffectEvent*()>([]() -> EffectEvent* { return nullptr; }), false);
    event.addFunc("getSequence", [](EffectEvent* value) {
        return value ? static_cast<std::int64_t>(value->sequence) : std::int64_t{0};
    });
    event.addFunc("getKind", [](EffectEvent* value) { return value ? eventKindName(value->kind) : std::string{}; });
    event.addFunc("getEffectId", [](EffectEvent* value) { return value ? value->effectId : std::string{}; });
    event.addFunc("getSubject", [](EffectEvent* value) { return value ? value->subject : std::string{}; });
    event.addFunc("getType", [](EffectEvent* value) { return value ? value->type : std::string{}; });
    event.addFunc("getSource", [](EffectEvent* value) { return value ? value->source : std::string{}; });
    event.addFunc("getReason", [](EffectEvent* value) { return value ? value->reason : std::string{}; });

    // Canonical script ownership path. The proxy is owned by Squirrel through
    // a release hook; each operation resolves its RuntimeHandleRef as a
    // Borrowed observation and therefore detects release/unload staleness.
    auto ownedContainer = table.addClass<ScriptEffectContainer>(
        "EffectContainerProxy",
        std::function<ScriptEffectContainer*()>([]() -> ScriptEffectContainer* { return nullptr; }), false);
    ownedContainer.addFunc("ownership", [](ScriptEffectContainer*) {
        return std::string(eve::script::objectSemanticName(eve::script::ObjectSemantic::Owned));
    });
    ownedContainer.addFunc(
        "handle", [](ScriptEffectContainer* value) { return value ? value->reference.packed() : std::uint64_t{0}; });
    ownedContainer.addFunc("isStale",
                           [](ScriptEffectContainer* value) { return !value || Effects::isStale(value->reference); });
    ownedContainer.addFunc("release", [vm](ScriptEffectContainer* value) {
        if (!value)
            return eve::script::projectResult(
                vm, eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument,
                                                                      "owned effect container proxy must not be null",
                                                                      "container", {}, "effects.squirrel")));
        auto result = Effects::release(value->reference);
        // Retain the coordinates after release so the same script object can
        // report a stale handle and a second release returns StaleHandle.
        return eve::script::projectResult(vm, std::move(result));
    });
    ownedContainer.addFunc(
        "apply", [vm](ScriptEffectContainer* value, const std::string& subject, const std::string& type,
                      const std::string& source, int priority, float duration, const std::string& stackKey,
                      const std::string& policyNameValue) {
            if (!value)
                return eve::script::projectResult(
                    vm,
                    eve::Result<std::string>::failure(eve::Diagnostic::error(
                        eve::DiagnosticCode::InvalidArgument, "owned effect container proxy must not be null",
                        "container", {}, "effects.squirrel")),
                    [](std::string&& id) { return eve::Value(std::move(id)); });
            auto containerView = Effects::resolve(value->reference);
            if (!containerView.isBound())
                return eve::script::projectResult(
                    vm,
                    eve::Result<std::string>::failure(eve::Diagnostic::error(eve::DiagnosticCode::StaleHandle,
                                                                             "owned effect container handle is stale",
                                                                             "container", {}, "effects.squirrel")),
                    [](std::string&& id) { return eve::Value(std::move(id)); });
            auto definition = effectDefinitionFromBinding(type, priority, duration, stackKey, policyNameValue);
            if (!definition)
                return eve::script::projectResult(
                    vm,
                    eve::Result<std::string>::failure(eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument,
                                                                             definition.status().describe(),
                                                                             "definition", {}, "effects.squirrel")),
                    [](std::string&& id) { return eve::Value(std::move(id)); });
            auto input = std::move(definition).takeValue();
            return eve::script::projectResult(vm, containerView->apply(input, subject, source),
                                              [](std::string&& id) { return eve::Value(std::move(id)); });
        });
    ownedContainer.addFunc("update", [vm](ScriptEffectContainer* value, float dt) {
        if (!value)
            return eve::script::projectResult(
                vm,
                eve::Result<EffectUpdateSummary>::failure(eve::Diagnostic::error(
                    eve::DiagnosticCode::InvalidArgument, "owned effect container proxy must not be null", "container",
                    {}, "effects.squirrel")),
                [](const EffectUpdateSummary& summary) { return effectUpdateProjection(summary); });
        auto containerView = Effects::resolve(value->reference);
        if (!containerView.isBound())
            return eve::script::projectResult(
                vm,
                eve::Result<EffectUpdateSummary>::failure(
                    eve::Diagnostic::error(eve::DiagnosticCode::StaleHandle, "owned effect container handle is stale",
                                           "container", {}, "effects.squirrel")),
                [](const EffectUpdateSummary& summary) { return effectUpdateProjection(summary); });
        return eve::script::projectResult(vm, containerView->update(dt), [](const EffectUpdateSummary& summary) {
            return effectUpdateProjection(summary);
        });
    });
    ownedContainer.addFunc("clear", [](ScriptEffectContainer* value) {
        if (!value) return;
        auto containerView = Effects::resolve(value->reference);
        if (containerView.isBound()) containerView->clear();
    });
    ownedContainer.addFunc("find", [vm](ScriptEffectContainer* value, const std::string& id) {
        return projectEffect(
            vm, value, [](const EffectContainer& container, const std::string& key) { return container.find(key); },
            id);
    });
    ownedContainer.addFunc("effectCount", [](ScriptEffectContainer* value) {
        auto containerView = value ? Effects::resolve(value->reference) : eve::script::Borrowed<EffectContainer>();
        return containerView.isBound() ? containerView->effectCount() : 0;
    });
    ownedContainer.addFunc("effectAt", [vm](ScriptEffectContainer* value, int index) {
        return projectEffect(
            vm, value, [](const EffectContainer& container, int offset) { return container.effectAt(offset); }, index);
    });
    ownedContainer.addFunc("subjectCount", [](ScriptEffectContainer* value, const std::string& subject) {
        auto containerView = value ? Effects::resolve(value->reference) : eve::script::Borrowed<EffectContainer>();
        return containerView.isBound() ? containerView->subjectCount(subject) : 0;
    });
    ownedContainer.addFunc("subjectAt", [vm](ScriptEffectContainer* value, const std::string& subject, int index) {
        return projectEffect(
            vm, value,
            [](const EffectContainer& container, const std::string& key, int offset) {
                return container.subjectAt(key, offset);
            },
            subject, index);
    });
    ownedContainer.addFunc(
        "taggedCount", [](ScriptEffectContainer* value, const std::string& subject, const std::string& tag) {
            auto containerView = value ? Effects::resolve(value->reference) : eve::script::Borrowed<EffectContainer>();
            return containerView.isBound() ? containerView->taggedCount(subject, tag) : 0;
        });
    ownedContainer.addFunc(
        "taggedAt", [vm](ScriptEffectContainer* value, const std::string& subject, const std::string& tag, int index) {
            return projectEffect(
                vm, value,
                [](const EffectContainer& container, const std::string& key, const std::string& category, int offset) {
                    return container.taggedAt(key, category, offset);
                },
                subject, tag, index);
        });
    ownedContainer.addFunc("eventCount", [](ScriptEffectContainer* value) {
        auto containerView = value ? Effects::resolve(value->reference) : eve::script::Borrowed<EffectContainer>();
        return containerView.isBound() ? containerView->eventCount() : 0;
    });
    ownedContainer.addFunc("eventAt", [vm](ScriptEffectContainer* value, int index) {
        const auto  container = value ? Effects::resolve(value->reference) : eve::script::Borrowed<EffectContainer>();
        const auto* found     = container.isBound() ? container->eventAt(index) : nullptr;
        return found ? ownedChild(vm, *found) : ssq::Object(vm);
    });
    ownedContainer.addFunc("clearEvents", [](ScriptEffectContainer* value) {
        auto containerView = value ? Effects::resolve(value->reference) : eve::script::Borrowed<EffectContainer>();
        if (containerView.isBound()) containerView->clearEvents();
    });
    ownedContainer.addFunc(
        "remove", [vm](ScriptEffectContainer* value, const std::string& id, const std::string& reason) {
            if (!value)
                return eve::script::projectResult(
                    vm, eve::Result<void>::failure(eve::Diagnostic::error(
                            eve::DiagnosticCode::InvalidArgument, "owned effect container proxy must not be null",
                            "container", {}, "effects.squirrel")));
            auto containerView = Effects::resolve(value->reference);
            if (!containerView.isBound())
                return eve::script::projectResult(
                    vm, eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::StaleHandle,
                                                                          "owned effect container handle is stale",
                                                                          "container", {}, "effects.squirrel")));
            return eve::script::projectResult(vm, containerView->remove(id, reason));
        });
    ownedContainer.addFunc(
        "applyCanonical", [vm](ScriptEffectContainer* value, const std::string& subject, const std::string& type,
                               const std::string& source, int priority, float duration, const std::string& stackKey,
                               const std::string& policyNameValue) {
            if (!value)
                return eve::script::projectResult(
                    vm,
                    eve::Result<eve::EffectId>::failure(eve::Diagnostic::error(
                        eve::DiagnosticCode::InvalidArgument, "owned effect container proxy must not be null",
                        "container", {}, "effects.squirrel")),
                    [](eve::EffectId id) { return eve::Value(id.isNil() ? std::string{} : id.format()); });
            auto containerView = Effects::resolve(value->reference);
            if (!containerView.isBound())
                return eve::script::projectResult(
                    vm,
                    eve::Result<eve::EffectId>::failure(eve::Diagnostic::error(eve::DiagnosticCode::StaleHandle,
                                                                               "owned effect container handle is stale",
                                                                               "container", {}, "effects.squirrel")),
                    [](eve::EffectId id) { return eve::Value(id.isNil() ? std::string{} : id.format()); });
            auto definition = effectDefinitionFromBinding(type, priority, duration, stackKey, policyNameValue);
            if (!definition.ok())
                return eve::script::projectResult(
                    vm,
                    eve::Result<eve::EffectId>::failure(eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument,
                                                                               definition.status().describe(),
                                                                               "definition", {}, "effects.squirrel")),
                    [](eve::EffectId id) { return eve::Value(id.isNil() ? std::string{} : id.format()); });
            auto input = std::move(definition).takeValue();
            return eve::script::projectResult(
                vm, containerView->applyCanonical(input, subject, source),
                [](eve::EffectId id) { return eve::Value(id.isNil() ? std::string{} : id.format()); });
        });

    auto cls = table.addClass(name, Effects::create, false);
    expose(cls);
}

void Effects::expose(ssq::Class& cls) {
    cls.addFunc("getName", &Effects::getName);
    cls.addFunc("newContainer", [vm = cls.getHandle()](Effects*) -> ssq::Table {
        return makeOwnedContainer(vm, Effects::newContainer());
    });
}

}  // namespace eve::effects
