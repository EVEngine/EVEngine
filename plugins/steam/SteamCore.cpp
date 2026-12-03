// eve-hot-path
#include "SteamCore.h"
#include "common/Assert.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <set>
#include <stdexcept>
#include <vector>

namespace eve::steam {
Diagnostic diagnostic(DiagnosticCode code, std::string reason, std::string message) {
    return Diagnostic::error(code, std::move(message), {}, {{"reason", std::move(reason)}}, "steam");
}
Result<Configuration> decodeConfiguration(const Value& input) {
    using R        = Result<Configuration>;
    const auto bad = [] {
        return R::failure(diagnostic(DiagnosticCode::InvalidArgument, "steam.config_invalid",
                                     "Expected Steam config v1 with appId, mode, restart and availability"));
    };
    if (!input.isObject()) return bad();
    for (const auto& [key, value] : *input.getIf<Value::Object>()) {
        (void)value;
        if (key != "schema" && key != "version" && key != "appId" && key != "mode" && key != "restart" &&
            key != "availability")
            return bad();
    }
    const auto* schema       = input.find("schema");
    const auto* version      = input.find("version");
    const auto* id           = input.find("appId");
    const auto* mode         = input.find("mode");
    const auto* restart      = input.find("restart");
    const auto* availability = input.find("availability");
    if (!schema || !schema->isString() || schema->asString() != "eve.steam.config" || !version || !version->isInt64() ||
        version->asInt() != 1 || !id || !id->isInt64() || id->asInt() < 1 ||
        id->asInt() > std::numeric_limits<std::uint32_t>::max() || !mode || !mode->isString() ||
        (mode->asString() != "development" && mode->asString() != "release") || !restart || !restart->isString() ||
        (restart->asString() != "never" && restart->asString() != "if-needed") || !availability ||
        !availability->isString() || (availability->asString() != "optional" && availability->asString() != "required"))
        return bad();
    const bool development = mode->asString() == "development";
    if (development && restart->asString() != "never") return bad();
    return R::success({static_cast<std::uint32_t>(id->asInt()), development, restart->asString() == "if-needed"});
}
namespace {
Result<void> rejected(std::string reason, std::string message,
                      DiagnosticCode code = DiagnosticCode::PreconditionViolation) {
    return Result<void>::failure(diagnostic(code, std::move(reason), std::move(message)));
}
bool validName(const std::string& name) {
    return !name.empty() && name.size() <= 128 && std::all_of(name.begin(), name.end(), [](unsigned char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '.' ||
               c == '-';
    });
}
bool terminal(Phase phase) { return phase != Phase::Queued && phase != Phase::Submitted; }
}  // namespace
std::string_view phaseName(Phase phase) noexcept {
    switch (phase) {
        case Phase::Queued: return "queued";
        case Phase::Submitted: return "submitted";
        case Phase::Succeeded: return "succeeded";
        case Phase::Failed: return "failed";
        case Phase::Cancelled: return "cancelled";
        case Phase::OutcomeUnknown: return "outcome-unknown";
    }
    return "failed";
}
struct Core::State {
    struct Slot {
        std::uint32_t      generation = 0;
        bool               occupied   = false;
        PlatformPluginVm   epoch;
        Write              write{Write::Kind::Achievement, {}};
        Phase              phase = Phase::Queued;
        std::uint64_t      batch = 0;
        MonotonicTimestamp admitted;
        std::string        reason;
    };
    struct Listener {
        PlatformPluginVm                         epoch;
        std::optional<std::function<void(bool)>> callable;
    };
    std::unique_ptr<Backend>               backend;
    Now                                    now;
    std::array<Slot, 128>                  slots;
    std::vector<Operation>                 batch;
    std::vector<std::shared_ptr<Listener>> listeners;
    Observer<bool>                         overlay;
    std::set<PlatformPluginVm>             epochs;
    std::string                            reason           = "steam.not_started";
    std::uint64_t                          batchSerial      = 0;
    std::uint64_t                          overlayCoalesced = 0;
    std::optional<MonotonicTimestamp>      previousTime;
    Result<MonotonicTimestamp>             sampleTime() {
        const auto time = now();
        if (time.nanoseconds() < 0 || (previousTime && time < *previousTime))
            return Result<MonotonicTimestamp>::failure(diagnostic(
                DiagnosticCode::InvalidArgument, "steam.clock_regressed", "Injected monotonic time moved backwards"));
        previousTime = time;
        return Result<MonotonicTimestamp>::success(time);
    }
    bool         started = false, ready = false, stopping = false, closed = false, poisoned = false, pumping = false;
    bool         awaiting = false, batchTimedOut = false;
    Result<void> usable(PlatformPluginVm epoch, bool writing = false, bool stats = false) const {
        if (!epochs.contains(epoch))
            return rejected("steam.vm_stale", "Steam proxy VM has detached", DiagnosticCode::StaleHandle);
        if (closed) return rejected("steam.session_closed", "Steam session is closed");
        if (writing && stopping) return rejected("steam.shutting_down", "Steam no longer accepts new operations");
        if (!ready) return rejected(reason, "Steam is unavailable");
        if (poisoned && stats)
            return rejected("steam.cache_invalid_restart_required", "Stats cache attribution requires process restart");
        if (batchTimedOut && stats)
            return rejected("steam.previous_batch_unconfirmed",
                            "Await the previous batch acknowledgement before accepting more stats");
        return Result<void>::success();
    }
    Result<std::reference_wrapper<Slot>> resolve(PlatformPluginVm epoch, Operation handle) {
        if (!epochs.contains(epoch) || !handle.isValid() || handle.index() >= slots.size())
            return Result<std::reference_wrapper<Slot>>::failure(
                diagnostic(DiagnosticCode::StaleHandle, "steam.operation_stale", "Unknown operation or VM"));
        auto& slot = slots[handle.index()];
        if (!slot.occupied || slot.generation != handle.generation() || slot.epoch != epoch)
            return Result<std::reference_wrapper<Slot>>::failure(
                diagnostic(DiagnosticCode::StaleHandle, "steam.operation_stale", "Released or foreign operation"));
        return Result<std::reference_wrapper<Slot>>::success(std::ref(slot));
    }
    void failQueued(const std::string& failure) {
        for (auto& slot : slots)
            if (slot.occupied && slot.phase == Phase::Queued) {
                slot.phase  = Phase::Failed;
                slot.reason = failure;
            }
    }
    void finishBatch(Phase phase, const std::string& failure) {
        for (const auto handle : batch) {
            auto& slot = slots[handle.index()];
            if (slot.occupied && slot.generation == handle.generation() && slot.phase == Phase::Submitted) {
                slot.phase  = phase;
                slot.reason = failure;
            }
        }
    }
};
Core::Core(std::unique_ptr<Backend> backend, Now now) : state_(std::make_unique<State>()) {
    EV_PARAM_CHECK((static_cast<bool>(backend) && static_cast<bool>(now)),
                   "Steam Core requires an owned backend and an injected monotonic clock");
    if (!backend || !now) throw std::invalid_argument("Steam Core requires backend and clock");
    state_->backend = std::move(backend);
    state_->now     = std::move(now);
}
Core::~Core() {
    for (auto& listener : state_->listeners) listener->callable.reset();
    state_->backend->shutdown();
}
Result<PlatformPluginStartup> Core::start(const Value& config, PlatformPluginLaunch launch) {
    using R = Result<PlatformPluginStartup>;
    if (state_->started)
        return R::failure(diagnostic(DiagnosticCode::Conflict, "steam.already_started", "Steam session starts once"));
    auto decoded = decodeConfiguration(config);
    if (!decoded.ok()) return R::failure(decoded.status());
    state_->started = true;
    auto result     = state_->backend->start(decoded.value(), launch);
    if (!result.ok()) return result;
    state_->ready = result.value() == PlatformPluginStartup::Ready;
    state_->reason =
        state_->ready ? "steam.ready"
                      : (launch == PlatformPluginLaunch::Acceptance ? "steam.acceptance_offline" : "steam.unavailable");
    if (!result.status().diagnostics().empty()) {
        for (const auto& detail : result.status().diagnostics().front().details())
            if (detail.first == "reason") state_->reason = detail.second;
    }
    return result;
}
Result<void> Core::check(PlatformPluginVm epoch) const {
    if (!state_->epochs.contains(epoch))
        return rejected("steam.vm_stale", "VM epoch has detached", DiagnosticCode::StaleHandle);
    if (state_->closed) return rejected("steam.session_closed", "Steam session closed");
    return Result<void>::success();
}
Result<void> Core::attach(PlatformPluginVm epoch) {
    if (!state_->started || state_->closed || state_->stopping || !epoch.isValid() || state_->epochs.contains(epoch))
        return rejected("steam.attach_invalid", "Invalid VM attachment");
    state_->epochs.insert(epoch);
    return Result<void>::success();
}
Result<void> Core::detach(PlatformPluginVm epoch) {
    for (auto& listener : state_->listeners)
        if (listener->epoch == epoch) listener->callable.reset();
    std::erase_if(state_->listeners, [&](const auto& listener) { return listener->epoch == epoch; });
    for (auto& slot : state_->slots)
        if (slot.occupied && slot.epoch == epoch) slot.occupied = false;
    state_->epochs.erase(epoch);
    return Result<void>::success();
}
Result<void> Core::beginStop() {
    state_->stopping = true;
    for (auto& slot : state_->slots)
        if (slot.occupied && !terminal(slot.phase)) {
            slot.phase  = Phase::Cancelled;
            slot.reason = "steam.shutdown_local_cancelled";
        }
    return Result<void>::success();
}
Result<void> Core::shutdown() {
    if (!state_->epochs.empty())
        return rejected("steam.vm_attached", "Detach every VM before Steam shutdown", DiagnosticCode::Conflict);
    state_->backend->shutdown();
    state_->closed = true;
    state_->ready  = false;
    state_->reason = "steam.closed";
    return Result<void>::success();
}
Value Core::state() const {
    return Value::object(
        {{"schema", "eve.steam.state"},
         {"version", 1},
         {"ready", state_->ready && !state_->closed},
         {"stopping", state_->stopping},
         {"reason", state_->reason},
         {"statsReady", state_->ready && !state_->poisoned && !state_->batchTimedOut},
         {"statsReason", state_->batchTimedOut ? "steam.previous_batch_unconfirmed" : state_->reason},
         {"sdkVersion", "1.65"},
         {"overlayCoalesced", std::to_string(state_->overlayCoalesced)},
         {"activeOperations", static_cast<std::int64_t>(std::count_if(state_->slots.begin(), state_->slots.end(),
                                                                      [](const auto& s) { return s.occupied; }))}});
}
Result<Value> Core::user(PlatformPluginVm epoch) {
    auto valid = state_->usable(epoch);
    if (!valid.ok()) return Result<Value>::failure(valid.status());
    return state_->backend->user();
}
Result<Value> Core::achievement(PlatformPluginVm epoch, const std::string& name) {
    auto valid = state_->usable(epoch, false, true);
    if (!valid.ok()) return Result<Value>::failure(valid.status());
    if (!validName(name))
        return Result<Value>::failure(
            diagnostic(DiagnosticCode::InvalidArgument, "steam.name_invalid", "Invalid achievement identifier"));
    return state_->backend->achievement(name);
}
Result<Operation> Core::enqueue(PlatformPluginVm epoch, Write write) {
    using R    = Result<Operation>;
    auto valid = state_->usable(epoch, true, true);
    if (!valid.ok()) return R::failure(valid.status());
    if ((write.kind != Write::Kind::Achievement && write.kind != Write::Kind::Integer &&
         write.kind != Write::Kind::Float) ||
        !validName(write.name) || (write.kind == Write::Kind::Float && !std::isfinite(write.floating)))
        return R::failure(
            diagnostic(DiagnosticCode::InvalidArgument, "steam.write_invalid", "Invalid stat name or nonfinite value"));
    auto checked = state_->backend->validate(write);
    if (!checked.ok()) return R::failure(checked.status());
    for (std::size_t index = 0; index < state_->slots.size(); ++index) {
        auto& slot = state_->slots[index];
        if (slot.occupied || slot.generation == std::numeric_limits<std::uint32_t>::max()) continue;
        auto admitted = state_->sampleTime();
        if (!admitted.ok()) return R::failure(admitted.status());
        ++slot.generation;
        slot.occupied = true;
        slot.epoch    = epoch;
        slot.write    = std::move(write);
        slot.phase    = Phase::Queued;
        slot.batch    = 0;
        slot.reason.clear();
        slot.admitted = admitted.value();
        return R::success(Operation(static_cast<std::uint32_t>(index), slot.generation));
    }
    return R::failure(diagnostic(DiagnosticCode::Conflict, "steam.resource_exhausted",
                                 "Release completed operations; 128 slots are retained until release or detach"));
}
Result<OperationSnapshot> Core::operationStatus(PlatformPluginVm epoch, Operation operation) const {
    auto found = state_->resolve(epoch, operation);
    if (!found.ok()) return Result<OperationSnapshot>::failure(found.status());
    const auto&           slot = found.value().get();
    std::optional<Status> outcome;
    if (slot.phase == Phase::Succeeded)
        outcome = Status::success();
    else if (terminal(slot.phase))
        outcome = Status::failure(
            diagnostic(slot.phase == Phase::Cancelled ? DiagnosticCode::Cancelled : DiagnosticCode::Failed, slot.reason,
                       slot.phase == Phase::OutcomeUnknown ? "Remote effect is unknown; no automatic retry"
                                                           : "Steam operation did not complete successfully"));
    return Result<OperationSnapshot>::success(
        {slot.phase, slot.batch, slot.reason,
         slot.phase == Phase::OutcomeUnknown || (slot.phase == Phase::Cancelled && slot.batch != 0),
         std::move(outcome)});
}
Result<void> Core::cancel(PlatformPluginVm epoch, Operation operation) {
    auto found = state_->resolve(epoch, operation);
    if (!found.ok()) return Result<void>::failure(found.status());
    auto& slot = found.value().get();
    if (!terminal(slot.phase)) {
        slot.phase  = Phase::Cancelled;
        slot.reason = "steam.cancelled_local_only";
    }
    return Result<void>::success();
}
Result<void> Core::release(PlatformPluginVm epoch, Operation operation) {
    auto found = state_->resolve(epoch, operation);
    if (!found.ok()) return Result<void>::failure(found.status());
    auto& slot = found.value().get();
    if (!terminal(slot.phase))
        return rejected("steam.operation_pending", "Cancel or await the operation before releasing",
                        DiagnosticCode::Conflict);
    slot.occupied = false;
    return Result<void>::success();
}
Result<void> Core::openOverlay(PlatformPluginVm epoch, const std::string& page) {
    auto valid = state_->usable(epoch, true);
    if (!valid.ok()) return valid;
    return state_->backend->openOverlay(page);
}
Result<Subscription> Core::subscribeOverlay(PlatformPluginVm epoch, std::function<void(bool)> callback) {
    auto valid = check(epoch);
    if (!valid.ok()) return Result<Subscription>::failure(valid.status());
    std::erase_if(state_->listeners, [](const auto& listener) { return !listener->callable; });
    if (state_->stopping || !callback || state_->listeners.size() >= 128)
        return Result<Subscription>::failure(diagnostic(DiagnosticCode::Conflict, "steam.subscription_unavailable",
                                                        "Steam is stopping or its 128 listener slots are full"));
    auto listener = std::make_shared<State::Listener>(State::Listener{epoch, std::move(callback)});
    state_->listeners.push_back(listener);
    const std::weak_ptr<State::Listener> weak = listener;
    auto token = std::make_shared<Subscription>(state_->overlay.subscribe([weak](const bool& active) {
        if (auto locked = weak.lock(); locked && locked->callable) {
            auto fn = *locked->callable;
            fn(active);
        }
    }));
    return Result<Subscription>::success(Subscription([weak, token]() noexcept {
        token->dispose();
        if (auto locked = weak.lock()) locked->callable.reset();
    }));
}
Result<void> Core::pump() {
    if (state_->pumping || state_->stopping || state_->closed)
        return rejected("steam.pump_reentry", "Cannot pump a transitioning Steam session", DiagnosticCode::Conflict);
    if (!state_->ready) return Result<void>::success();
    state_->pumping = true;
    struct Guard {
        bool& flag;
        ~Guard() { flag = false; }
    } guard{state_->pumping};
    const auto signals = state_->backend->pump();
    if (signals.disconnected) {
        state_->poisoned = true;
        state_->reason   = "steam.disconnected_restart_required";
        state_->failQueued(state_->reason);
        state_->finishBatch(Phase::OutcomeUnknown, state_->reason);
    }
    if (signals.stored && state_->awaiting) {
        if (*signals.stored == Signals::Stored::Success)
            state_->finishBatch(Phase::Succeeded, {});
        else {
            state_->poisoned = true;
            state_->reason   = "steam.store_failed_restart_required";
            state_->finishBatch(Phase::Failed, state_->reason);
            state_->failQueued(state_->reason);
        }
        state_->awaiting = false;
        state_->batch.clear();
        state_->batchTimedOut = false;
    }
    auto sampled = state_->sampleTime();
    if (!sampled.ok()) return Result<void>::failure(sampled.status());
    const auto now = sampled.value();
    for (auto& slot : state_->slots)
        if (slot.occupied && !terminal(slot.phase) &&
            now.nanoseconds() - slot.admitted.nanoseconds() >= 30000000000LL) {
            if (slot.phase == Phase::Submitted) {
                slot.phase            = Phase::OutcomeUnknown;
                slot.reason           = "steam.timeout_outcome_unknown";
                state_->batchTimedOut = true;
            } else {
                slot.phase  = Phase::Failed;
                slot.reason = "steam.timeout_before_submission";
            }
        }
    if (state_->batchTimedOut) state_->failQueued("steam.previous_batch_unconfirmed");
    state_->overlayCoalesced +=
        std::min(signals.overlayCoalesced, std::numeric_limits<std::uint64_t>::max() - state_->overlayCoalesced);
    if (signals.overlay) {
        const auto failures = state_->overlay.notifyChecked([]() noexcept {}, *signals.overlay);
        if (failures)
            return rejected("steam.overlay_listener_failed", "An overlay listener threw",
                            DiagnosticCode::CallbackFailure);
    }
    if (state_->awaiting || state_->poisoned || state_->stopping) return Result<void>::success();
    state_->batch.clear();
    for (std::size_t i = 0; i < state_->slots.size(); ++i) {
        auto& slot = state_->slots[i];
        if (slot.occupied && slot.phase == Phase::Queued)
            state_->batch.push_back(Operation(static_cast<std::uint32_t>(i), slot.generation));
    }
    if (state_->batch.empty()) return Result<void>::success();
    for (const auto op : state_->batch) {
        auto checked = state_->backend->validate(state_->slots[op.index()].write);
        if (!checked.ok()) {
            state_->failQueued("steam.batch_validation_failed");
            state_->batch.clear();
            return Result<void>::success();
        }
    }
    if (state_->batchSerial == std::numeric_limits<std::uint64_t>::max()) {
        state_->poisoned = true;
        state_->reason   = "steam.batch_identity_exhausted";
        state_->failQueued(state_->reason);
        return Result<void>::success();
    }
    ++state_->batchSerial;
    for (const auto op : state_->batch) {
        auto& slot    = state_->slots[op.index()];
        auto  applied = state_->backend->apply(slot.write);
        if (!applied.ok()) {
            state_->poisoned = true;
            state_->reason   = "steam.cache_invalid_restart_required";
            state_->failQueued(state_->reason);
            state_->batch.clear();
            return Result<void>::success();
        }
        slot.batch = state_->batchSerial;
    }
    auto stored = state_->backend->store();
    if (!stored.ok()) {
        state_->poisoned = true;
        state_->reason   = "steam.store_rejected_restart_required";
        state_->failQueued(state_->reason);
        state_->batch.clear();
        return Result<void>::success();
    }
    for (const auto op : state_->batch) state_->slots[op.index()].phase = Phase::Submitted;
    state_->awaiting = true;
    return Result<void>::success();
}
}  // namespace eve::steam
