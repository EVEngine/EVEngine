#pragma once

#include <cstdint>
#include <optional>
#include "common/Export.h"


#include "animation/AnimMath.h"
#include "common/Result.h"

#include <array>
#include <memory>
#include <string>
#include <vector>

namespace eve::model3d {
class ModelData;
}

namespace eve::graphics {
class Graphics;
class Mesh;
}  // namespace eve::graphics

namespace eve::animation {

class AnimSkeleton;
class AnimPose;

/** @brief Owned native streams for constructing a skin outside the model importer. */
struct AnimSkinStreamData {
    int vertexCount = 0;
    std::vector<float> bindPositions;
    std::vector<float> bindNormals;
    std::vector<int> skeletonBones;
    std::vector<std::string> boneNames;
    std::vector<std::array<float, 16>> inverseBindMatrices;
    std::vector<int> vertexSkinJoints;
    std::vector<float> vertexWeights;
    std::optional<std::uint64_t>       topologyFingerprint;
};

/**
 * @brief CPU linear-blend skinning binding for one mesh against an AnimSkeleton.
 *
 * Built from Assimp skin data on ModelData (bone names, inverse-bind matrices,
 * per-vertex weights). Call skinPositions() after AnimPose::computeWorld().
 *
 * Script type: `AnimSkin`.
 */
class EVENGINE_API_WORLD AnimSkin {
public:
    static constexpr int kMaxInfluences = 4;

    /** @brief Anim skin. */
    AnimSkin()  = default;
    /** @brief Anim skin. */
    ~AnimSkin() = default;

    AnimSkin(const AnimSkin&)            = delete;
    AnimSkin& operator=(const AnimSkin&) = delete;

    /**
     * @brief Build skin binding for meshIndex on model, mapping bone names onto skeleton.
     * Throws if the mesh has no bones or no bone names match the skeleton.
     * Returned pointer is owned by the caller / script GC.
     */
    static AnimSkin* fromModel(const model3d::ModelData* model, int meshIndex, const AnimSkeleton* skeleton);

    /**
     * @brief Construct a caller-owned skin from validated native streams.
     * @param streams Moved bind geometry, joint identities, inverse binds and four influences per vertex.
     * @return Owned skin or a structured diagnostic; no partial skin is published.
     * @thread Synchronous CPU operation. The returned skin has caller-selected thread affinity.
     */
    [[nodiscard]] static Result<std::unique_ptr<AnimSkin>> fromStreams(AnimSkinStreamData streams);

    /**
     * @brief Copy the CPU bind geometry, influences and skeleton mapping.
     * @return A caller-owned independent skin with empty pose and palette caches.
     * @ownership Caller owns the returned skin.
     * @thread Serialize with writes to this skin. The new skin has caller-selected thread affinity.
     * @cost Copies every vertex and joint once; reuse the returned skin across poses.
     * @throws std::bad_alloc if storage allocation fails.
     */
    [[nodiscard]] std::unique_ptr<AnimSkin> cloneBinding() const;

    int getVertexCount() const { return vertexCount_; }
    /** @brief Returns the bone count. */
    int getBoneCount() const { return static_cast<int>(skeletonBone_.size()); }
    /** @brief Returns the influence count. */
    int getInfluenceCount() const { return kMaxInfluences; }

    /** @brief Skeleton bone index used by skin joint i (-1 if unused). */
    int         getSkeletonBone(int skinBoneIndex) const;
    /** @brief Returns the skin bone name. */
    std::string getSkinBoneName(int skinBoneIndex) const;

    /** @brief Inverse-bind matrix element (column-major, 0..15) for skin joint i. */
    float getInverseBindElement(int skinBoneIndex, int elementIndex) const;

    /**
     * @brief Build and cache the column-major skinning matrix palette for a pose.
     * The palette contains boneWorld * inverseBind and can be uploaded to a GPU
     * storage/uniform buffer without CPU vertex deformation.
     * @return False when pose is null, otherwise true.
     */
    bool updateMatrixPalette(const AnimPose* pose) const;
    /** @brief Cached palette element for one skin bone (elementIndex 0..15). */
    float getMatrixPaletteElement(int skinBoneIndex, int elementIndex) const;
    /** @brief Upload this skin's joint/weight vertex stream to an existing GPU mesh. */
    bool bindGpuMesh(graphics::Graphics* gfx, graphics::Mesh* mesh);
    /** @brief Update a bound GPU mesh's matrix palette from a world-computed pose. */
    bool updateGpuMesh(graphics::Mesh* mesh, const AnimPose* pose) const;

    /**
     * @brief Linear-blend skin bind-pose positions into outPosXYZ (vertexCount*3 floats).
     * pose must already have computeWorld(skeleton) applied and match the skeleton
     * used at fromModel time.
     */
    void skinPositions(const AnimPose* pose, float* outPosXYZ) const;

    /**
     * @brief Convenience: skin into a vector sized vertexCount*3.
     * Returns false if pose is null or bone count mismatches.
     */
    bool skinPositionsTo(const AnimPose* pose, std::vector<float>& outPosXYZ) const;

    /**
     * @brief Skin into an internal cache readable via getSkinnedPosition*.
     * Returns false if pose is null or there are no vertices.
     */
    bool updateSkinnedPositions(const AnimPose* pose);

    /** @brief True after a successful updateSkinnedPositions(). */
    bool hasSkinnedPositions() const { return skinnedValid_; }

    /** @brief Cached skinned position component (requires updateSkinnedPositions). */
    float getSkinnedPositionX(int vertexIndex) const;
    /** @brief Returns the skinned position y. */
    float getSkinnedPositionY(int vertexIndex) const;
    /** @brief Returns the skinned position z. */
    float getSkinnedPositionZ(int vertexIndex) const;

    /**
     * @brief Packed skinned positions (xyz, vertexCount*3) as a copy.
     * Empty when updateSkinnedPositions() has not succeeded yet.
     */
    std::vector<float> getSkinnedPositions() const;

    /**
     * @brief Skin the bind-pose normals captured at fromModel with the pose.
     * pose must already have computeWorld(skeleton) applied and match the
     * skeleton used at fromModel time. Returns false when the model mesh has
     * no normals or pose is null.
     */
    bool updateSkinnedNormals(const AnimPose* pose);

    /** @brief True after a successful updateSkinnedNormals(). */
    bool hasSkinnedNormals() const { return skinnedNrmValid_; }

    /** @brief Packed skinned normals (xyz, vertexCount*3) as a copy. */
    std::vector<float> getSkinnedNormals() const;

    /**
     * @brief Skin positions (and normals when available) and write the result
     * back to a GPU mesh in one call. pose must already have computeWorld()
     * applied. The mesh must be built from the same model/mesh this skin was
     * created from, with matching vertex count. Returns false when the
     * backend cannot update in place (e.g. WebGPU) or arguments are invalid.
     */
    bool applyToMesh(graphics::Graphics* gfx, graphics::Mesh* mesh, const AnimPose* pose);

    /** @brief Bind-pose (unskinned) position component for vertex v (0..vertexCount-1). */
    float getBindPositionX(int vertexIndex) const;
    /** @brief Returns the bind position y. */
    float getBindPositionY(int vertexIndex) const;
    /** @brief Returns the bind position z. */
    float getBindPositionZ(int vertexIndex) const;

    /** @brief Influence slot i (0..3) for vertex: skeleton bone index or -1. */
    int   getVertexBone(int vertexIndex, int influenceIndex) const;
    /** @brief Influence slot i (0..3) for vertex: skin-local joint index or -1. */
    int   getVertexSkinJoint(int vertexIndex, int influenceIndex) const;
    /** @brief Returns the vertex weight. */
    float getVertexWeight(int vertexIndex, int influenceIndex) const;

private:
    struct Influence {
        int   bone   = -1;  // index into skeletonBone_ / inverseBind_
        float weight = 0.f;
    };

    [[nodiscard]] bool acceptsPose(const AnimPose* pose) const;
    void requireVertex(int vertexIndex) const;
    void requireSkinBone(int skinBoneIndex) const;

    std::optional<std::uint64_t> topologyFingerprint_;
    int                        vertexCount_ = 0;
    std::vector<float>         bindPos_;       // xyz packed
    std::vector<Influence>     influences_;    // vertexCount_ * kMaxInfluences
    std::vector<int>           skeletonBone_;  // skin joint → skeleton bone
    std::vector<std::string>   skinBoneNames_;
    std::vector<Mat4>          inverseBind_;
    std::vector<float>         bindNrm_;         // xyz packed, may be empty
    std::vector<float>         skinnedPos_;      // xyz packed cache
    std::vector<float>         skinnedNrm_;      // xyz packed cache
    mutable std::vector<Mat4>  skinMatrices_;    // reused per-frame palette scratch
    mutable std::vector<float> normalMatrices_;  // reused 3x3 palette scratch
    mutable bool               matrixPaletteValid_ = false;
    bool                       skinnedValid_    = false;
    bool                       skinnedNrmValid_ = false;
};

}  // namespace eve::animation
