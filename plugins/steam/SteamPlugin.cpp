#include "SteamCore.h"
#include "common/Export.h"
#include "common/Runtime.h"
#include "common/SquirrelBinding.h"
#include "common/SquirrelOwnership.h"

#include <chrono>
#include <limits>
#include <stdexcept>

namespace eve::steam {
namespace {
// These are VM-owned wrappers, never domain state. Their constructors are not
// exposed to scripts, and every use resolves both owner lifetime and VM epoch.
struct Proxy {
    std::weak_ptr<Core> core;
    PlatformPluginVm    epoch;
};
struct OperationToken {
    std::weak_ptr<Core> core;
    PlatformPluginVm    epoch;
    Operation           operation;
};
struct OverlayToken {
    Subscription subscription;
};

template <class Function>
auto resolve(const Proxy& proxy, Function&& function) {
    using R   = decltype(function(std::declval<Core&>()));
    auto core = proxy.core.lock();
    if (!core)
        return R::failure(
            diagnostic(DiagnosticCode::StaleHandle, "steam.session_stale", "Steam session no longer exists"));
    auto checked = core->check(proxy.epoch);
    if (!checked.ok()) return R::failure(checked.status());
    return function(*core);
}
ssq::Table projectValue(HSQUIRRELVM vm, Result<Value> result) {
    return script::projectResult(vm, std::move(result), [](Value value) { return value; });
}
ssq::Table projectOperationStatus(HSQUIRRELVM vm, Result<OperationSnapshot> result) {
    return script::projectResult(vm, std::move(result), [vm](OperationSnapshot snapshot) -> ssq::Object {
        ssq::Table value(vm);
        value.set("phase", std::string(phaseName(snapshot.phase)));
        value.set("batch", std::to_string(snapshot.batch));
        value.set("reason", snapshot.reason);
        value.set("remoteEffectMayOccur", snapshot.remoteEffectMayOccur);
        if (snapshot.terminalStatus) {
            if (snapshot.terminalStatus->isSuccess())
                value.set("result",
                          script::projectStatusResult(vm, *snapshot.terminalStatus,
                                                      Value::object({{"batch", std::to_string(snapshot.batch)},
                                                                     {"confirmation", "steam.user_stats_stored"}})));
            else
                value.set("result", script::projectStatusResult(vm, *snapshot.terminalStatus));
        } else
            value.set("result", ssq::Object(vm));
        return value;
    });
}
ssq::Table projectObject(HSQUIRRELVM vm, Result<ssq::Object> result) {
    return script::projectResult(vm, std::move(result), [](ssq::Object value) { return value; });
}
ssq::Table projectOperation(HSQUIRRELVM vm, const Proxy& proxy, Result<Operation> result) {
    if (!result.ok()) return script::projectStatusResult(vm, result.status());
    auto object = script::makeOwnedSquirrelInstance(
        vm, std::make_unique<OperationToken>(OperationToken{proxy.core, proxy.epoch, result.value()}));
    return projectObject(vm, std::move(object));
}
Result<Operation> operationFor(const Proxy& proxy, const OperationToken* token) {
    if (!token)
        return Result<Operation>::failure(
            diagnostic(DiagnosticCode::InvalidArgument, "steam.operation_invalid", "Expected an operation token"));
    if (proxy.epoch != token->epoch || proxy.core.lock() != token->core.lock())
        return Result<Operation>::failure(diagnostic(DiagnosticCode::StaleHandle, "steam.operation_foreign",
                                                     "Operation belongs to a different VM or session"));
    return Result<Operation>::success(token->operation);
}
// Bind only at attach, so each closure belongs to its current VM. The Core does
// not retain Runtime/VM pointers. Only explicit subscriptions root a function;
// detach clears them even if their script tokens remain reachable.
void bindSteam(Runtime& runtime, const std::shared_ptr<Core>& core, PlatformPluginVm epoch) {
    const auto vm  = runtime.handle();
    auto       eve = runtime.table("eve");
    for (const auto* name : {"Steam", "_SteamOperation", "_SteamOverlaySubscription", "_SteamSessionProxy"}) {
        auto stack = runtime.guard();
        sq_pushobject(vm, eve.getRaw());
        sq_pushstring(vm, name, -1);
        if (SQ_SUCCEEDED(sq_rawget(vm, -2)))
            throw std::runtime_error("Steam script slot already belongs to another integration");
        sq_reseterror(vm);
    }
    eve.addClass("_SteamOperation",
                 []() -> OperationToken* { throw std::runtime_error("Use a Steam write operation"); });
    auto subscription = eve.addClass("_SteamOverlaySubscription",
                                     []() -> OverlayToken* { throw std::runtime_error("Use subscribeOverlay"); });
    subscription.addFunc("dispose", [vm](OverlayToken* self) {
        self->subscription.dispose();
        return script::projectResult(vm, Result<void>::success());
    });
    auto proxy = eve.addClass("_SteamSessionProxy", []() -> Proxy* { throw std::runtime_error("Use eve.Steam()"); });
    proxy.addFunc("state", [vm](Proxy* self) {
        return projectValue(vm, resolve(*self, [](Core& service) { return Result<Value>::success(service.state()); }));
    });
    proxy.addFunc("user", [vm](Proxy* self) {
        return projectValue(vm, resolve(*self, [&](Core& service) { return service.user(self->epoch); }));
    });
    proxy.addFunc("achievement", [vm](Proxy* self, const std::string& id) {
        return projectValue(vm, resolve(*self, [&](Core& service) { return service.achievement(self->epoch, id); }));
    });
    proxy.addFunc("unlockAchievement", [vm](Proxy* self, const std::string& id) {
        return projectOperation(vm, *self, resolve(*self, [&](Core& service) {
                                    return service.enqueue(self->epoch, {Write::Kind::Achievement, id});
                                }));
    });
    proxy.addFunc("setIntStat", [vm](Proxy* self, const std::string& id, std::int64_t value) {
        if (value < std::numeric_limits<std::int32_t>::min() || value > std::numeric_limits<std::int32_t>::max())
            return script::projectStatusResult(
                vm, Status::failure(diagnostic(DiagnosticCode::InvalidArgument, "steam.integer_out_of_range",
                                               "Steam integer stats require signed int32")));
        return projectOperation(vm, *self, resolve(*self, [&](Core& service) {
                                    return service.enqueue(
                                        self->epoch, {Write::Kind::Integer, id, static_cast<std::int32_t>(value)});
                                }));
    });
    proxy.addFunc("setFloatStat", [vm](Proxy* self, const std::string& id, float value) {
        return projectOperation(vm, *self, resolve(*self, [&](Core& service) {
                                    return service.enqueue(self->epoch, {Write::Kind::Float, id, 0, value});
                                }));
    });
    proxy.addFunc("operationStatus", [vm](Proxy* self, OperationToken* token) {
        auto operation = operationFor(*self, token);
        if (!operation.ok()) return script::projectStatusResult(vm, operation.status());
        return projectOperationStatus(
            vm, resolve(*self, [&](Core& service) { return service.operationStatus(self->epoch, operation.value()); }));
    });
    proxy.addFunc("cancelOperation", [vm](Proxy* self, OperationToken* token) {
        auto operation = operationFor(*self, token);
        if (!operation.ok()) return script::projectStatusResult(vm, operation.status());
        return script::projectResult(
            vm, resolve(*self, [&](Core& service) { return service.cancel(self->epoch, operation.value()); }));
    });
    proxy.addFunc("releaseOperation", [vm](Proxy* self, OperationToken* token) {
        auto operation = operationFor(*self, token);
        if (!operation.ok()) return script::projectStatusResult(vm, operation.status());
        return script::projectResult(
            vm, resolve(*self, [&](Core& service) { return service.release(self->epoch, operation.value()); }));
    });
    proxy.addFunc("openOverlay", [vm](Proxy* self, const std::string& page) {
        return script::projectResult(
            vm, resolve(*self, [&](Core& service) { return service.openOverlay(self->epoch, page); }));
    });
    proxy.addFunc("subscribeOverlay", [vm](Proxy* self, ssq::Function listener) {
        auto result = resolve(*self, [&](Core& service) {
            return service.subscribeOverlay(self->epoch, [listener](bool active) {
                if (SQ_FAILED(script::callFunction(listener.getHandle(), listener.getRaw(), script::rootTable, active)))
                    throw std::runtime_error("Steam overlay listener failed");
            });
        });
        if (!result.ok()) return script::projectStatusResult(vm, result.status());
        auto object = script::makeOwnedSquirrelInstance(
            vm, std::make_unique<OverlayToken>(OverlayToken{std::move(result).takeValue()}));
        return projectObject(vm, std::move(object));
    });
    const std::weak_ptr<Core> weak = core;
    eve.addFunc("Steam", [vm, weak, epoch]() {
        Proxy proxy{weak, epoch};
        auto  valid = resolve(proxy, [&](Core&) { return Result<void>::success(); });
        if (!valid.ok()) return script::projectStatusResult(vm, valid.status());
        return projectObject(vm, script::makeOwnedSquirrelInstance(vm, std::make_unique<Proxy>(proxy)));
    });
}
class SteamSession final : public IPlatformPluginSession {
public:
    SteamSession()
        : core_(std::make_shared<Core>(makeSdkBackend(), []() {
              return MonotonicTimestamp(std::chrono::duration_cast<std::chrono::nanoseconds>(
                                            std::chrono::steady_clock::now().time_since_epoch())
                                            .count());
          })) {}
    Result<PlatformPluginStartup> start(const Value& config, PlatformPluginLaunch launch) override {
        return core_->start(config, launch);
    }
    Result<void> attach(Runtime& runtime, PlatformPluginVm epoch) override {
        auto result = core_->attach(epoch);
        if (!result.ok()) return result;
        try {
            bindSteam(runtime, core_, epoch);
            return Result<void>::success();
        } catch (const std::exception& error) {
            auto rollback = core_->detach(epoch);
            rollback.ignore("attach failed; detach is idempotent and releases all callback roots");
            return Result<void>::failure(diagnostic(DiagnosticCode::Failed, "steam.binding_failed", error.what()));
        }
    }
    Result<void> pump() override { return core_->pump(); }
    Result<void> beginStop() override { return core_->beginStop(); }
    Result<void> detach(PlatformPluginVm epoch) override { return core_->detach(epoch); }
    Result<void> shutdown() override { return core_->shutdown(); }

private:
    std::shared_ptr<Core> core_;
};
}  // namespace
}  // namespace eve::steam

/** @brief Register no modules or SDK side effects; VM-local bindings are created only during host attach. */
EVE_PLUGIN_EXPORT int eve_plugin_init(void) { return 0; }
/** @brief Transfer the owned session to the host; its process-resident library outlives shutdown/destruction. */
EVE_PLUGIN_EXPORT eve::IPlatformPluginSession* eve_platform_plugin_v1(void) { return new eve::steam::SteamSession(); }
