#include <functional>
#include <optional>
#include <set>
#include "common/Export.h"
#include "common/Module.h"
#include "common/PlatformPlugin.h"

#include <simplesquirrel/simplesquirrel.hpp>

#include <string>

// Minimal sample plugin: registers a Squirrel-visible module "HelloPlugin".
namespace eve::hello {

class HelloPlugin : public Module {
public:
    Module_REG(HelloPlugin);
    HelloPlugin() = default;
    ~HelloPlugin() override = default;

    /** @brief Return a local greeting; no platform service or network access is required. */
    std::string greet() const { return "hello from native plugin"; }
    /** @brief Whether the host has started this example's process service. */
    bool isServiceReady() const { return ready_; }
    /** @brief Whether the host has stopped accepting new work before its quit hook. */
    bool isStopping() const { return stopping_; }
    /** @brief Number of host ticks pumped during the current process session. */
    int pumpCount() const { return pumps_; }
    /** @brief Number of currently attached VM epochs. */
    int attachedVmCount() const { return static_cast<int>(epochs_.size()); }

private:
    friend class HelloSession;
    bool                       ready_    = false;
    bool                       stopping_ = false;
    int                        pumps_    = 0;
    std::set<PlatformPluginVm> epochs_;
};

Module_IMPL(HelloPlugin, new HelloPlugin());

void HelloPlugin::expose(ssq::Table& table) {
    auto cls = table.addClass(name, HelloPlugin::create, false);
    expose(cls);
}

void HelloPlugin::expose(ssq::Class& cls) {
    cls.addFunc("getName", &HelloPlugin::getName);
    cls.addFunc("greet", &HelloPlugin::greet);
    cls.addFunc("isServiceReady", &HelloPlugin::isServiceReady);
    cls.addFunc("isStopping", &HelloPlugin::isStopping);
    cls.addFunc("pumpCount", &HelloPlugin::pumpCount);
    cls.addFunc("attachedVmCount", &HelloPlugin::attachedVmCount);
}

// The manager-owned module outlives this session. Cache its generation-specific
// reference at startup; never rediscover a module in the per-frame pump.
class HelloSession final : public IPlatformPluginSession {
public:
    Result<PlatformPluginStartup> start(const Value&, PlatformPluginLaunch) override {
        module_          = *HelloPlugin::create();
        auto& module     = module_->get();
        module.ready_    = true;
        module.stopping_ = false;
        module.pumps_    = 0;
        module.epochs_.clear();
        return Result<PlatformPluginStartup>::success(PlatformPluginStartup::Ready);
    }
    Result<void> attach(Runtime&, PlatformPluginVm epoch) override {
        module_->get().epochs_.insert(epoch);
        return Result<void>::success();
    }
    Result<void> pump() override {
        if (!module_ || !module_->get().ready_ || module_->get().stopping_)
            return Result<void>::failure(
                Diagnostic::error(DiagnosticCode::PreconditionViolation, "Hello service is stopping"));
        ++module_->get().pumps_;
        return Result<void>::success();
    }
    Result<void> beginStop() override {
        if (module_) module_->get().stopping_ = true;
        return Result<void>::success();
    }
    Result<void> detach(PlatformPluginVm epoch) override {
        if (module_) module_->get().epochs_.erase(epoch);
        return Result<void>::success();
    }
    Result<void> shutdown() override {
        if (module_) {
            auto& module = module_->get();
            if (!module.epochs_.empty())
                return Result<void>::failure(Diagnostic::error(DiagnosticCode::Conflict, "VM still attached"));
            module.ready_ = false;
            module_.reset();
        }
        return Result<void>::success();
    }

private:
    std::optional<std::reference_wrapper<HelloPlugin>> module_;
};

}  // namespace eve::hello

EVE_PLUGIN_EXPORT int eve_plugin_init(void) {
    // Module_IMPL already registered HelloPlugin via static ModuleRegister.
    return 0;
}

/** @brief C ABI ownership transfer; host adopts the session and shuts it down before destruction. */
EVE_PLUGIN_EXPORT eve::IPlatformPluginSession* eve_platform_plugin_v1(void) { return new eve::hello::HelloSession(); }
