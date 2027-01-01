#pragma once
#include "common/Export.h"


#include "editing/EditingResult.h"

namespace eve::graphics {
class Graphics;
class Mesh;
}
namespace eve::procgen {
class Heightmap;
}

namespace eve::procgen_graphics_editing {

/**
 * @brief Build a heightmap preview mesh through the linked Graphics module.
 * @param heightmap Borrowed source heightmap used only for this call.
 * @param cellSize Finite and non-zero horizontal spacing.
 * @param heightScale Vertical scale.
 * @param smoothNormals Whether to share vertices and derive gradient normals.
 * @return Applied with a newly allocated mesh owned by the caller, or a structured failure.
 * @thread Render-thread only.
 */
[[nodiscard]] EVENGINE_API_ORCHESTRATION editing::Result<graphics::Mesh*> createHeightmapMesh(
    procgen::Heightmap* heightmap, float cellSize, float heightScale, bool smoothNormals);
/**
 * @brief Replace preview vertices and indices without replacing the mesh identity.
 * @param mesh Borrowed mesh mutated during this call.
 * @param graphics Borrowed graphics backend owning mesh.
 * @param heightmap Borrowed source heightmap.
 * @param cellSize Finite and non-zero horizontal spacing.
 * @param heightScale Vertical scale.
 * @param smoothNormals Whether to derive shared gradient normals.
 * @return Applied, or a structured validation/backend failure.
 * @thread Render-thread only.
 * @cost Rebuilds and uploads all vertex and triangle data per preview update.
 */
[[nodiscard]] EVENGINE_API_ORCHESTRATION editing::Result<void> updateHeightmapMesh(graphics::Mesh*     mesh,
                                                                                   graphics::Graphics* graphics,
                                                                                   procgen::Heightmap* heightmap,
                                                                                   float cellSize, float heightScale,
                                                                                   bool smoothNormals);

}  // namespace eve::procgen_graphics_editing
