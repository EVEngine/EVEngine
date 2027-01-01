#pragma once

/** @file HexMapModule.h @brief Script-facing hex map module: one editable map plus its chunk meshes. */

#include "common/AsyncTask.h"
#include "common/Module.h"
#include "common/Result.h"
#include "hexmap/HexMap.h"
#include "hexmap/HexMapMesh.h"
#include "hexmap/HexSearch.h"
#include "hexmap/HexSerializer.h"
#include "hexmap/HexSphereMap.h"
#include "hexmap/HexTerrainBake.h"
#include "hexmap/HexUnits.h"
#include "hexmap/HexVisibility.h"

#include <cstdint>
#include <vector>

namespace eve::graphics {
class Graphics;
class Mesh;
}  // namespace eve::graphics

namespace eve::hexmap {

/**
 * @brief Owns the active hex map and the GPU meshes generated from it.
 *
 * The module exposes exactly one editable map to scripts (the reference
 * hex-map editor also edits a single grid). `newGrid` replaces it and releases
 * the meshes generated from the previous map.
 *
 * Ownership and lifetime:
 * - The module owns `HexMap` and every `graphics::Mesh` it created.
 * - `chunkMeshAt` returns a borrowed mesh; a `Renderable3D` may reference it
 *   only while this module is alive and the grid has not been replaced.
 * - `releaseMeshes` must be called with the same `Graphics` device that created
 *   the meshes, before that device is destroyed.
 *
 * Thread affinity: main/render thread only; no callbacks are invoked and no
 * lock is held across an external call.
 */
class EVENGINE_API_WORLD HexMapModule : public Module {
public:
    Module_REG(HexMapModule);

    /** @brief Search with captured terrain, movement rules and occupancy. Indices refer to that grid.
     * @thread Map owner thread. The worker owns the copies and its scratch context. No callbacks.
     * @cost Copies the map and unit registry per request. Amortize over long routes.
     */
    [[nodiscard]] Result<AsyncTask<HexPath>> findPathAsync(HexCoordinates from, HexCoordinates to) const;

    /** @brief Constructs an empty module with no map and no meshes. */
    HexMapModule();
    /** @brief Destructor; GPU meshes must already have been released. */
    ~HexMapModule() override;

    /**
     * @brief Replaces the active grid and releases the meshes of the previous one.
     *
     * @param gfx Graphics device used to release previously created meshes.
     * @param cellCountX Columns; must be a positive multiple of the chunk size.
     * @param cellCountZ Rows; must be a positive multiple of the chunk size.
     * @param seed Deterministic seed for the cell noise field.
     * @return Success, or InvalidArgument for an unsupported size.
     * @cost Releases every owned mesh and allocates `cellCountX * cellCountZ` cells;
     *       proportional to the map area, amortized over a whole-map rebuild.
     */
    [[nodiscard]] Result<void> newGrid(graphics::Graphics* gfx, std::int32_t cellCountX, std::int32_t cellCountZ,
                                       std::uint32_t seed);

    /**
     * @brief Rebuilds every chunk surface currently marked dirty.
     *
     * @param gfx Graphics device that owns the chunk meshes.
     * @return Number of chunk surfaces that were (re)generated.
     * @cost One CPU mesh build plus one vertex-buffer update per dirty surface.
     */
    std::int32_t rebuildDirtyChunks(graphics::Graphics* gfx);

    /**
     * @brief Rebuilds all surfaces of one chunk.
     *
     * @param gfx Graphics device that owns the chunk meshes.
     * @param chunkIndex Chunk to regenerate.
     * @return Number of surfaces that produced geometry.
     * @cost One CPU mesh build plus one vertex-buffer update per surface.
     */
    std::int32_t rebuildChunk(graphics::Graphics* gfx, std::int32_t chunkIndex);

    /**
     * @brief Borrowed GPU mesh of one chunk surface.
     *
     * @param chunkIndex Chunk index in `[0, chunkCount())`.
     * @param surface Surface stream to query.
     * @return The mesh, or null when that surface has no geometry or was never built.
     * @ownership Borrowed; the module retains ownership until `releaseMeshes`.
     */
    [[nodiscard]] graphics::Mesh* chunkMeshAt(std::int32_t chunkIndex, HexSurface surface) const;

    /**
     * @brief Releases every mesh owned by the module.
     * @param gfx Device that created them; null releases nothing.
     * @note The script must call this before the grid is replaced by a different
     *       device or before shutdown; `newGrid` only releases through itself.
     */
    void releaseMeshes(graphics::Graphics* gfx);

    /** @brief The active map. */
    [[nodiscard]] const HexMap& map() const noexcept { return map_; }
    /** @brief The active map (mutable, for internal build steps). */
    [[nodiscard]] HexMap& map() noexcept { return map_; }
    /** @brief Whether a grid has been created. */
    [[nodiscard]] bool hasGrid() const noexcept { return !map_.empty(); }

    // --- spherical map ------------------------------------------------------

    /**
     * @brief Replaces the spherical map and releases the meshes of the previous one.
     *
     * The sphere is a second, independent world alongside the flat grid: it shares the
     * module's device and its cell record types, but neither the flat map nor its
     * meshes are touched, so a script may hold both without one invalidating the other.
     *
     * @param gfx Device used to release the previously created sphere meshes; required.
     * @param subdivision Topology level in `[0, kMaxHexSphereSubdivision]`.
     * @param radius Sphere radius in world units; must be finite and positive.
     * @param seed Deterministic seed for the sphere's noise field.
     * @return Success, or InvalidArgument for a missing device or a bad shape.
     * @cost Releases the previous sphere meshes and rebuilds the whole topology.
     */
    [[nodiscard]] Result<void> newSphere(graphics::Graphics* gfx, std::int32_t subdivision, float radius,
                                         std::uint32_t seed);

    /**
     * @brief Rebuilds the whole-sphere terrain and ocean meshes from the current cells.
     *
     * @param gfx Device that owns the sphere meshes; required.
     * @return Success, or InvalidArgument when there is no sphere or no device.
     * @cost One CPU mesh build plus one GPU upload per stream; proportional to the cell
     *       count, so build it after a batch of edits rather than after each one.
     */
    [[nodiscard]] Result<void> rebuildSphere(graphics::Graphics* gfx);

    /**
     * @brief Releases every mesh owned by the spherical map.
     * @param gfx Device that created them; null releases nothing.
     */
    void releaseSphereMeshes(graphics::Graphics* gfx) noexcept;

    /** @brief The active spherical map. */
    [[nodiscard]] const HexSphereMap& sphere() const noexcept { return sphere_; }
    /** @brief The active spherical map (mutable, for internal build steps). */
    [[nodiscard]] HexSphereMap& sphere() noexcept { return sphere_; }
    /**
     * @brief Borrowed GPU terrain mesh of the sphere.
     * @ownership Borrowed; the module retains ownership until `releaseSphereMeshes`.
     * @nullable Yes; null before the first build or when the sphere has no cells.
     */
    [[nodiscard]] graphics::Mesh* sphereTerrainMesh() const noexcept { return sphereTerrain_; }
    /**
     * @brief Borrowed GPU ocean mesh of the sphere, or null when nothing is flooded.
     * @ownership Borrowed; the module retains ownership until `releaseSphereMeshes`.
     * @nullable Yes.
     */
    [[nodiscard]] graphics::Mesh* sphereWaterMesh() const noexcept { return sphereWater_; }

    /** @brief Fog-of-war counters of the active map. */
    [[nodiscard]] HexVisibility& visibility() noexcept { return visibility_; }
    /** @brief Units of the active map. */
    [[nodiscard]] HexUnitRegistry& units() noexcept { return units_; }
    /** @brief Search scratch sized to the active map. */
    [[nodiscard]] HexSearchContext& scratch() noexcept { return scratch_; }

    /**
     * @brief Replaces the active grid with an already-decoded map.
     *
     * Stages units, visibility and search scratch against the decoded grid first.
     * A rejected restore leaves the current grid, units and borrowed meshes valid.
     * After success the previous meshes are released. Consumers must rebuild dirty
     * chunks and bind the new meshes before drawing.
     *
     * @param gfx Device that owns the current meshes; required.
     * @param restored Decoded candidate grid. Validation may update its visibility
     * latches; the module moves it into service only on success.
     * @param units Synchronously borrowed unit states to restore on the adopted grid.
     * @return Success, or InvalidArgument when the device or unit states are invalid.
     * @cost Releases every owned mesh and allocates the derived state for the new grid.
     */
    [[nodiscard]] Result<void> adoptGrid(graphics::Graphics* gfx, HexMap&& restored,
                                         const std::vector<HexUnitState>& units);

    /**
     * @brief Re-sizes the search scratch to the active map.
     * @cost Proportional to the cell count; called by `newGrid` and by load.
     */
    void syncScratch();

    /**
     * @brief Apply a procgen planar terrain bake and drop every unit.
     *
     * The grid is rebuilt from the bake's size and seed first, because terrain
     * perturbation has to match the generation seed; that releases every mesh,
     * unit and visibility counter of the previous grid. The caller must rebuild
     * every chunk afterwards and place new units: a generated map has **no
     * explored cells**, so nothing is visible until a unit grants vision.
     *
     * @param gfx Device that owns the current meshes; required.
     * @param bake Planar bake produced by `procgen.generateHexTerrain`.
     * @return Success, or InvalidArgument when there is no device, or a failure
     *         forwarded from apply.
     * @cost Releases every owned mesh and allocates the whole grid.
     */
    [[nodiscard]] Result<void> applyTerrain(graphics::Graphics* gfx, const HexTerrainBake& bake);

    /**
     * @brief Apply a procgen sphere terrain bake and rebuild both meshes.
     *
     * The live topology must already exist (`newSphere`) and match the bake.
     * Units are not part of the spherical map. GPU meshes are rebuilt here
     * because the sphere is a single pair of streams rather than dirty chunks.
     *
     * @param gfx Device that owns the sphere meshes; required.
     * @param bake Sphere bake produced by `procgen.generateHexSphere`.
     * @return Success, InvalidArgument when there is no sphere or no device, or
     *         the apply/rebuild failure.
     */
    [[nodiscard]] Result<void> applySphereTerrain(graphics::Graphics* gfx, const HexTerrainBake& bake);

private:
    [[nodiscard]] std::int32_t meshSlot(std::int32_t chunkIndex, HexSurface surface) const noexcept;
    void                       clearMeshSlots() noexcept;

    HexMap                       map_{};
    std::vector<graphics::Mesh*> meshes_{};
    std::vector<std::uint8_t>    meshPopulated_{};
    HexSearchContext             scratch_{};
    HexVisibility                visibility_{};
    HexUnitRegistry              units_{};

    HexSphereMap    sphere_{};
    graphics::Mesh* sphereTerrain_ = nullptr;
    graphics::Mesh* sphereWater_   = nullptr;
};

}  // namespace eve::hexmap
