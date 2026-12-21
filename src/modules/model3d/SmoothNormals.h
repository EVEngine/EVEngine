#pragma once

struct aiMesh;

namespace eve::model3d::detail {
/** @brief Outcome of the optional post-decode smoothing pass. */
enum class SmoothStatus { Applied, NoSurface, InvalidGeometry };

/** @brief Rebuild corner-angle weighted normals without changing vertex or face indices.
 * @param mesh Mutable CPU mesh before GPU upload.
 * @return Only Applied changes the mesh.
 */
SmoothStatus smoothNormals(aiMesh &mesh);
}  // namespace eve::model3d::detail
