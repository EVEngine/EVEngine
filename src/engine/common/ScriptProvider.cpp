#include "common/ScriptProvider.h"

#include "common/Assert.h"
#include "common/Diagnostic.h"
#include "common/ScriptError.h"
#include "common/SquirrelBinding.h"
#include "common/SquirrelOwnership.h"

#include <simplesquirrel/simplesquirrel.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <exception>
#include <limits>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace eve {

namespace {

struct CapabilityNameHash {
    using is_transparent = void;
    std::size_t operator()(std::string_view name) const noexcept { return std::hash<std::string_view>{}(name); }
};

/** One published provider: its rooted instance plus its publishing bookkeeping. */
struct ProviderEntry {
    /** Rooted while published; unbound after retirement. */
    script::OwnedSquirrelObject instance;
    /** Publication identity allocated by the registry. */
    std::uint64_t generation = 0;
    /** Capability this provider was published for; empty when published plainly. */
    std::string capability;
    /** Removes the adapter `capability` was bound with. Empty when not bound. */
    ScriptCapabilityUnbinder unbinder;
};

/** Composition-time declaration that one capability may be served from script. */
struct CapabilitySeam {
    ScriptCapabilityBinder   binder;
    ScriptCapabilityUnbinder unbinder;
};

Diagnostic providerDiagnostic(DiagnosticCode code, std::string message, const std::string& path) {
    return Diagnostic::error(code, std::move(message), path);
}

/**
 * @brief Text of the VM's last script error, for an actionable diagnostic.
 *
 * Provider methods are user script: a mistake in one must surface as a `Failed`
 * result naming the script error, never as a raise into a native frame. Every call
 * below therefore passes `raiseerror = SQFalse` and reads the error here instead.
 */
std::string lastScriptErrorText(HSQUIRRELVM vm) {
    const script::ScriptErrorContext context = script::takeLastScriptError(vm);
    if (context.empty()) return "unknown script error";
    return script::formatScriptError(context);
}

/**
 * @brief Push the value of `instance.method`, or report why it cannot be called.
 * @return Success with the closure on top of the stack, or a structured failure.
 * @remarks The caller owns the stack frame.
 */
Result<void> pushProviderMethod(HSQUIRRELVM vm, HSQOBJECT instance, const std::string& method) {
    sq_pushobject(vm, instance);
    sq_pushstring(vm, method.c_str(), -1);
    if (SQ_FAILED(sq_get(vm, -2))) {
        return Result<void>::failure(
            providerDiagnostic(DiagnosticCode::Unsupported, "script provider has no method '" + method + "'", method));
    }
    const SQObjectType type = sq_gettype(vm, -1);
    if (type != OT_CLOSURE && type != OT_NATIVECLOSURE) {
        return Result<void>::failure(providerDiagnostic(
            DiagnosticCode::Unsupported, "script provider member '" + method + "' is not a method", method));
    }
    return Result<void>::success();
}

/**
 * @brief Push one marshalled argument; the inverse of the `ScriptArg` factories.
 *
 * A scalar is one VM push; `Table` goes through the shared `Value` projection
 * (`common/SquirrelBinding.h`), which is the only recursive Squirrel converter in the repo.
 * It can fail (unsupported kind, depth/element bound), so the failure is reported rather than
 * pushed as a broken argument.
 */
Result<void> pushScriptArg(HSQUIRRELVM vm, const ScriptArg& arg) {
    switch (arg.kind) {
        case ScriptArg::Kind::Integer: sq_pushinteger(vm, SQInteger(arg.integer)); break;
        case ScriptArg::Kind::Number: sq_pushfloat(vm, SQFloat(arg.number)); break;
        case ScriptArg::Kind::Boolean: sq_pushbool(vm, arg.boolean ? SQTrue : SQFalse); break;
        case ScriptArg::Kind::Text: sq_pushstring(vm, arg.text.c_str(), SQInteger(arg.text.size())); break;
        case ScriptArg::Kind::Table: {
            auto pushed = script::pushValue(vm, Value::object(arg.table));
            if (!pushed.ok()) return pushed;
            break;
        }
    }
    return Result<void>::success();
}

/** @brief Read a numeric script value; the method name makes the failure actionable. */
Result<double> readNumericResult(HSQUIRRELVM vm, const std::string& methodName) {
    const SQObjectType resultType = sq_gettype(vm, -1);
    if (resultType != OT_FLOAT && resultType != OT_INTEGER) {
        return Result<double>::failure(
            providerDiagnostic(DiagnosticCode::InvalidArgument,
                               "script provider method '" + methodName + "' did not return a number", methodName));
    }
    if (resultType == OT_FLOAT) {
        SQFloat value = 0.f;
        if (SQ_FAILED(sq_getfloat(vm, -1, &value))) {
            return Result<double>::failure(providerDiagnostic(
                DiagnosticCode::InvalidArgument, "script provider returned an unreadable float", methodName));
        }
        return Result<double>::success(double(value));
    }
    SQInteger value = 0;
    if (SQ_FAILED(sq_getinteger(vm, -1, &value))) {
        return Result<double>::failure(providerDiagnostic(
            DiagnosticCode::InvalidArgument, "script provider returned an unreadable integer", methodName));
    }
    return Result<double>::success(double(value));
}

/** Upper bound on a returned array: the payload is untrusted script data. */
constexpr SQInteger kMaxResultElements = 64;

/** @brief Read the top of the stack as a number, whatever numeric kind it is. */
Result<double> readNumericElement(HSQUIRRELVM vm, SQInteger index, const std::string& methodName) {
    const SQObjectType type = sq_gettype(vm, index);
    if (type == OT_FLOAT) {
        SQFloat value = 0.f;
        if (SQ_FAILED(sq_getfloat(vm, index, &value))) {
            return Result<double>::failure(providerDiagnostic(
                DiagnosticCode::InvalidArgument, "script provider returned an unreadable float", methodName));
        }
        return Result<double>::success(double(value));
    }
    SQInteger value = 0;
    if (SQ_FAILED(sq_getinteger(vm, index, &value))) {
        return Result<double>::failure(providerDiagnostic(
            DiagnosticCode::InvalidArgument, "script provider returned an unreadable integer", methodName));
    }
    return Result<double>::success(double(value));
}

/** @brief Read the top of the stack as an array of numbers. */
Result<std::vector<double>> readNumericArray(HSQUIRRELVM vm, const std::string& methodName) {
    if (sq_gettype(vm, -1) != OT_ARRAY) {
        return Result<std::vector<double>>::failure(
            providerDiagnostic(DiagnosticCode::InvalidArgument,
                               "script provider method '" + methodName + "' did not return an array", methodName));
    }
    const SQInteger count = sq_getsize(vm, -1);
    if (count < 0 || count > kMaxResultElements) {
        return Result<std::vector<double>>::failure(
            providerDiagnostic(DiagnosticCode::InvalidArgument,
                               "script provider method '" + methodName + "' returned " + std::to_string(count) +
                                   " elements; the limit is " + std::to_string(kMaxResultElements),
                               methodName));
    }

    std::vector<double> out;
    out.reserve(std::size_t(count));
    const SQInteger top = sq_gettop(vm);
    for (SQInteger i = 0; i < count; ++i) {
        sq_pushinteger(vm, i);
        if (SQ_FAILED(sq_get(vm, -2))) break;
        auto element = readNumericElement(vm, -1, methodName);
        sq_settop(vm, top);  // drop the element again
        if (!element) return Result<std::vector<double>>::failure(element.status());
        out.push_back(element.value());
    }
    return Result<std::vector<double>>::success(std::move(out));
}

/** @brief Reader used when the caller does not want the script's return value. */
Result<double> ignoreResult(HSQUIRRELVM, const std::string&) { return Result<double>::success(0.0); }

/**
 * @brief Read the top of the stack as a whole owning `Value` tree.
 *
 * The conversion is the shared, bounded one (`common/SquirrelBinding.h`): depth and element
 * limits, cycle detection, non-finite rejection. Nothing is coerced — a table stays a table.
 */
Result<Value> readValueResult(HSQUIRRELVM vm, const std::string& methodName) {
    auto converted =
        script::valueFromSquirrel(vm, -1, script::SquirrelValueOptions{64, 100000, "script.provider." + methodName});
    if (!converted.ok())
        return Result<Value>::failure(
            providerDiagnostic(DiagnosticCode::InvalidArgument,
                               "script provider method '" + methodName +
                                   "' returned a value that cannot be converted: " + converted.status().describe(),
                               methodName));
    return converted;
}

/**
 * @brief Invoke one provider method with `args`, letting `readResult` collect the value.
 *
 * The whole call discipline lives here: a missing or non-method member is
 * `Unsupported` rather than a silent no-op, a raising method is `Failed` rather
 * than a raise into the native frame, and the VM stack is restored to its entry
 * depth on every path. The return value is always requested, so `readResult` only
 * has to decide whether it cares about it.
 *
 * @tparam Reader Callable taking `(HSQUIRRELVM, const std::string& methodName)`
 *         and returning `Result<T>`; it runs with the return value on top of the
 *         stack.
 */
template <class Reader>
auto invokeProvider(const ssq::Object& instance, std::string_view method, std::span<const ScriptArg> args,
                    Reader&& readResult) -> std::invoke_result_t<Reader, HSQUIRRELVM, const std::string&> {
    using Outcome = std::invoke_result_t<Reader, HSQUIRRELVM, const std::string&>;

    HSQUIRRELVM       vm = instance.getHandle();
    const std::string methodName(method);
    if (!vm) {
        return Outcome::failure(
            providerDiagnostic(DiagnosticCode::Failed, "script provider has no live VM", methodName));
    }

    struct StackRestore {
        HSQUIRRELVM vm;
        SQInteger   top;
        ~StackRestore() { sq_settop(vm, top); }
    } stack{vm, sq_gettop(vm)};

    const HSQOBJECT raw    = instance.getRaw();
    auto            pushed = pushProviderMethod(vm, raw, methodName);
    if (!pushed) return Outcome::failure(pushed.status());

    sq_push(vm, -2);  // Copy the rooted receiver as `this`.
    for (const ScriptArg& arg : args) {
        auto pushed = pushScriptArg(vm, arg);
        if (!pushed) return Outcome::failure(pushed.status());
    }

    const SQInteger argCount = SQInteger(args.size()) + 1;
    if (SQ_FAILED(sq_call(vm, argCount, SQTrue, SQFalse))) {
        const std::string detail = lastScriptErrorText(vm);
        return Outcome::failure(providerDiagnostic(
            DiagnosticCode::Failed, "script provider method '" + methodName + "' raised: " + detail, methodName));
    }

    return std::invoke(readResult, vm, methodName);
}

}  // namespace

struct ScriptProviderRegistry::Impl {
    using Entries = std::unordered_map<std::string, ProviderEntry>;
    struct ClosingVm {
        HSQUIRRELVM handle;
        ClosingVm*  previous;
    };

    Entries                                                                              entries;
    std::unordered_map<std::string, CapabilitySeam, CapabilityNameHash, std::equal_to<>> capabilities;
    std::uint64_t                                                                        lastGeneration = 0;
    ClosingVm*                                                                           closingVm      = nullptr;

    bool isClosing(HSQUIRRELVM vm) const noexcept {
        for (const auto* scope = closingVm; scope; scope = scope->previous) {
            if (scope->handle == vm) return true;
        }
        return false;
    }

    bool isLive(const ProviderEntry& entry) const noexcept {
        return entry.instance.isBound() && !isClosing(entry.instance.get().getHandle());
    }

    Result<void> retire(Entries::iterator found) {
        auto entry              = entries.extract(found);
        entry.mapped().instance = script::OwnedSquirrelObject{};
        if (!entry.mapped().unbinder) return Result<void>::success();
        return entry.mapped().unbinder({std::move(entry.key()), entry.mapped().generation});
    }
};

ScriptArg ScriptArg::fromInteger(std::int64_t value) {
    ScriptArg arg;
    arg.kind    = Kind::Integer;
    arg.integer = value;
    return arg;
}

ScriptArg ScriptArg::fromNumber(double value) {
    ScriptArg arg;
    arg.kind   = Kind::Number;
    arg.number = value;
    return arg;
}

ScriptArg ScriptArg::fromBoolean(bool value) {
    ScriptArg arg;
    arg.kind    = Kind::Boolean;
    arg.boolean = value;
    return arg;
}

ScriptArg ScriptArg::fromText(std::string value) {
    ScriptArg arg;
    arg.kind = Kind::Text;
    arg.text = std::move(value);
    return arg;
}

ScriptArg ScriptArg::fromTable(Value::Object fields) {
    ScriptArg arg;
    arg.kind  = Kind::Table;
    arg.table = std::move(fields);
    return arg;
}

ScriptProviderRegistry::ScriptProviderRegistry() : impl_(new Impl()) {}
ScriptProviderRegistry::~ScriptProviderRegistry() = default;

ScriptProviderRegistry& ScriptProviderRegistry::instance() {
    // Function-local so the registry exists before any static module registration
    // touches it. Runtime::shutdown revokes each VM before it is destroyed.
    static ScriptProviderRegistry registry;
    return registry;
}

Result<ScriptProviderHandle> ScriptProviderRegistry::publish(std::string name, const ssq::Object& instance) {
    if (name.empty()) {
        return Result<ScriptProviderHandle>::failure(
            providerDiagnostic(DiagnosticCode::InvalidArgument, "script provider name must not be empty", {}));
    }
    if (instance.isEmpty() || instance.getRaw()._type != OT_INSTANCE) {
        return Result<ScriptProviderHandle>::failure(
            providerDiagnostic(DiagnosticCode::InvalidArgument, "script provider must be a live class instance", name));
    }

    if (impl_->isClosing(instance.getHandle())) {
        return Result<ScriptProviderHandle>::failure(
            providerDiagnostic(DiagnosticCode::Failed, "script provider VM is shutting down", name));
    }

    // Superseding a capability-bound provider must also remove its adapter; leaving
    // it installed would keep routing native consumers into a dead script object.
    auto incoming = script::OwnedSquirrelObject(instance);
    auto previous = impl_->entries.find(name);
    if (previous != impl_->entries.end() && previous->second.unbinder) {
        auto retired = impl_->retire(previous);
        if (!retired) return Result<ScriptProviderHandle>::failure(retired.status());
    }

    // Re-lookup: running the unbinder above may have rehashed the map.
    if (impl_->lastGeneration == std::numeric_limits<std::uint64_t>::max()) {
        return Result<ScriptProviderHandle>::failure(
            providerDiagnostic(DiagnosticCode::Failed, "script provider generations exhausted", name));
    }
    ProviderEntry& entry = impl_->entries[name];
    entry.instance       = std::move(incoming);
    entry.capability.clear();
    entry.unbinder                 = {};
    const std::uint64_t generation = ++impl_->lastGeneration;
    entry.generation               = generation;
    return Result<ScriptProviderHandle>::success(ScriptProviderHandle{std::move(name), generation});
}

Result<void> ScriptProviderRegistry::unload(const ScriptProviderHandle& handle) {
    auto found = impl_->entries.find(handle.name);
    if (found == impl_->entries.end() || !found->second.instance.isBound() ||
        found->second.generation != handle.generation) {
        return Result<void>::failure(providerDiagnostic(
            DiagnosticCode::StaleHandle, "script provider generation is no longer published", handle.name));
    }
    return impl_->retire(found);
}

std::uint64_t ScriptProviderRegistry::generationOf(std::string_view name) const {
    auto found = impl_->entries.find(std::string(name));
    if (found == impl_->entries.end() || !impl_->isLive(found->second)) return 0;
    return found->second.generation;
}

bool ScriptProviderRegistry::contains(std::string_view name) const { return generationOf(name) != 0; }

std::size_t ScriptProviderRegistry::size() const {
    std::size_t count = 0;
    for (const auto& [key, entry] : impl_->entries) {
        (void)key;
        if (impl_->isLive(entry)) ++count;
    }
    return count;
}

std::vector<std::string> ScriptProviderRegistry::capabilities() const {
    std::vector<std::string> names;
    names.reserve(impl_->capabilities.size());
    for (const auto& [name, seam] : impl_->capabilities) {
        (void)seam;
        names.push_back(name);
    }
    std::sort(names.begin(), names.end());
    return names;
}

std::vector<ScriptProviderInfo> ScriptProviderRegistry::published() const {
    std::vector<ScriptProviderInfo> entries;
    entries.reserve(impl_->entries.size());
    for (const auto& [name, entry] : impl_->entries) {
        if (!impl_->isLive(entry)) continue;
        entries.push_back(ScriptProviderInfo{name, entry.generation, entry.capability});
    }
    std::sort(entries.begin(), entries.end(),
              [](const ScriptProviderInfo& lhs, const ScriptProviderInfo& rhs) { return lhs.name < rhs.name; });
    return entries;
}

void ScriptProviderRegistry::declareCapability(std::string capability, ScriptCapabilityBinder binder,
                                               ScriptCapabilityUnbinder unbinder) {
    const bool complete = !capability.empty() && binder && unbinder;
    EV_PARAM_CHECK(complete, "declareCapability requires a capability name, a binder and an unbinder");
    if (!complete) return;
    impl_->capabilities[std::move(capability)] = CapabilitySeam{std::move(binder), std::move(unbinder)};
}

bool ScriptProviderRegistry::hasCapabilitySeam(std::string_view capability) const {
    return impl_->capabilities.find(capability) != impl_->capabilities.end();
}

Result<void> ScriptProviderRegistry::removeCapability(std::string_view capability) {
    const auto seam = impl_->capabilities.find(capability);
    if (seam == impl_->capabilities.end()) {
        const std::string key(capability);
        return Result<void>::failure(providerDiagnostic(
            DiagnosticCode::NotFound, "capability '" + key + "' has no declared script binding seam", key));
    }
    impl_->capabilities.erase(seam);
    return Result<void>::success();
}

Result<ScriptProviderHandle> ScriptProviderRegistry::publishForCapability(std::string_view capability, std::string name,
                                                                          const ssq::Object& instance) {
    auto seam = impl_->capabilities.find(capability);
    if (seam == impl_->capabilities.end()) {
        return Result<ScriptProviderHandle>::failure(providerDiagnostic(
            DiagnosticCode::NotFound,
            "no script binding seam is declared for capability '" + std::string(capability) + "'", name));
    }

    // Copy the seam before publishing: the binder is user code and may redeclare
    // capabilities, which can rehash the map and invalidate `seam`.
    ScriptCapabilityBinder   binder   = seam->second.binder;
    ScriptCapabilityUnbinder unbinder = seam->second.unbinder;
    std::string              declaredCapability(capability);
    ScriptProviderHandle     resultHandle{name, 0};

    auto published = publish(std::move(name), instance);
    if (!published) return Result<ScriptProviderHandle>::failure(published.status());
    const ScriptProviderHandle& handle = published.value();
    resultHandle.generation            = handle.generation;
    auto rollbackCurrent               = [&]() -> Result<void> {
        auto current = impl_->entries.find(handle.name);
        if (current == impl_->entries.end() || !current->second.instance.isBound() ||
            current->second.generation != handle.generation)
            return Result<void>::success();
        return impl_->retire(current);
    };

    try {
        // Own every fallible input copy before publication, then install the
        // unbinder before running user code. Exceptions retire only this generation.
        auto pending = impl_->entries.find(handle.name);
        if (pending == impl_->entries.end() || pending->second.generation != handle.generation) {
            return Result<ScriptProviderHandle>::failure(providerDiagnostic(
                DiagnosticCode::Failed, "the published provider vanished before its binder ran", handle.name));
        }
        pending->second.capability = std::move(declaredCapability);
        pending->second.unbinder   = std::move(unbinder);

        auto bound = binder(handle);
        if (!bound) {
            auto failedStatus = bound.status();
            auto rolledBack   = rollbackCurrent();
            rolledBack.ignore("a failed bind is already reported; retire only its generation");
            return Result<ScriptProviderHandle>::failure(std::move(failedStatus));
        }

        // Re-lookup after user code; a replacement owns its own bind and must survive.
        auto entry = impl_->entries.find(handle.name);
        if (entry == impl_->entries.end() || entry->second.generation != handle.generation) {
            return Result<ScriptProviderHandle>::failure(providerDiagnostic(
                DiagnosticCode::Failed, "the capability binder replaced the provider it was binding", handle.name));
        }
        return Result<ScriptProviderHandle>::success(std::move(resultHandle));
    } catch (...) {
        auto rolledBack = rollbackCurrent();
        rolledBack.ignore("a throwing bind must retire its still-current generation before propagating");
        throw;
    }
}

void ScriptProviderRegistry::clearAll() {
    // Unpublish the entire snapshot before running reentrant callbacks.
    Impl::Entries retired;
    retired.swap(impl_->entries);
    for (auto& pair : retired) pair.second.instance = script::OwnedSquirrelObject{};
    for (auto& [name, entry] : retired) {
        if (!entry.unbinder) continue;
        auto removed = entry.unbinder({name, entry.generation});
        removed.ignore("clearAll cannot report per-adapter teardown failures");
    }
}

void ScriptProviderRegistry::clearForVm(ssq::VM& vm) noexcept {
    const HSQUIRRELVM handle = vm.getHandle();
    if (impl_->isClosing(handle)) return;
    Impl::ClosingVm scope{handle, impl_->closingVm};
    impl_->closingVm = &scope;

    // Extract one entry at a time without allocating or holding a map iterator
    // across a callback. A closing VM cannot acquire new registrations.
    for (;;) {
        auto found = std::find_if(impl_->entries.begin(), impl_->entries.end(), [handle](const auto& pair) {
            return pair.second.instance.get().getHandle() == handle;
        });
        if (found == impl_->entries.end()) break;
        try {
            auto removed = impl_->retire(found);
            removed.ignore("VM shutdown must release every provider even if adapter teardown fails");
        } catch (const std::exception& error) {
            std::fprintf(stderr, "Script provider unbinder threw during VM shutdown: %s\n", error.what());
        } catch (...) {
            std::fputs("Script provider unbinder threw during VM shutdown\n", stderr);
        }
    }
    impl_->closingVm = scope.previous;
}

Result<const ssq::Object*> ScriptProviderRegistry::resolve(const ScriptProviderHandle& handle) const {
    auto found = impl_->entries.find(handle.name);
    if (found == impl_->entries.end() || !impl_->isLive(found->second) ||
        found->second.generation != handle.generation) {
        return Result<const ssq::Object*>::failure(providerDiagnostic(
            DiagnosticCode::StaleHandle, "script provider generation is no longer published", handle.name));
    }
    const ssq::Object& instance = found->second.instance.get();
    if (!instance.getHandle()) {
        return Result<const ssq::Object*>::failure(
            providerDiagnostic(DiagnosticCode::Failed, "script provider has no live VM", handle.name));
    }
    return Result<const ssq::Object*>::success(&instance);
}

Result<void> ScriptProviderRegistry::call(const ScriptProviderHandle& handle, std::string_view method) const {
    auto instance = resolve(handle);
    if (!instance) return Result<void>::failure(instance.status());
    auto invoked = invokeProvider(*instance.value(), method, {}, ignoreResult);
    if (!invoked) return Result<void>::failure(invoked.status());
    return Result<void>::success();
}

Result<void> ScriptProviderRegistry::call(const ScriptProviderHandle& handle, std::string_view method,
                                          double dt) const {
    const ScriptArg args[]   = {ScriptArg::fromNumber(dt)};
    auto            instance = resolve(handle);
    if (!instance) return Result<void>::failure(instance.status());
    auto invoked = invokeProvider(*instance.value(), method, args, ignoreResult);
    if (!invoked) return Result<void>::failure(invoked.status());
    return Result<void>::success();
}

Result<void> ScriptProviderRegistry::call(const ScriptProviderHandle& handle, std::string_view method,
                                          std::span<const ScriptArg> args) const {
    auto instance = resolve(handle);
    if (!instance) return Result<void>::failure(instance.status());
    auto invoked = invokeProvider(*instance.value(), method, args, ignoreResult);
    if (!invoked) return Result<void>::failure(invoked.status());
    return Result<void>::success();
}

Result<double> ScriptProviderRegistry::callNumber(const ScriptProviderHandle& handle, std::string_view method,
                                                  double dt) const {
    const ScriptArg args[]   = {ScriptArg::fromNumber(dt)};
    auto            instance = resolve(handle);
    if (!instance) return Result<double>::failure(instance.status());
    return invokeProvider(*instance.value(), method, args, readNumericResult);
}

Result<double> ScriptProviderRegistry::callNumber(const ScriptProviderHandle& handle, std::string_view method,
                                                  std::span<const ScriptArg> args) const {
    auto instance = resolve(handle);
    if (!instance) return Result<double>::failure(instance.status());
    return invokeProvider(*instance.value(), method, args, readNumericResult);
}

Result<std::vector<double>> ScriptProviderRegistry::callNumbers(const ScriptProviderHandle& handle,
                                                                std::string_view            method) const {
    auto instance = resolve(handle);
    if (!instance) return Result<std::vector<double>>::failure(instance.status());
    return invokeProvider(*instance.value(), method, {}, readNumericArray);
}

Result<std::vector<double>> ScriptProviderRegistry::callNumbers(const ScriptProviderHandle& handle,
                                                                std::string_view            method,
                                                                std::span<const ScriptArg>  args) const {
    auto instance = resolve(handle);
    if (!instance) return Result<std::vector<double>>::failure(instance.status());
    return invokeProvider(*instance.value(), method, args, readNumericArray);
}

Result<Value> ScriptProviderRegistry::callValue(const ScriptProviderHandle& handle, std::string_view method,
                                                std::span<const ScriptArg> args) const {
    auto instance = resolve(handle);
    if (!instance) return Result<Value>::failure(instance.status());
    return invokeProvider(*instance.value(), method, args, readValueResult);
}

Result<Value> ScriptProviderRegistry::callValue(const ScriptProviderHandle& handle, std::string_view method) const {
    return callValue(handle, method, {});
}

}  // namespace eve
