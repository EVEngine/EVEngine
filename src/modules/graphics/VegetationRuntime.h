#pragma once

#include <glm/vec3.hpp>
#include <memory>
#include <span>
#include "common/Export.h"
#include "common/Result.h"
#include "common/RuntimeHandle.h"
#include "common/Value.h"

namespace eve::graphics {
class VegetationField;
class IResourceFactory;
struct VegetationGpuFieldSet;
struct VegetationGpuRuntime;
struct VegetationWindState;
struct PbrSurface;
struct VegetationAtlas;

struct VegetationInteractorTag;
/** @brief Process-local, scene-qualified interaction identity; never persist across reload. */
struct VegetationInteractorHandle {
    uint64_t                               owner = 0;
    RuntimeHandle<VegetationInteractorTag> local;
};

/** @brief Copied world-space vertical capsule; position is the bottom, height includes both caps.
 * Velocity is m/s; radius is also the influence radius. Layers select bits 0..8.
 */
struct VegetationInteractor {
    glm::vec3 position{0.f}, velocity{0.f};
    float     radius = .8f, height = 1.8f, strength = 1.f;
    uint16_t  layers = 1;
};

/** @brief Scene-owned vegetation simulation and render preparation, without an ECS or weather dependency.
 * Single writer on the graphics thread, non-reentrant, no callbacks. Owns its authoritative field and
 * transient response grid. Immutable field reads are allowed only while no mutation runs.
 * The resource factory passed to prepareFrame must outlive this object and its release; draws borrowing
 * fields/surfaces must end before release/destruction. Destruction releases GPU resources on the owner thread.
 * Inputs are copied; actor destruction withdraws its handle, scene destruction invalidates all handles.
 * Reload rebuilds registrations; neither handles nor response grids are persistent asset state.
 */
class EVENGINE_API_BACKENDS VegetationRuntime final {
public:
    /** @brief Create an independent scene with an initially calm wind and 64x64, 16m-wide interaction slice. */
    VegetationRuntime();
    /** @brief Release owned GPU resources; the borrowed factory must still exist. */
    ~VegetationRuntime();
    VegetationRuntime(const VegetationRuntime&)            = delete;
    VegetationRuntime& operator=(const VegetationRuntime&) = delete;
    /** @brief Borrow the sole field authority until destruction; snapshots omit transient response. */
    [[nodiscard]] const VegetationField& field() const noexcept;
    /** @brief Replace static asset state atomically; runtime wind and interactions remain scene-owned. */
    [[nodiscard]] Result<void> restoreField(const Value& document);
    /** @brief Copy a native nine-layer imported manager projection into the sole field authority.
     * All atlases must match the configured grid; static definitions are replaced, transient responses survive.
     * @return InvalidArgument/Failed without mutation, or success. Owner thread only; no callbacks.
     * @cost Linear copy and validation in four channels times nine layers times grid area; only after authoring
     * changes.
     */
    [[nodiscard]] Result<void> replaceBakedFields(std::span<const VegetationAtlas, 9> layers);
    /** @brief Configure the root-sampling X/Z slice; clears responses, preserves live sources.
     * @param center World-space slice center; Y is the capsule sampling height.
     * @param extent Positive half bounds; width/height must be 4..256. Call before rendering or after release.
     * @return InvalidArgument/Conflict without mutation, or success.
     * @cost Linear allocation in nine layers times grid area; amortize over a scene lifetime.
     */
    [[nodiscard]] Result<void> configure(glm::vec3 center, glm::vec3 extent, uint32_t width, uint32_t height);
    /** @brief Select manual wind; finite horizontal direction and strength in [0,1.2], smoothed by advance. */
    [[nodiscard]] Result<void> setWind(glm::vec3 direction, float strength);
    /** @brief Select externally supplied weather wind; 0deg = +Z, 90deg = -X, strength=clamp(m/s / 12,0,1.2).
     * Weather is borrowed by the caller only; setWind explicitly switches back to manual mode.
     */
    [[nodiscard]] Result<void> setWeatherWind(float metersPerSecond, float degrees);
    /** @brief True when the last accepted wind command selected weather input. */
    [[nodiscard]] bool isWeatherWind() const noexcept;
    /** @brief Immutable shared TreeWind/GrassWind snapshot, valid until the next mutation. */
    [[nodiscard]] const VegetationWindState& wind() const noexcept;
    /** @brief Simulation seconds supplied through advance; no wall clock is read. */
    [[nodiscard]] double time() const noexcept;
    /** @brief Copy a source and return a scene-qualified generation handle; at most 64 live sources. */
    [[nodiscard]] Result<VegetationInteractorHandle> registerInteractor(const VegetationInteractor& source);
    /** @brief Replace copied source input; stale/foreign handles fail without mutation. No path sweep on teleport. */
    [[nodiscard]] Result<void> updateInteractor(VegetationInteractorHandle handle, const VegetationInteractor& source);
    /** @brief Invalidate a source immediately; its already published displacement decays with damped rebound. */
    [[nodiscard]] Result<void> withdrawInteractor(VegetationInteractorHandle handle);
    /** @brief Integrate explicit dt in [0,1] seconds after actor motion; failures preserve published state.
     * Uses an analytic damped spring per texel, stable source order and bounded displacement.
     * @cost Linear in active sources times affected grid cells plus response grid area; call once per simulation frame.
     */
    [[nodiscard]] Result<void> advance(float dt);
    /** @brief Bake/publish before drawing; initial upload creates four atlases, subsequent frames reuse Motion storage.
     * @param factory Borrowed graphics-thread resource owner; must remain identical until release.
     * @param surface Valid source material, replaced only after successful preparation. Textures remain factory-owned.
     * Static field replacement invalidates older surface texture borrows; prepare every consuming material before
     * drawing.
     * @return Failure keeps the previous surface and publication usable; CPU simulation can be retried independently.
     * @cost Initial preparation scales with four nine-layer atlases; later uploads cover the changed Motion rectangle.
     */
    [[nodiscard]] Result<void> prepareFrame(IResourceFactory& factory, PbrSurface& surface);
    /** @brief Borrow published fields; contents change on prepareFrame, textures expire on static replacement/release.
     */
    [[nodiscard]] const VegetationGpuFieldSet& gpuFields() const noexcept;
    /** @brief Release owned textures; failed releases remain owned for retry. Does not reset simulation. */
    [[nodiscard]] Result<void> release();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
}  // namespace eve::graphics
