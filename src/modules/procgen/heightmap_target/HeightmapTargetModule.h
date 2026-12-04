#pragma once
#include "common/Export.h"


#include "common/Module.h"
#include "common/Result.h"

#include <memory>
#include <string>

namespace eve::editor {
class EditorSession;
}
namespace eve::graphics {
class Graphics;
class Mesh;
}  // namespace eve::graphics
namespace eve::procgen {
class Heightmap;
}
namespace eve::procgen_editing {
class HeightmapTarget;
}

namespace eve::heightmap_target {

/** @brief World-space cell spacing stored in the restored terrain document. */
struct TerrainDocumentSpacing {
    float spacingX = 1.0F;
    float spacingZ = 1.0F;
};

/** @brief Script-facing composition module for live heightmap editing targets. */
class EVENGINE_API_EDITORS HeightmapTargetModule final : public Module {
public:
    Module_REG(HeightmapTargetModule);

    /** @brief Create an independently owned adapter over a borrowed heightmap. */
    [[nodiscard]] std::unique_ptr<procgen_editing::HeightmapTarget> newTarget(std::string         id,
                                                                              procgen::Heightmap* heightmap) const;
    /** @brief Bind a native target, or clear the binding when @p target is null.
     * @ownership Session retains a borrow; the caller clears it before destroying the target.
     * @lifetime The caller keeps the session alive throughout this call.
     * @return Applied or a structured failure preserving the previous binding.
     * @thread Owner thread; may invoke native rollback code through the session.
     */
    [[nodiscard]] Result<void> bind(editor::EditorSession* session, procgen_editing::HeightmapTarget* target) const;
    /** @brief Apply a circular edit and return the changed cell count or a diagnostic.
     * @ownership The heightmap is a caller-owned borrow, valid only during this call.
     * @thread Heightmap owner thread; no callbacks.
     * @cost Proportional to the clipped brush area.
     */
    [[nodiscard]] Result<int> applyBrush(procgen::Heightmap* heightmap, float centerX, float centerY, float radius,
                                         float strength) const;
    /** @brief Create a flat-shaded preview mesh, or return a diagnostic.
     * @ownership Heightmap is borrowed for this call. Graphics owns the returned mesh.
     * @lifetime The returned borrow is valid until Graphics releases the mesh or retires.
     * @thread Render thread; no callbacks.
     * @cost Full grid rebuild and upload at preview creation.
     */
    [[nodiscard]] Result<graphics::Mesh*> newMesh(procgen::Heightmap* heightmap, float cellSize,
                                                  float heightScale) const;
    /** @brief Update a flat-shaded preview mesh, or return a diagnostic.
     * @ownership All pointers are borrowed for this render-thread call. Graphics owns the mesh.
     * @cost Full grid rebuild and upload; retains mesh identity.
     */
    [[nodiscard]] Result<void> updateMesh(graphics::Mesh* mesh, graphics::Graphics* graphics,
                                          procgen::Heightmap* heightmap, float cellSize, float heightScale) const;
    /** @brief Create a smooth-normal preview mesh with the ownership and cost of newMesh. */
    /** @ownership Heightmap is borrowed for this call. Graphics owns the returned mesh. @thread Render thread. */
    [[nodiscard]] Result<graphics::Mesh*> newSmoothMesh(procgen::Heightmap* heightmap, float cellSize,
                                                        float heightScale) const;
    /** @brief Update a smooth-normal preview mesh with the ownership and cost of updateMesh. */
    /** @ownership Pointers are borrowed for this call. Graphics owns the mesh. @thread Render thread. */
    [[nodiscard]] Result<void> updateSmoothMesh(graphics::Mesh* mesh, graphics::Graphics* graphics,
                                                procgen::Heightmap* heightmap, float cellSize, float heightScale) const;
    /** @brief Encode an editable heightmap as the versioned terrain editor JSON document. */
    [[nodiscard]] Result<std::string> encodeDocument(const procgen::Heightmap* heightmap, float spacingX,
                                                     float spacingZ) const;
    /** @brief Atomically replace height samples from a validated terrain editor JSON document.
     * @return The document's owning spacing values for the caller's terrain placement, or a diagnostic.
     * @ownership The caller owns the destination heightmap; it is borrowed only for this call.
     * @thread Heightmap owner thread; no callbacks.
     * @cost Parses and validates the full document before publishing any samples.
     */
    [[nodiscard]] Result<TerrainDocumentSpacing> decodeDocument(const std::string&  json,
                                                                procgen::Heightmap* heightmap) const;
};

}  // namespace eve::heightmap_target
