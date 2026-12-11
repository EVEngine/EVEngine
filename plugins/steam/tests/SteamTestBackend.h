#pragma once
#include <vector>
#include "SteamCore.h"

// Test-only backend. Never linked into the official Steam package.
namespace eve::steam::test {
struct Metrics {
    int                starts = 0, pumps = 0, applies = 0, stores = 0, closes = 0, validations = 0;
    bool               unavailable = false, rejectApply = false, rejectStore = false, rejectValidate = false;
    bool               autoAcknowledge = false, awaiting = false;
    Signals            signals;
    std::vector<Write> writes;
};
class Fake final : public Backend {
public:
    explicit Fake(std::shared_ptr<Metrics> metrics) : m(std::move(metrics)) {}
    Result<PlatformPluginStartup> start(Configuration, PlatformPluginLaunch launch) override {
        ++m->starts;
        return Result<PlatformPluginStartup>::success((m->unavailable || launch == PlatformPluginLaunch::Acceptance)
                                                          ? PlatformPluginStartup::Unavailable
                                                          : PlatformPluginStartup::Ready);
    }
    Signals pump() override {
        ++m->pumps;
        if (m->autoAcknowledge && m->awaiting) {
            m->signals.stored = Signals::Stored::Success;
            m->awaiting       = false;
        }
        auto signals = m->signals;
        m->signals   = {};
        return signals;
    }
    Result<Value> user() override { return Result<Value>::success(Value::object({{"steamId", "76561198000000000"}})); }
    Result<Value> achievement(const std::string& name) override {
        return Result<Value>::success(Value::object({{"id", name}, {"unlocked", false}}));
    }
    Result<void> validate(const Write&) override {
        ++m->validations;
        if (m->rejectValidate)
            return Result<void>::failure(diagnostic(DiagnosticCode::TypeMismatch, "test.type", "Type mismatch"));
        return Result<void>::success();
    }
    Result<void> apply(const Write& write) override {
        ++m->applies;
        if (m->rejectApply)
            return Result<void>::failure(diagnostic(DiagnosticCode::Failed, "test.apply", "Rejected local write"));
        m->writes.push_back(write);
        return Result<void>::success();
    }
    Result<void> store() override {
        ++m->stores;
        if (m->rejectStore)
            return Result<void>::failure(diagnostic(DiagnosticCode::Failed, "test.store", "Rejected store"));
        m->awaiting = true;
        return Result<void>::success();
    }
    Result<void> openOverlay(const std::string&) override {
        m->signals.overlay = true;
        return Result<void>::success();
    }
    void shutdown() noexcept override { ++m->closes; }

private:
    std::shared_ptr<Metrics> m;
};
}  // namespace eve::steam::test
