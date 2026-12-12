#include <zeroerr/unittest.h>
#include "SteamCore.h"
#include "SteamTestBackend.h"

#include <limits>
#include <stdexcept>
#include <vector>

namespace {
using namespace eve;
using namespace eve::steam;
using namespace eve::steam::test;
const PlatformPluginVm vm1(0, 1), vm2(1, 2);
Value                  configuration() {
    return Value::object({{"schema", "eve.steam.config"},
                                           {"version", 1},
                                           {"appId", 480},
                                           {"mode", "development"},
                                           {"restart", "never"},
                                           {"availability", "optional"}});
}

void done(Result<void> result) {
    if (!result.ok()) throw std::runtime_error(result.status().describe());
}
template <class T>
T take(Result<T> result) {
    if (!result.ok()) throw std::runtime_error(result.status().describe());
    return std::move(result).takeValue();
}
struct Fixture {
    std::shared_ptr<Metrics> m    = std::make_shared<Metrics>();
    std::int64_t             time = 0;
    Core                     core{std::make_unique<Fake>(m), [this]() { return MonotonicTimestamp(time); }};
    explicit Fixture(bool unavailable = false) {
        m->unavailable = unavailable;
        auto started   = core.start(configuration(), PlatformPluginLaunch::Game);
        if (!started.ok()) throw std::runtime_error(started.status().describe());
        done(core.attach(vm1));
        done(core.attach(vm2));
    }
    ~Fixture() {
        done(core.detach(vm1));
        done(core.detach(vm2));
        done(core.shutdown());
    }
    Operation write(std::string name = "KILLS") {
        return take(core.enqueue(vm1, {Write::Kind::Integer, std::move(name), 42}));
    }
    OperationSnapshot status(Operation op) { return take(core.operationStatus(vm1, op)); }
    std::string       phase(Operation op) { return std::string(phaseName(status(op).phase)); }
};
}  // namespace
TEST_CASE("steam: strict config rejects cross-field errors before SDK startup") {
    auto m = std::make_shared<Metrics>();
    Core core(std::make_unique<Fake>(m), [] { return MonotonicTimestamp(0); });
    auto config = configuration();
    config.set("restart", "if-needed");
    auto result = core.start(config, PlatformPluginLaunch::Game);
    CHECK(!result.ok());
    CHECK_EQ(m->starts, 0);
    config = configuration();
    config.set("unknown", true);
    auto unknown = decodeConfiguration(config);
    CHECK(!unknown.ok());
    config = configuration();
    config.set("appId", 0);
    auto zero = decodeConfiguration(config);
    CHECK(!zero.ok());
}
TEST_CASE("steam: unavailable services expose state without pumping or writes") {
    Fixture f(true);
    CHECK(!f.core.state().find("ready")->asBool());
    auto user = f.core.user(vm1);
    CHECK(!user.ok());
    auto write = f.core.enqueue(vm1, {Write::Kind::Achievement, "ACH_WIN"});
    CHECK(!write.ok());
    done(f.core.pump());
    CHECK_EQ(f.m->pumps, 0);
    auto sub = take(f.core.subscribeOverlay(vm1, [](bool) {}));
    sub.dispose();
}
TEST_CASE("steam: same-tick absolute writes form one acknowledged batch") {
    Fixture f;
    auto    a = f.write("KILLS");
    auto    b = take(f.core.enqueue(vm1, {Write::Kind::Float, "RATIO", 0, 0.5f}));
    auto    c = take(f.core.enqueue(vm1, {Write::Kind::Achievement, "ACH_WIN"}));
    CHECK_EQ(f.phase(a), "queued");
    done(f.core.pump());
    CHECK_EQ(f.m->stores, 1);
    CHECK_EQ(f.m->applies, 3);
    CHECK_EQ(f.phase(a), "submitted");
    auto next = f.write("NEXT");
    done(f.core.pump());
    CHECK_EQ(f.m->stores, 1);
    CHECK_EQ(f.phase(next), "queued");
    f.m->signals.stored = Signals::Stored::Success;
    done(f.core.pump());
    CHECK_EQ(f.phase(a), "succeeded");
    CHECK_EQ(f.phase(b), "succeeded");
    CHECK_EQ(f.phase(c), "succeeded");
    CHECK_EQ(f.m->stores, 2);
    CHECK_EQ(f.phase(next), "submitted");
    CHECK(f.status(a).terminalStatus->isSuccess());
    CHECK_EQ(f.phase(a), "succeeded");
    CHECK_EQ(f.m->stores, 2);
}
TEST_CASE("steam: cancellation cannot undo a submitted batch and handles never alias reused slots") {
    Fixture f;
    auto    op     = f.write();
    auto    active = f.core.release(vm1, op);
    CHECK(!active.ok());
    done(f.core.pump());
    done(f.core.cancel(vm1, op));
    CHECK_EQ(f.phase(op), "cancelled");
    CHECK(f.status(op).remoteEffectMayOccur);
    done(f.core.release(vm1, op));
    auto reused = f.write();
    CHECK_NE(reused, op);
    auto stale = f.core.operationStatus(vm1, op);
    CHECK(!stale.ok());
    auto foreign = f.core.operationStatus(vm2, reused);
    CHECK(!foreign.ok());
    f.m->signals.stored = Signals::Stored::Success;
    done(f.core.pump());
    CHECK_EQ(f.phase(reused), "submitted");
}
TEST_CASE("steam: slots retain terminal receipts until explicit release and enforce bounded capacity") {
    Fixture                f;
    std::vector<Operation> operations;
    for (int i = 0; i < 128; ++i) operations.push_back(f.write());
    auto full = f.core.enqueue(vm1, {Write::Kind::Achievement, "ACH_WIN"});
    CHECK(!full.ok());
    done(f.core.pump());
    f.m->signals.stored = Signals::Stored::Success;
    done(f.core.pump());
    auto stillFull = f.core.enqueue(vm1, {Write::Kind::Achievement, "ACH_WIN"});
    CHECK(!stillFull.ok());
    done(f.core.release(vm1, operations.front()));
    auto replacement = f.write();
    CHECK_NE(replacement, operations.front());
}
TEST_CASE("steam: prevalidation failure never partially mutates the SDK cache") {
    Fixture f;
    auto    op          = f.write();
    f.m->rejectValidate = true;
    done(f.core.pump());
    CHECK_EQ(f.m->applies, 0);
    CHECK_EQ(f.m->stores, 0);
    CHECK_EQ(f.phase(op), "failed");
}
TEST_CASE("steam: rejected local mutation poisons the cache and forbids subsequent submission") {
    Fixture f;
    auto    op       = f.write();
    f.m->rejectApply = true;
    done(f.core.pump());
    CHECK_EQ(f.phase(op), "failed");
    CHECK_EQ(f.m->stores, 0);
    auto next = f.core.enqueue(vm1, {Write::Kind::Integer, "NEXT", 1});
    CHECK(!next.ok());
    CHECK(!f.core.state().find("statsReady")->asBool());
}
TEST_CASE("steam: failed submission and rejection callbacks never contaminate the next batch") {
    SUB_CASE("local StoreStats rejection") {
        Fixture f;
        auto    op       = f.write();
        f.m->rejectStore = true;
        done(f.core.pump());
        CHECK_EQ(f.phase(op), "failed");
        auto next = f.core.enqueue(vm1, {Write::Kind::Integer, "NEXT", 1});
        CHECK(!next.ok());
    };
    SUB_CASE("remote invalid parameter") {
        Fixture f;
        auto    op = f.write();
        done(f.core.pump());
        auto next           = f.write("NEXT");
        f.m->signals.stored = Signals::Stored::InvalidParameter;
        done(f.core.pump());
        CHECK_EQ(f.phase(op), "failed");
        CHECK_EQ(f.phase(next), "failed");
        CHECK_EQ(f.m->stores, 1);
    };
}
TEST_CASE("steam: timeout is outcome unknown and late acknowledgement never completes twice") {
    Fixture f;
    auto    op = f.write();
    done(f.core.pump());
    auto next = f.write("NEXT");
    f.time    = 31000000000LL;
    done(f.core.pump());
    CHECK_EQ(f.phase(op), "outcome-unknown");
    CHECK_EQ(f.phase(next), "failed");
    CHECK_EQ(f.m->stores, 1);
    f.m->signals.stored = Signals::Stored::Success;
    done(f.core.pump());
    CHECK_EQ(f.phase(op), "outcome-unknown");
    auto fresh = f.write("FRESH");
    done(f.core.pump());
    CHECK_EQ(f.phase(fresh), "submitted");
    CHECK_EQ(f.m->stores, 2);
}
TEST_CASE("steam: detach revokes roots even while subscription tokens remain alive") {
    Fixture            f;
    auto               root     = std::make_shared<int>(1);
    std::weak_ptr<int> observed = root;
    auto               token    = take(f.core.subscribeOverlay(vm1, [root](bool) {}));
    root.reset();
    CHECK(!observed.expired());
    auto op = f.write();
    done(f.core.detach(vm1));
    CHECK(observed.expired());
    auto stale = f.core.operationStatus(vm1, op);
    CHECK(!stale.ok());
    token.dispose();
}
TEST_CASE("steam: overlay dispatch permits cancellation and contains listener reentry") {
    Fixture                     f;
    int                         calls = 0;
    std::optional<Subscription> token;
    token.emplace(take(f.core.subscribeOverlay(vm1, [&](bool active) {
        CHECK(active);
        ++calls;
        token->dispose();
        auto nested = f.core.pump();
        CHECK(!nested.ok());
    })));
    f.m->signals.overlay = true;
    done(f.core.pump());
    CHECK_EQ(calls, 1);
    f.m->signals.overlay = true;
    done(f.core.pump());
    CHECK_EQ(calls, 1);
    auto throwing        = take(f.core.subscribeOverlay(vm1, [](bool) { throw std::runtime_error("script"); }));
    f.m->signals.overlay = false;
    auto failed          = f.core.pump();
    CHECK(!failed.ok());
    throwing.dispose();
}
TEST_CASE("steam: disconnection and quit block new writes while old terminal results stay readable") {
    Fixture f;
    auto    op = f.write();
    done(f.core.pump());
    f.m->signals.disconnected = true;
    done(f.core.pump());
    CHECK_EQ(f.phase(op), "outcome-unknown");
    done(f.core.beginStop());
    auto stopped = f.core.enqueue(vm1, {Write::Kind::Integer, "NEXT", 1});
    CHECK(!stopped.ok());
    CHECK_EQ(f.phase(op), "outcome-unknown");
    auto live = f.core.shutdown();
    CHECK(!live.ok());
}
TEST_CASE("steam: invalid and nonfinite stat inputs are rejected before SDK mutation") {
    Fixture f;
    auto    empty = f.core.enqueue(vm1, {Write::Kind::Achievement, ""});
    CHECK(!empty.ok());
    auto nan = f.core.enqueue(vm1, {Write::Kind::Float, "RATIO", 0, std::numeric_limits<float>::infinity()});
    CHECK(!nan.ok());
    CHECK_EQ(f.m->applies, 0);
}

TEST_CASE("steam: injected clock regression fails before an operation is admitted") {
    Fixture f;
    f.time         = 100;
    auto first     = f.write();
    f.time         = 99;
    auto backwards = f.core.enqueue(vm1, {Write::Kind::Integer, "NEXT", 1});
    CHECK(!backwards.ok());
    CHECK_EQ(f.phase(first), "queued");
    auto pump = f.core.pump();
    CHECK(!pump.ok());
    CHECK_EQ(f.m->stores, 0);
}

TEST_CASE("steam: notification coalescing is observable and listener slots stay bounded") {
    Fixture                   f;
    std::vector<Subscription> tokens;
    int                       calls = 0;
    for (int i = 0; i < 128; ++i) tokens.push_back(take(f.core.subscribeOverlay(vm1, [&](bool) { ++calls; })));
    auto full = f.core.subscribeOverlay(vm2, [](bool) {});
    CHECK(!full.ok());
    f.m->signals.overlay          = true;
    f.m->signals.overlayCoalesced = 10;
    done(f.core.pump());
    CHECK_EQ(calls, 128);
    CHECK_EQ(f.core.state().find("overlayCoalesced")->asString(), "10");
    done(f.core.detach(vm1));
    auto next = take(f.core.subscribeOverlay(vm2, [](bool) {}));
    next.dispose();
}
