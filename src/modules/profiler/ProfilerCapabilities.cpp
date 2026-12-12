#include "common/ProfilerQuery.h"
#include "profiler/Profiler.h"

#include "common/Capability.h"
#include "common/Exception.h"
#include "common/GpuTimer.h"
#include "common/Json.h"
#include "common/Profile.h"

#include <charconv>
#include <cmath>
#include <cstdio>
#include <iterator>
#include <limits>
#include <string>
#include <vector>

namespace eve::profiler {
namespace {

/** JSON number with a fixed, locale-independent representation. */
void appendNumber(std::string& out, double value) {
    if (!std::isfinite(value)) throw eve::Exception("Profiler JSON values must be finite.");
    // Fixed notation needs at most max_exponent10 + 1 integer digits,
    // a sign, decimal point and four fractional digits.
    char       buffer[std::numeric_limits<double>::max_exponent10 + 16];
    const auto converted = std::to_chars(std::begin(buffer), std::end(buffer), value, std::chars_format::fixed, 4);
    out.append(buffer, converted.ptr);
}

void appendString(std::string& out, const std::string& value) {
    out += eve::json::quoteString(value, eve::json::StringEscapeStyle::UnicodeBackspaceFormFeed);
}

/**
 * @brief Read-only view over the engine-wide profiler core.
 *
 * Stateless on purpose, exactly like the decal provider: the data lives in the
 * global core (`eve::prof`), so holding a module pointer would dangle the moment
 * a host rebuilds its module set.
 */
void appendZone(std::string& out, const eve::prof::ZoneSample& zone) {
    out += "{\"module\":";
    appendString(out, zone.module);
    out += ",\"name\":";
    appendString(out, zone.name);
    out += ",\"thread\":";
    appendString(out, zone.thread);
    out += ",\"selfMs\":";
    appendNumber(out, zone.selfMs);
    out += ",\"totalMs\":";
    appendNumber(out, zone.totalMs);
    out += ",\"count\":" + std::to_string(zone.count) + ",\"depth\":" + std::to_string(zone.minDepth) + "}";
}

class ProfilerQueryImpl final : public eve::IProfilerQuery {
public:
    bool enabled() const override { return eve::prof::Profiler::enabled(); }

    std::string frameJson() const override {
        const bool hasFrame = eve::prof::Profiler::hasFrame();
        auto*      timer    = eve::cap::query<eve::service::IGpuTimer>();
        const bool gpuKnown = timer != nullptr && timer->gpuTimingAvailable();

        // Depth-0 samples are the roots of each thread's zone tree, so their self
        // times are the CPU work the zones account for.
        static const std::vector<eve::prof::ZoneSample> kNoZones;
        const std::vector<eve::prof::ZoneSample>&       zones = hasFrame ? eve::prof::Profiler::lastFrame() : kNoZones;
        const auto                                      hotspots   = eve::prof::Profiler::hotspots(8, 0.0);
        double                                          cpuFrameMs = 0.0;
        for (const auto& zone : zones) {
            if (zone.minDepth == 0) cpuFrameMs += zone.selfMs;
        }

        std::string out = "{\"schema\":\"eve.profiler.frame\",\"version\":2,\"enabled\":";
        out += enabled() ? "true" : "false";
        out += ",\"hasFrame\":";
        out += hasFrame ? "true" : "false";
        out += ",\"cpuFrameMs\":";
        appendNumber(out, cpuFrameMs);
        out += ",\"gpuMs\":";
        appendNumber(out, gpuKnown ? static_cast<double>(timer->gpuFrameMs()) : 0.0);
        out += ",\"gpuTimingAvailable\":";
        out += gpuKnown ? "true" : "false";
        out += ",\"zoneCount\":" + std::to_string(zones.size()) + ",\"hotspots\":[";
        for (std::size_t index = 0; index < hotspots.size(); ++index) {
            if (index) out += ',';
            appendZone(out, hotspots[index]);
        }
        out += "],\"zones\":[";
        for (std::size_t index = 0; index < zones.size(); ++index) {
            if (index) out += ',';
            appendZone(out, zones[index]);
        }
        out += "]}";
        return out;
    }

    std::string hotspotsJson(std::size_t limit, double minSelfMs) const override {
        const bool  hasFrame = eve::prof::Profiler::hasFrame();
        const auto  zones    = eve::prof::Profiler::hotspots(limit, minSelfMs);
        std::string out      = "{\"schema\":\"eve.profiler.hotspots\",\"version\":1,\"hasFrame\":";
        out += hasFrame ? "true" : "false";
        out += ",\"limit\":" + std::to_string(limit) + ",\"minSelfMs\":";
        appendNumber(out, minSelfMs);
        out += ",\"count\":" + std::to_string(zones.size()) + ",\"zones\":[";
        for (std::size_t index = 0; index < zones.size(); ++index) {
            if (index) out += ',';
            appendZone(out, zones[index]);
        }
        out += "]}";
        return out;
    }

    std::string textReport() const override {
        std::string report = eve::prof::Profiler::textReport();
        auto*       timer  = eve::cap::query<eve::service::IGpuTimer>();
        if (timer && timer->gpuTimingAvailable()) {
            char buffer[64];
            std::snprintf(buffer, sizeof(buffer), "  GPU frame: %.2f ms\n", timer->gpuFrameMs());
            report += buffer;
        }
        return report;
    }
};

}  // namespace

float Profiler::gpuFrameMs() const {
    const auto* timer = eve::cap::query<eve::service::IGpuTimer>();
    return timer ? timer->gpuFrameMs() : 0.f;
}

eve::Result<ProfilerFrameSnapshot> Profiler::captureFrame() const {
    if (!hasFrame()) {
        return eve::Result<ProfilerFrameSnapshot>::failure(
            eve::Diagnostic::error(eve::DiagnosticCode::NotFound, "No completed profiler frame is available",
                                   "profiler.frame", {}, "profiler.capture-frame"));
    }
    ProfilerFrameSnapshot snapshot;
    snapshot.sequence   = captureSequence_;
    snapshot.cpuFrameMs = frameMs_;
    if (const auto* timer = eve::cap::query<eve::service::IGpuTimer>()) {
        snapshot.gpuTimingAvailable = timer->gpuTimingAvailable();
        if (snapshot.gpuTimingAvailable) snapshot.gpuFrameMs = timer->gpuFrameMs();
    }
    const auto& samples = eve::prof::Profiler::lastFrame();
    snapshot.zones.reserve(samples.size());
    for (const auto& sample : samples) {
        snapshot.zones.push_back(
            {sample.module, sample.name, sample.thread, sample.selfMs, sample.totalMs, sample.count, sample.minDepth});
    }
    return eve::Result<ProfilerFrameSnapshot>::success(std::move(snapshot));
}

std::string Profiler::textReport() const {
    std::string report = eve::prof::Profiler::textReport();
    const auto* timer  = eve::cap::query<eve::service::IGpuTimer>();
    if (timer && timer->gpuTimingAvailable()) {
        char buf[64];
        std::snprintf(buf, sizeof(buf), "  GPU graphics-queue span (delayed): %.2f ms\n", timer->gpuFrameMs());
        report += buf;
    }
    return report;
}

void registerProfilerCapabilities() {
    static ProfilerQueryImpl impl;
    eve::cap::provide<eve::IProfilerQuery>(&impl);
}

}  // namespace eve::profiler
