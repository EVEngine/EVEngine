#include "graphics/TemporalHistory.h"
#include <atomic>
#include "common/Assert.h"

namespace eve::graphics {
TemporalSurfaceGpu appendTemporalSurface(const TemporalSurfaceMotion& motion, glm::vec2 correction, size_t boneCount,
                                         std::vector<float>& palettes) {
    TemporalSurfaceGpu result;
    result.info = {correction, 0.f, 0.f};
    if (!motion.enabled) return result;
    result.info.z = -1.f;
    if (!motion.valid || motion.previousPalette.size() != boneCount * 16u) return result;
    EV_PARAM_CHECK(palettes.size() % 16u == 0, "temporal palettes must contain complete matrices");
    EV_PARAM_CHECK(palettes.size() / 16u < (1u << 24), "temporal palette offset exceeds exact float indexing");
    result.previousMvp       = motion.previousMvp;
    result.staticPreviousMvp = motion.staticPreviousMvp;
    result.info.z            = 1.f;
    result.info.w            = float(palettes.size() / 16u);
    palettes.insert(palettes.end(), motion.previousPalette.begin(), motion.previousPalette.end());
    return result;
}

TemporalHistoryClock::TemporalHistoryClock() {
    // Defined in the owning DLL, not an inline static duplicated by consumers.
    static std::atomic<uint64_t> nextOwner{1};
    stamp_ = {nextOwner.fetch_add(1, std::memory_order_relaxed), 1, 1};
}
}  // namespace eve::graphics
