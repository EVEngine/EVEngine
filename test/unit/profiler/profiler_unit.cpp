// clang-format off
/* eve-test-policy:
{
  "schema": "evengine.test-policy",
  "version": 1,
  "origins": [
    "profiler.cpp"
  ]
}
*/
// clang-format on

#include "ScriptTest.h"
#include "common/Capability.h"
#include "common/Exception.h"
#include "common/GpuTimer.h"
#include "common/Json.h"
#include "common/Profile.h"
#include "common/ProfilerQuery.h"
#include "profiler/Profiler.h"
#include "zeroerr/assert.h"
#include "zeroerr/unittest.h"

#include <limits>
#include <string>

using eve::profiler::Profiler;

TEST_CASE("Profiler capture and naming contract") {
    SUB_CASE("profiler contract: disabled core does not publish a frame") {
        eve::prof::Profiler::reset();
        eve::prof::Profiler::setEnabled(false);
        eve::prof::Profiler::zoneBegin("ignored");
        eve::prof::Profiler::zoneEnd();
        eve::prof::Profiler::frameMark();
        REQUIRE(!eve::prof::Profiler::hasFrame());
        eve::prof::Profiler::reset();
    };

    SUB_CASE("profiler contract: capture requires a completed frame and reset removes it") {
        auto* profiler = Profiler::create();
        profiler->setEnabled(false);
        profiler->reset();
        REQUIRE(!profiler->hasFrame());
        REQUIRE(!profiler->captureFrame().ok());
        profiler->setEnabled(true);
        profiler->beginFrame();
        REQUIRE(!profiler->captureFrame().ok());
        profiler->endFrame();
        auto frame = profiler->captureFrame();
        REQUIRE(frame.ok());
        REQUIRE_EQ(frame.value().sequence, 1u);
        REQUIRE(frame.value().cpuFrameMs >= 0);
        profiler->reset();
        REQUIRE(!profiler->captureFrame().ok());
        profiler->setEnabled(false);
    };
}

TEST_CASE("profiler contract: interned names survive temporary strings and repeated insertions") {
    auto*       profiler = Profiler::create();
    const char* first    = profiler->internScopeName(std::string("short-lived"));
    const char* second   = profiler->internScopeName(std::string("short-lived"));
    REQUIRE(first == second);
    REQUIRE_EQ(std::string(first), "short-lived");
    REQUIRE_EQ(std::string(profiler->internScopeName("")), "scope");
}

TEST_CASE("profiler.queryPreservesLargeNumbersAndEscapedNames") {
    eve::profiler::registerProfilerCapabilities();
    auto* query = eve::cap::query<eve::IProfilerQuery>();
    REQUIRE(query != nullptr);
    for (const double threshold : {1.25, 1e100, -1e100}) {
        const auto document = eve::json::Document::parse(query->hotspotsJson(1, threshold));
        REQUIRE(document.valid());
        REQUIRE_EQ(document.root().getDouble("minSelfMs"), threshold);
    }

    eve::prof::Profiler::reset();
    eve::prof::Profiler::setEnabled(true);
    eve::prof::Profiler::zoneBegin("name\n\"\\\b\f", "module\t");
    eve::prof::Profiler::zoneEnd();
    eve::prof::Profiler::frameMark();
    const auto document = eve::json::Document::parse(query->frameJson());
    eve::prof::Profiler::setEnabled(false);
    eve::prof::Profiler::reset();
    REQUIRE(document.valid());
    const auto zones = document.root().get("zones");
    REQUIRE_EQ(zones.size(), size_t{1});
    REQUIRE_EQ(zones.at(0).getString("name"), std::string("name\n\"\\\b\f"));
    REQUIRE_EQ(zones.at(0).getString("module"), std::string("module\t"));
}

TEST_CASE("profiler.queryRejectsNonFiniteNumbersWithoutPublishingJson") {
    eve::profiler::registerProfilerCapabilities();
    auto* query = eve::cap::query<eve::IProfilerQuery>();
    REQUIRE(query != nullptr);
    struct Timer final : eve::service::IGpuTimer {
        float value = 0;
        bool  gpuTimingAvailable() const override { return true; }
        float gpuFrameMs() const override { return value; }
    } timer;
    struct Binding {
        eve::service::IGpuTimer* previous;
        Timer&                   timer;
        ~Binding() {
            eve::cap::revoke<eve::service::IGpuTimer>(&timer);
            if (previous) eve::cap::provide<eve::service::IGpuTimer>(previous);
        }
    } binding{eve::cap::query<eve::service::IGpuTimer>(), timer};
    eve::cap::provide<eve::service::IGpuTimer>(&timer);
    for (const double number : {std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity(),
                                -std::numeric_limits<double>::infinity()}) {
        timer.value = static_cast<float>(number);
        for (const bool frame : {false, true}) {
            bool        rejected  = false;
            std::string published = "unchanged";
            try {
                published = frame ? query->frameJson() : query->hotspotsJson(1, number);
            } catch (const eve::Exception&) {
                rejected = true;
            }
            REQUIRE(rejected);
            REQUIRE_EQ(published, std::string("unchanged"));
        }
    }
}

TEST_CASE("profiler.gpuTimingFollowsProviderRevocationAndReplacement") {
    struct Timer final : eve::service::IGpuTimer {
        explicit Timer(float value) : value(value) {}
        float value;
        bool  gpuTimingAvailable() const override { return true; }
        float gpuFrameMs() const override { return value; }
    } first(3.f), second(7.f);

    eve::cap::provide<eve::service::IGpuTimer>(&first);
    auto* profiler = Profiler::create();
    profiler->reset();
    profiler->setEnabled(true);
    profiler->beginFrame();
    profiler->endFrame();
    REQUIRE_EQ(profiler->gpuFrameMs(), 3.f);

    eve::cap::revoke<eve::service::IGpuTimer>(&first);
    REQUIRE_EQ(profiler->gpuFrameMs(), 0.f);
    auto absent = profiler->captureFrame();
    REQUIRE(absent.ok());
    REQUIRE(!absent.value().gpuTimingAvailable);

    eve::cap::provide<eve::service::IGpuTimer>(&second);
    REQUIRE_EQ(profiler->gpuFrameMs(), 7.f);
    auto replaced = profiler->captureFrame();
    REQUIRE(replaced.ok());
    REQUIRE(replaced.value().gpuTimingAvailable);
    REQUIRE_EQ(replaced.value().gpuFrameMs, 7.0);
    eve::cap::revoke<eve::service::IGpuTimer>(&second);
    profiler->setEnabled(false);
    profiler->reset();
}

extern const char* profiler_content;
UnitSciptTest(ProfilerScriptTest, profiler_content);
