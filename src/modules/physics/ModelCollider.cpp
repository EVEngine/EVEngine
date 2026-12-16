#if defined(EVE_PHYSICS_HAS_MODEL3D)

#include "physics/ModelCollider.h"

#include "common/Exception.h"
#include "model3d/ModelData.h"
#include "physics/Body3D.h"

#include <cmath>
#include <vector>

namespace eve::physics {

Result<std::reference_wrapper<Shape3D>> createModelCollider(Body3D& body, const model3d::ModelData& model,
                                                            const ModelColliderRecipe& recipe) {
    const auto invalid = [](const char* message) {
        return Result<std::reference_wrapper<Shape3D>>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, message, "physics.createModelCollider"));
    };
    if (!body.isValid()) return invalid("Collider target body has been destroyed");
    if (recipe.meshIndex < 0 || recipe.meshIndex >= model.getMeshCount())
        return invalid("Model collider requires a valid mesh index");

    const bool staticMesh = recipe.mode == ModelColliderMode::StaticMesh;
    if (!staticMesh && recipe.mode != ModelColliderMode::ConvexHull) return invalid("Unknown model collider mode");
    if (staticMesh && body.getType() != "static") return invalid("Triangle mesh colliders require a static body");
    if (!staticMesh && (recipe.maxHullVertices < 4 || recipe.maxHullVertices > 254))
        return invalid("Convex hull vertex budget must be between 4 and 254");

    int negativeAxes = 0;
    for (float axis : recipe.scale) {
        if (!std::isfinite(axis) || axis == 0.f) return invalid("Collider scale must be finite and non-zero");
        if (axis < 0.f) ++negativeAxes;
    }

    try {
        const int vertexCount = model.getVertexCount(recipe.meshIndex);
        const int faceCount   = staticMesh ? model.getFaceCount(recipe.meshIndex) : 0;
        if (vertexCount < (staticMesh ? 3 : 4) || vertexCount > (staticMesh ? 1000000 : 100000) ||
            (staticMesh && (faceCount < 1 || faceCount > 2000000)))
            return invalid("Model mesh is outside the supported collider geometry limits");

        std::vector<float> vertices;
        vertices.reserve(static_cast<size_t>(vertexCount) * 3);
        for (int vertex = 0; vertex < vertexCount; ++vertex) {
            for (int axis = 0; axis < 3; ++axis) {
                const float coordinate = model.getVertexPosition(recipe.meshIndex, vertex, axis) * recipe.scale[axis];
                if (!std::isfinite(coordinate)) return invalid("Model collider contains a non-finite coordinate");
                vertices.push_back(coordinate);
            }
        }

        std::vector<int32_t> indices;
        indices.reserve(static_cast<size_t>(faceCount) * 3);
        const bool mirrored = negativeAxes % 2 != 0;
        for (int face = 0; face < faceCount; ++face) {
            indices.push_back(model.getFaceVertexIndex(recipe.meshIndex, face, 0));
            indices.push_back(model.getFaceVertexIndex(recipe.meshIndex, face, mirrored ? 2 : 1));
            indices.push_back(model.getFaceVertexIndex(recipe.meshIndex, face, mirrored ? 1 : 2));
        }

        auto* shape = staticMesh ? body.newTriangleMeshShape(vertices, indices)
                                 : body.newConvexHullShape(vertices, recipe.maxHullVertices);
        if (!shape) return invalid("Physics did not create the model collider");
        return Result<std::reference_wrapper<Shape3D>>::success(std::ref(*shape));
    } catch (const Exception& error) {
        return invalid(error.what());
    }
}

}  // namespace eve::physics

#endif
