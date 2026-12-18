#pragma once

#include "common/Result.h"

#include <array>
#include <functional>

namespace eve::model3d {
class ModelData;
}

namespace eve::physics {

class Body3D;
class Shape3D;

enum class ModelColliderMode { StaticMesh, ConvexHull };

struct ModelColliderRecipe {
    ModelColliderMode    mode            = ModelColliderMode::StaticMesh;
    int                  meshIndex       = 0;
    int                  maxHullVertices = 64;
    std::array<float, 3> scale{1.f, 1.f, 1.f};
};

/**
 * @brief Attach a collider from one decoded mesh in mesh-local coordinates.
 * @ownership Borrows the model and body for this call. The returned Shape3D follows
 *            the same ownership and lifetime rules as Body3D::newTriangleMeshShape.
 * @thread Call at a safe mutation point on the thread owning both the model and physics world.
 * @reentrancy Invokes no user callbacks.
 * @cost Copies source geometry and builds a BVH or convex hull. Use at setup time,
 *       and budget work by source size rather than calling each frame.
 * @note Available when the physics and model3d modules are both enabled.
 */
[[nodiscard]] EVENGINE_API_WORLD Result<std::reference_wrapper<Shape3D>> createModelCollider(
    Body3D& body, const model3d::ModelData& model, const ModelColliderRecipe& recipe);

}  // namespace eve::physics
