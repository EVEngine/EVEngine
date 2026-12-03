#pragma once

#include <algorithm>
#include <cstdint>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <span>
#include <vector>
#include "common/Export.h"

namespace eve::graphics {

/** @brief Render-local history stamp, never serialized or used as an ECS identity. */
struct TemporalFrameStamp {
    uint64_t owner = 0;
    uint64_t epoch = 0;
    uint64_t frame = 0;
};

/** @brief Whether this camera follows the resolver's preceding frame. */
enum class TemporalContinuity { Discontinuous, Continuous };

/** @brief Camera-owned transient continuity marker; recreated with its ECS component.
 * @ownership Value owned, no references to the resolver or world.
 * @thread Render thread only; no callbacks.
 */
struct TemporalCameraHistory {
    uint64_t owner          = 0;
    uint64_t frame          = 0;
    uint64_t selection      = 0;
    TemporalCameraHistory() = default;
    TemporalCameraHistory(const TemporalCameraHistory&) {}
    TemporalCameraHistory& operator=(const TemporalCameraHistory&) {
        owner = frame = selection = 0;
        return *this;
    }
    TemporalCameraHistory(TemporalCameraHistory&&)            = default;
    TemporalCameraHistory& operator=(TemporalCameraHistory&&) = default;
};

/** @brief Current and previous model snapshots for a single temporal view. */
struct TemporalTransforms {
    glm::mat4 current{1.f};
    glm::mat4 previous{1.f};
    bool      valid = false;
};

/** @brief Per-surface history supplied synchronously to a G-buffer draw.
 * @ownership Matrices are values; previousPalette borrows entity-owned storage
 * only through draw submission. Backends copy it before returning.
 * @thread Render thread only. A missing history explicitly rejects temporal reuse.
 */
struct TemporalSurfaceMotion {
    glm::mat4              previousMvp{1.f};
    glm::mat4              staticPreviousMvp{1.f};
    std::span<const float> previousPalette;
    bool                   enabled = false;
    bool                   valid   = false;
};

/** @brief std430 surface motion record shared by backend uploads and shaders. */
struct TemporalSurfaceGpu {
    glm::mat4 previousMvp{1.f};
    glm::mat4 staticPreviousMvp{1.f};
    // xy explicit correction; z: 0 explicit, 1 reproject, -1 reject; w bone offset.
    glm::vec4 info{0.f};
};
static_assert(sizeof(TemporalSurfaceGpu) == 144);

/** @brief Copy a submitted surface into backend-owned motion/palette upload storage.
 * @param motion Synchronously borrowed source, not retained.
 * @param correction Explicit UV correction used when reprojection is disabled.
 * @param boneCount Current mesh palette count; mismatches reject history.
 * @param palettes Backend-owned packed matrices; appended to during this call.
 * @return Owning GPU record with an offset into palettes, no references.
 * @thread Render thread only; no callbacks.
 * @cost Copies previous bones per draw; capacity is reused across frames.
 */
[[nodiscard]] EVENGINE_API_BACKENDS TemporalSurfaceGpu appendTemporalSurface(const TemporalSurfaceMotion& motion,
                                                                             glm::vec2 correction, size_t boneCount,
                                                                             std::vector<float>& palettes);

/** @brief Entity-owned, derived/local/transient transform history.
 * @ownership Contains values only. Entity destruction, world restore and component
 * replacement discard history. Copying starts empty; moving preserves relocation.
 * @thread Render thread only; no callbacks. No structural ECS mutations.
 */
class TemporalObjectHistory {
public:
    TemporalObjectHistory() = default;
    TemporalObjectHistory(const TemporalObjectHistory&) {}
    TemporalObjectHistory& operator=(const TemporalObjectHistory&) {
        stamp_      = {};
        transforms_ = {};
        surfaces_.clear();
        return *this;
    }
    TemporalObjectHistory(TemporalObjectHistory&&)            = default;
    TemporalObjectHistory& operator=(TemporalObjectHistory&&) = default;

    /** @brief Capture once per frame; repeated part draws reuse the same prior transform.
     * @param stamp View owner, invalidation epoch and monotonic frame supplied by the resolver.
     * @param model Current model transform, copied during this call.
     * @return Owning snapshots; valid only after consecutive frames in the same epoch.
     */
    [[nodiscard]] TemporalTransforms sample(TemporalFrameStamp stamp, const glm::mat4& model) {
        if (stamp.owner != 0 && stamp.owner == stamp_.owner && stamp.epoch == stamp_.epoch &&
            stamp.frame == stamp_.frame) {
            transforms_.current = model;
            return transforms_;
        }
        const bool consecutive = stamp.owner != 0 && stamp.owner == stamp_.owner && stamp.epoch == stamp_.epoch &&
                                 stamp.frame > 0 && stamp_.frame == stamp.frame - 1;
        transforms_.previous   = consecutive ? transforms_.current : model;
        transforms_.current    = model;
        transforms_.valid      = consecutive;
        stamp_                 = stamp;
        return transforms_;
    }

    /** @brief Snapshot this surface's palette and prepare matrix reprojection.
     * @param stamp Resolver continuity stamp.
     * @param model Current model transform.
     * @param previousViewProj Previous view's projection, including its jitter.
     * @param geometryGeneration Globally unique Mesh upload generation; zero rejects history.
     * @param palette Current packed bone matrices, borrowed for this call.
     * @return Matrix values and a palette borrow valid until this object's next surface update.
     * @cost Copies bone matrices per visible surface/frame; retains capacity between frames.
     */
    [[nodiscard]] TemporalSurfaceMotion sampleSurface(TemporalFrameStamp stamp, const glm::mat4& model,
                                                      const glm::mat4& previousViewProj, uint64_t geometryGeneration,
                                                      std::span<const float> palette) {
        const auto transforms = sample(stamp, model);
        // Retire old geometry values, never resolve or retain a Mesh address.
        std::erase_if(surfaces_, [&](const Surface& surface) {
            return surface.stamp.owner != stamp.owner || surface.stamp.epoch != stamp.epoch ||
                   surface.stamp.frame + 1 < stamp.frame;
        });
        auto it = std::find_if(surfaces_.begin(), surfaces_.end(),
                               [&](const Surface& surface) { return surface.geometry == geometryGeneration; });
        if (it == surfaces_.end()) {
            surfaces_.emplace_back();
            it           = surfaces_.end() - 1;
            it->geometry = geometryGeneration;
        }
        if (it->stamp.frame != stamp.frame || it->stamp.owner != stamp.owner || it->stamp.epoch != stamp.epoch) {
            it->valid = geometryGeneration != 0 && transforms.valid && it->stamp.owner == stamp.owner &&
                        it->stamp.epoch == stamp.epoch && it->stamp.frame + 1 == stamp.frame &&
                        it->current.size() == palette.size();
            it->previous.swap(it->current);
            it->current.assign(palette.begin(), palette.end());
            it->stamp = stamp;
        }
        return {previousViewProj * transforms.previous, previousViewProj * transforms.current, it->previous, true,
                it->valid};
    }

private:
    struct Surface {
        uint64_t           geometry = 0;
        TemporalFrameStamp stamp{};
        std::vector<float> previous, current;
        bool               valid = false;
    };
    TemporalFrameStamp   stamp_{};
    TemporalTransforms   transforms_{};
    std::vector<Surface> surfaces_;
};

/** @brief One resolver's temporal continuity; no retained entity or component addresses.
 * @thread Render thread only, except independent construction is thread safe.
 * @ownership Owns only counters. Consumers own their transient history components.
 */
class EVENGINE_API_BACKENDS TemporalHistoryClock {
public:
    /** @brief Allocate a process-unique resolver epoch; no world references are retained. */
    TemporalHistoryClock();
    TemporalHistoryClock(const TemporalHistoryClock&)            = delete;
    TemporalHistoryClock& operator=(const TemporalHistoryClock&) = delete;
    /** @brief Current immutable stamp, valid until advance or invalidate. */
    TemporalFrameStamp stamp() const { return stamp_; }
    /** @brief Retire one successfully resolved frame. */
    void advance() { ++stamp_.frame; }
    /** @brief Reject all prior object samples without traversing the world. */
    void invalidate() { ++stamp_.epoch; }
    /** @brief Select a camera using its owned continuity marker.
     * @param camera Borrowed for this call only; updated to the current frame.
     * @return Whether the camera was also selected in the preceding frame.
     */
    [[nodiscard]] TemporalContinuity selectCamera(TemporalCameraHistory& camera) {
        const bool continuous = camera.owner == stamp_.owner && camera.selection == selection_ &&
                                (camera.frame == stamp_.frame || camera.frame + 1 == stamp_.frame);
        if (!continuous) ++selection_;
        camera.owner     = stamp_.owner;
        camera.frame     = stamp_.frame;
        camera.selection = selection_;
        return continuous ? TemporalContinuity::Continuous : TemporalContinuity::Discontinuous;
    }

private:
    TemporalFrameStamp stamp_{};
    uint64_t           selection_ = 0;
};

}  // namespace eve::graphics
