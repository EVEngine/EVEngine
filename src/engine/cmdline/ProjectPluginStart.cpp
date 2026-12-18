#include "cmdline/PlatformPluginRuntime.h"
#include "common/NativePlugin.h"

namespace eve::cmd::plugin {
Result<std::unique_ptr<PlatformPluginRuntime>> startProjectPlugins(const RuntimePluginPlan& plan,
                                                                   PlatformPluginLaunch     launch) {
    using Outcome = Result<std::unique_ptr<PlatformPluginRuntime>>;
    if (!plan.participants().empty() && PlatformPluginRuntime::hasActiveProcessSession())
        return Outcome::failure(
            Diagnostic::error(DiagnosticCode::Conflict, "Another platform process session is active"));
    std::vector<PlatformPluginParticipant> participants;
    for (const auto& plugin : plan.participants()) {
        auto registered = loadNativePlugin(plugin.entry.string(), NativePluginLoad::Resident);
        if (!registered.ok()) return Outcome::failure(registered.status());
    }
    for (const auto& plugin : plan.participants()) {
        if (plugin.kind != RuntimePlugin::Kind::Session) continue;
        auto session = createNativePluginSession(plugin.entry.string());
        if (!session.ok()) return Outcome::failure(session.status());
        participants.push_back({plugin.id, plugin.configuration, plugin.availability, std::move(session).takeValue()});
    }
    return PlatformPluginRuntime::start(std::move(participants), launch);
}
}  // namespace eve::cmd::plugin
