// eve-hot-path
#include "cmdline/PlatformPluginRuntime.h"


#include <algorithm>
#include <array>
#include <cstdio>
#include <exception>
#include <limits>
#include <set>

namespace eve::cmd::plugin {
namespace {
enum class ProcessState { Idle, Active, RestartRequired };
ProcessState  processState     = ProcessState::Idle;
std::uint32_t nextVmGeneration = 0;

Diagnostic error(DiagnosticCode code, const std::string& message) {
    return Diagnostic::error(code, message, {}, {}, "plugins.lifecycle");
}
Result<void> rejected(const std::string& message) {
    return Result<void>::failure(error(DiagnosticCode::Conflict, message));
}
struct Invocation {
    bool& active;
    explicit Invocation(bool& value) : active(value) { active = true; }
    ~Invocation() { active = false; }
};
template <class F>
Result<void> guarded(F&& invoke) {
    try {
        return invoke();
    } catch (const std::exception& exception) {
        return Result<void>::failure(error(DiagnosticCode::CallbackFailure, exception.what()));
    } catch (...) {
        return Result<void>::failure(error(DiagnosticCode::CallbackFailure, "Platform lifecycle callback threw"));
    }
}
void collect(Result<void> result, std::vector<Diagnostic>& diagnostics) {
    if (!result.ok()) {
        const auto& source = result.status().diagnostics();
        diagnostics.insert(diagnostics.end(), source.begin(), source.end());
        if (source.empty())
            diagnostics.push_back(error(DiagnosticCode::Failed, "Platform callback failed without a diagnostic"));
    }
}
Result<void> completion(std::vector<Diagnostic> diagnostics) {
    if (diagnostics.empty()) return Result<void>::success();
    return Result<void>::failure(Status(StatusCode::Failed, std::move(diagnostics)));
}
}  // namespace
struct PlatformPluginRuntime::State {
    struct Participant {
        PlatformPluginParticipant input;
        PlatformPluginStartup     startup = PlatformPluginStartup::Unavailable;
        std::vector<Diagnostic>   diagnostics;
        bool                      started = false;
    };
    std::vector<Participant>         participants;
    std::array<PlatformPluginVm, 16> attachments{};
    bool                             processOwner = false;
    bool                             invoking     = false;
    bool                             stopping     = false;
    bool                             stopped      = false;
    bool                             restart      = false;
};
PlatformPluginRuntime::PlatformPluginRuntime(std::unique_ptr<State> state) : state_(std::move(state)) {}
PlatformPluginRuntime::~PlatformPluginRuntime() {
    // The host's attachment scope normally performs this before VM destruction.
    // Emergency cleanup has no user callbacks and never commits remote writes.
    if (!state_) return;
    for (const auto epoch : state_->attachments) {
        if (epoch.isValid()) {
            auto result = detach(epoch);
            if (!result.ok())
                std::fprintf(stderr, "platform emergency detach: %s\n", result.status().describe().c_str());
        }
    }
    auto result = shutdown();
    if (!result.ok()) std::fprintf(stderr, "platform emergency shutdown: %s\n", result.status().describe().c_str());
    if (state_->processOwner) processState = ProcessState::RestartRequired;
}
Result<std::unique_ptr<PlatformPluginRuntime>> PlatformPluginRuntime::start(
    std::vector<PlatformPluginParticipant> participants, PlatformPluginLaunch launch) {
    using Outcome = Result<std::unique_ptr<PlatformPluginRuntime>>;
    if (participants.size() > 128)
        return Outcome::failure(error(DiagnosticCode::InvalidArgument, "Too many platform sessions"));
    if (!participants.empty() && processState != ProcessState::Idle)
        return Outcome::failure(error(DiagnosticCode::Conflict, "Another platform process session is already active"));
    std::set<std::string> names;
    for (const auto& input : participants) {
        if (input.id.empty() || !input.session || !names.insert(input.id).second)
            return Outcome::failure(
                error(DiagnosticCode::InvalidArgument, "Invalid or duplicate platform participant"));
    }
    auto state = std::make_unique<State>();
    state->participants.reserve(participants.size());
    for (auto& input : participants)
        state->participants.push_back({std::move(input), PlatformPluginStartup::Unavailable, {}, false});
    auto host = std::unique_ptr<PlatformPluginRuntime>(new PlatformPluginRuntime(std::move(state)));
    if (!host->state_->participants.empty()) {
        processState               = ProcessState::Active;
        host->state_->processOwner = true;
    }
    std::vector<Diagnostic> diagnostics;
    for (auto& participant : host->state_->participants) {
        participant.started = true;  // Failed starts also receive stop/shutdown for partial resources.
        auto result         = [&]() -> Result<PlatformPluginStartup> {
            Invocation invocation(host->state_->invoking);
            try {
                return participant.input.session->start(participant.input.configuration, launch);
            } catch (const std::exception& exception) {
                return Result<PlatformPluginStartup>::failure(error(DiagnosticCode::CallbackFailure, exception.what()));
            } catch (...) {
                return Result<PlatformPluginStartup>::failure(
                    error(DiagnosticCode::CallbackFailure, "Platform start threw"));
            }
        }();
        if (!result.ok()) {
            diagnostics = result.status().diagnostics();
            if (diagnostics.empty()) diagnostics.push_back(error(DiagnosticCode::Failed, "Platform start failed"));
            break;
        }
        participant.startup = result.value();
        if (participant.startup != PlatformPluginStartup::Ready &&
            participant.startup != PlatformPluginStartup::Unavailable &&
            participant.startup != PlatformPluginStartup::RestartRequested) {
            diagnostics.push_back(error(DiagnosticCode::TypeMismatch, "Invalid platform startup outcome"));
            break;
        }
        participant.diagnostics = result.status().diagnostics();
        if (participant.startup == PlatformPluginStartup::Unavailable &&
            participant.input.availability == RuntimePlugin::Availability::Required) {
            diagnostics = participant.diagnostics;
            diagnostics.push_back(error(DiagnosticCode::PreconditionViolation,
                                        "Required platform service is unavailable: " + participant.input.id));
            break;
        }
        if (participant.startup == PlatformPluginStartup::RestartRequested) {
            if (launch == PlatformPluginLaunch::Acceptance)
                diagnostics.push_back(
                    error(DiagnosticCode::PreconditionViolation, "Acceptance forbids platform restart requests"));
            else
                host->state_->restart = true;
            break;
        }
    }
    if (!diagnostics.empty() || host->state_->restart) {
        collect(host->shutdown(), diagnostics);
        if (!diagnostics.empty()) return Outcome::failure(Status(StatusCode::Failed, std::move(diagnostics)));
    }
    return Outcome::success(std::move(host));
}
Result<PlatformPluginVm> PlatformPluginRuntime::attach(Runtime& runtime) {
    using Outcome = Result<PlatformPluginVm>;
    if (state_->invoking || state_->stopping || state_->stopped)
        return Outcome::failure(error(DiagnosticCode::Conflict, "Cannot attach during a platform transition"));
    const auto slot = std::find_if(state_->attachments.begin(), state_->attachments.end(),
                                   [](auto epoch) { return epoch.isInvalid(); });
    if (slot == state_->attachments.end() || nextVmGeneration == std::numeric_limits<std::uint32_t>::max())
        return Outcome::failure(error(DiagnosticCode::Conflict, "Platform VM attachment capacity exhausted"));
    const auto epoch =
        PlatformPluginVm(static_cast<std::uint32_t>(slot - state_->attachments.begin()), ++nextVmGeneration);
    Invocation              invocation(state_->invoking);
    std::vector<Diagnostic> diagnostics;
    std::size_t             visited = 0;
    for (auto& participant : state_->participants) {
        ++visited;
        auto result = guarded([&] { return participant.input.session->attach(runtime, epoch); });
        if (!result.ok()) {
            collect(std::move(result), diagnostics);
            break;
        }
    }
    if (!diagnostics.empty()) {
        while (visited) {
            auto& participant = state_->participants[--visited];
            collect(guarded([&] { return participant.input.session->detach(epoch); }), diagnostics);
        }
        return Outcome::failure(Status(StatusCode::Failed, std::move(diagnostics)));
    }
    *slot = epoch;
    return Outcome::success(epoch);
}
Result<void> PlatformPluginRuntime::detach(PlatformPluginVm epoch) {
    if (state_->invoking) return rejected("Platform detach cannot be re-entered");
    if (epoch.isInvalid() || epoch.index() >= state_->attachments.size() || state_->attachments[epoch.index()] != epoch)
        return Result<void>::failure(error(DiagnosticCode::StaleHandle, "Platform VM epoch is stale"));
    state_->attachments[epoch.index()] = {};
    Invocation              invocation(state_->invoking);
    std::vector<Diagnostic> diagnostics;
    for (auto it = state_->participants.rbegin(); it != state_->participants.rend(); ++it)
        collect(guarded([&] { return it->input.session->detach(epoch); }), diagnostics);
    return completion(std::move(diagnostics));
}
Result<void> PlatformPluginRuntime::pump() {
    if (state_->invoking || state_->stopping || state_->stopped)
        return rejected("Cannot pump a transitioning/stopped platform runtime");
    Invocation invocation(state_->invoking);
    for (auto& participant : state_->participants) {
        if (participant.startup != PlatformPluginStartup::Ready) continue;
        auto result = guarded([&] { return participant.input.session->pump(); });
        if (!result.ok()) return result;
    }
    return Result<void>::success();
}
Result<void> PlatformPluginRuntime::beginStop() {
    if (state_->invoking) return rejected("Platform stop cannot be re-entered");
    if (state_->stopping || state_->stopped) return Result<void>::success(Status::success(StatusCode::NoOp));
    state_->stopping = true;
    Invocation              invocation(state_->invoking);
    std::vector<Diagnostic> diagnostics;
    for (auto it = state_->participants.rbegin(); it != state_->participants.rend(); ++it)
        if (it->started) collect(guarded([&] { return it->input.session->beginStop(); }), diagnostics);
    return completion(std::move(diagnostics));
}
Result<void> PlatformPluginRuntime::shutdown() {
    if (state_->invoking) return rejected("Platform shutdown cannot be re-entered");
    if (state_->stopped) return Result<void>::success(Status::success(StatusCode::NoOp));
    if (std::any_of(state_->attachments.begin(), state_->attachments.end(), [](auto epoch) { return epoch.isValid(); }))
        return rejected("Detach live VMs before platform shutdown");
    std::vector<Diagnostic> diagnostics;
    collect(beginStop(), diagnostics);
    Invocation invocation(state_->invoking);
    for (auto it = state_->participants.rbegin(); it != state_->participants.rend(); ++it) {
        if (!it->started) continue;
        collect(guarded([&] { return it->input.session->shutdown(); }), diagnostics);
        it->started = false;
    }
    state_->stopped = true;
    if (state_->processOwner) {
        processState         = diagnostics.empty() ? ProcessState::Idle : ProcessState::RestartRequired;
        state_->processOwner = false;
    }
    return completion(std::move(diagnostics));
}
bool  PlatformPluginRuntime::isRestartRequested() const { return state_->restart; }
Value PlatformPluginRuntime::snapshot() const {
    Value::Array participants;
    for (const auto& participant : state_->participants) {
        const char*  status = state_->stopped                                             ? "stopped"
                              : state_->stopping                                          ? "stopping"
                              : participant.startup == PlatformPluginStartup::Ready       ? "ready"
                              : participant.startup == PlatformPluginStartup::Unavailable ? "unavailable"
                                                                                          : "restart-requested";
        Value::Array diagnostics;
        for (const auto& diagnostic : participant.diagnostics)
            diagnostics.push_back(Value::object(
                {{"message", diagnostic.message()}, {"code", static_cast<std::int64_t>(diagnostic.code())}}));
        participants.push_back(
            Value::object({{"id", participant.input.id}, {"state", status}, {"diagnostics", std::move(diagnostics)}}));
    }
    return Value::object(
        {{"schema", "eve.plugin.runtime-status"}, {"version", 1}, {"plugins", std::move(participants)}});
}
bool PlatformPluginRuntime::hasActiveProcessSession() { return processState != ProcessState::Idle; }
}  // namespace eve::cmd::plugin
