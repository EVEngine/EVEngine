// eve-test-policy:
// {"schema":"evengine.test-policy","version":1,"role":"helper","module":"common","default":"platform-file"}
#include "common/Export.h"
#include "common/PlatformPlugin.h"

#include <filesystem>
#include <fstream>
#include <set>
#include <string>

namespace {
class ProbeSession final : public eve::IPlatformPluginSession {
public:
    eve::Result<eve::PlatformPluginStartup> start(const eve::Value&         configuration,
                                                  eve::PlatformPluginLaunch launch) override {
        configuration_ = configuration;
        auto phase     = record(launch == eve::PlatformPluginLaunch::Game ? "start-game" : "start-acceptance");
        if (!phase.ok()) return eve::Result<eve::PlatformPluginStartup>::failure(phase.status());
        if (setting("failure") == "start")
            return eve::Result<eve::PlatformPluginStartup>::failure(failure("injected start"));
        if (setting("startup") == "unavailable")
            return eve::Result<eve::PlatformPluginStartup>::success(
                eve::PlatformPluginStartup::Unavailable,
                eve::Status(eve::StatusCode::Ok,
                            {eve::Diagnostic::warning(eve::DiagnosticCode::NotFound, "probe service absent")}));
        if (setting("startup") == "restart")
            return eve::Result<eve::PlatformPluginStartup>::success(eve::PlatformPluginStartup::RestartRequested);
        return eve::Result<eve::PlatformPluginStartup>::success(eve::PlatformPluginStartup::Ready);
    }
    eve::Result<void> attach(eve::Runtime&, eve::PlatformPluginVm epoch) override {
        epochs_.insert(epoch);
        return record("attach");
    }
    eve::Result<void> pump() override { return record("pump"); }
    eve::Result<void> beginStop() override { return record("stop"); }
    eve::Result<void> detach(eve::PlatformPluginVm epoch) override {
        epochs_.erase(epoch);  // Release roots even if reporting another cleanup failure.
        return record("detach");
    }
    eve::Result<void> shutdown() override {
        if (!epochs_.empty()) return eve::Result<void>::failure(failure("VM epochs survived detach"));
        return record("shutdown");
    }

private:
    eve::Value                      configuration_;
    std::set<eve::PlatformPluginVm> epochs_;
    std::string                     setting(const std::string& name) const {
        const auto* value = configuration_.find(name);
        return value && value->isString() ? value->asString() : "";
    }
    static eve::Diagnostic failure(const std::string& message) {
        return eve::Diagnostic::error(eve::DiagnosticCode::Failed, message, {}, {}, "test.platform-plugin");
    }
    eve::Result<void> record(const std::string& phase) {
        std::ofstream output(std::filesystem::u8path(setting("trace")), std::ios::app);
        output << setting("name") << "." << phase << "\n";
        output.close();
        if (!output) return eve::Result<void>::failure(failure("Cannot write lifecycle trace"));
        if (setting("failure") == phase) return eve::Result<void>::failure(failure("injected " + phase));
        return eve::Result<void>::success();
    }
};
}  // namespace
EVE_PLUGIN_EXPORT int eve_plugin_init(void) { return 0; }
#if !defined(EVE_TEST_NO_PLATFORM_FACTORY)
/** @brief Owned C ABI result; adopted and destroyed by the host after explicit shutdown. */
EVE_PLUGIN_EXPORT eve::IPlatformPluginSession* eve_platform_plugin_v1(void) { return new ProbeSession(); }

#endif
