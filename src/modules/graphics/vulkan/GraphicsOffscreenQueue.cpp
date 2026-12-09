// eve-hot-path
#include <array>
#include <utility>
#include "common/Exception.h"
#include "graphics/vulkan/Canvas.h"
#include "graphics/vulkan/Graphics.h"

namespace eve::graphics::vulkan {
void Graphics::retireOffscreen3DSlot(const Offscreen3DSlot& slot, bool wait) const {
    if (!slot.pending) return;
    auto result = device->getFenceStatus(slot.fence);
    if (result == vk::Result::eNotReady) {
        if (!wait) return;
        ++offscreenWorkStats_.cpuWaits;
        result = device->waitForFences(1, &slot.fence, VK_TRUE, UINT64_MAX);
    }
    if (result != vk::Result::eSuccess) throw Exception("Offscreen fence completion failed: %d", int(result));
    if (slot.timestamps) {
        std::array<uint64_t, 2> ticks{};
        const auto              query = device->getQueryPoolResults(slot.timestamps, 0, 2, sizeof(ticks), ticks.data(),
                                                                    sizeof(uint64_t), vk::QueryResultFlagBits::e64);
        if (query != vk::Result::eSuccess) throw Exception("Completed offscreen timestamp unavailable: %d", int(query));
        if (ticks[1] >= ticks[0])
            lastOffscreen3DGpuDurationMs +=
                float(double(ticks[1] - ticks[0]) * double(offscreen3DTimestampPeriodNs) * 1e-6);
    }
    slot.pending = false;
    ++offscreenWorkStats_.completed;
}

void Graphics::waitForOffscreen3DWork() {
    for (const auto& slot : offscreen3DSlots_) retireOffscreen3DSlot(slot, true);
}

float Graphics::getLastOffscreen3DGpuDurationMs() const {
    for (const auto& slot : offscreen3DSlots_) retireOffscreen3DSlot(slot, false);
    return std::exchange(lastOffscreen3DGpuDurationMs, 0.f);
}

void Graphics::abort3DFrameToCanvas() noexcept {
    if (!offscreen3DCanvas) return;
    const auto& slot = offscreen3DSlots_[offscreen3DSlot_];
    // No queue submission occurred. Restore the tracked layout, then reset the
    // command buffer only when this slot is acquired again (never in cleanup).
    offscreen3DCanvas->colorImage().setCurrentLayout(slot.priorColor);
    offscreen3DCanvas->depthImage().setCurrentLayout(slot.priorDepth);
    if (slot.shadowMask != 0) shadowMaps[slot.shadowSlot].image.setCurrentLayout(slot.priorShadow);
    offscreen3DCanvas    = nullptr;
    offscreen3DPassOpen  = false;
    offscreen3DHDRActive = false;
    ++offscreenWorkStats_.cancelled;
}
}  // namespace eve::graphics::vulkan
