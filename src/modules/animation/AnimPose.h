#pragma once

#include <cstdint>
#include <optional>
#include "common/Export.h"


#include "animation/AnimMath.h"

#include <vector>

namespace eve::animation {

class AnimSkeleton;
class ControlRig;

/** @brief IK effector in pose space (spaceBone == -1) or relative to an input-pose bone. */
struct AnimIKGoal {
    int   spaceBone = -1;
    float x = 0.f, y = 0.f, z = 0.f;
    float qx = 0.f, qy = 0.f, qz = 0.f, qw = 1.f;
    float positionWeight = 1.f, rotationWeight = 0.f;
};

/** @brief Optional pole in the goal's coordinate space and uniform segment extension. */
struct AnimTwoBoneIKOptions {
    bool  usePole = false;
    float poleX = 0.f, poleY = 0.f, poleZ = 0.f;
    float startStretchRatio = 1.f, maxStretchRatio = 1.f;
};

/** @brief Iteration budget and pose-space convergence tolerance for a FABRIK chain. */
struct AnimFabrikOptions {
    int   iterations = 24;
    float tolerance  = .001f;
};

enum class AnimIKStatus { Applied, InvalidInput, DegenerateChain };

/**
 * @brief Evaluated local (and optional world) pose for an AnimSkeleton.
 * Script type: `AnimPose`.
 */
class EVENGINE_API_WORLD AnimPose {
public:
    /** @brief Anim pose. */
    AnimPose() = default;
    /** @brief Anim pose. */
    explicit AnimPose(int boneCount);
    /** @brief Anim pose. */
    ~AnimPose() = default;

    AnimPose(const AnimPose &)            = delete;
    AnimPose &operator=(const AnimPose &) = delete;
    /** @brief Anim pose. */
    AnimPose(AnimPose &&) noexcept        = default;
    /** @brief Operator =. */
    AnimPose &operator=(AnimPose &&) noexcept = default;

    /** @brief Resize. */
    void resize(int boneCount);
    /** @brief Returns the bone count. */
    int getBoneCount() const noexcept { return static_cast<int>(locals_.size()); }

    /** @brief Copies from. */
    void copyFrom(const AnimPose *other);
    /** @brief Blend from. */
    void blendFrom(const AnimPose *a, const AnimPose *b, float t);

    /** @brief Sets the local position. */
    void setLocalPosition(int boneIndex, float x, float y, float z);
    /** @brief Sets the local rotation. */
    void setLocalRotation(int boneIndex, float x, float y, float z, float w);
    /** @brief Sets the local scale. */
    void setLocalScale(int boneIndex, float x, float y, float z);

    /** @brief Returns the local position x. */
    float getLocalPositionX(int boneIndex) const;
    /** @brief Returns the local position y. */
    float getLocalPositionY(int boneIndex) const;
    /** @brief Returns the local position z. */
    float getLocalPositionZ(int boneIndex) const;
    /** @brief Returns the local rotation x. */
    float getLocalRotationX(int boneIndex) const;
    /** @brief Returns the local rotation y. */
    float getLocalRotationY(int boneIndex) const;
    /** @brief Returns the local rotation z. */
    float getLocalRotationZ(int boneIndex) const;
    /** @brief Returns the local rotation w. */
    float getLocalRotationW(int boneIndex) const;
    /** @brief Returns the local scale x. */
    float getLocalScaleX(int boneIndex) const;
    /** @brief Returns the local scale y. */
    float getLocalScaleY(int boneIndex) const;
    /** @brief Returns the local scale z. */
    float getLocalScaleZ(int boneIndex) const;

    /**
     * @brief Compute world transforms from local pose + skeleton hierarchy.
     * World values readable via getWorld* after this call.
     */
    void computeWorld(const AnimSkeleton* skeleton);
    /** @brief Check bone count and any known local-pose topology against a skeleton. */
    [[nodiscard]] bool matchesSkeleton(const AnimSkeleton &skeleton) const noexcept;
    /** @brief Whether world transforms are current for the last evaluated topology. */
    [[nodiscard]] bool hasCurrentWorld() const noexcept { return worldCurrent_; }
    /** @brief Fingerprint recorded by computeWorld(), meaningful when hasCurrentWorld(). */
    [[nodiscard]] std::uint64_t worldTopologyFingerprint() const noexcept { return worldTopologyFingerprint_; }

    /**
     * @brief Rotate a bone so its local +Z axis aims at a world-space target.
     * @param skeleton Skeleton
     * defining the hierarchy.
     * @param boneIndex Bone to rotate.
     * @param targetX World-space target X.

     * * @param targetY World-space target Y.
     * @param targetZ World-space target Z.
     * @param weight Blend
     * weight in [0, 1].
     * @return False when the target is coincident with the bone, otherwise true.
     */
    bool aimBone(const AnimSkeleton* skeleton, int boneIndex, float targetX, float targetY, float targetZ,
                 float weight = 1.f);

    /**
     * @brief Analytically solve a root-mid-tip chain toward a world-space target.
     * @details Preserves segment lengths and the current bend plane, with a deterministic
     * plane for a straight chain. Unreachable targets clamp to the chain's reach;
     * full-weight reachable targets are exact up to float rounding for rigid/uniformly
     * scaled chains. Blends solved local rotations once, then updates world transforms.
     * @param skeleton Skeleton
     * defining the hierarchy.
     * @param rootBone Root joint index.
     * @param midBone Middle joint index.
     *
     * @param tipBone End-effector index.
     * @param targetX World-space target X.
     * @param targetY World-space
     * target Y.
     * @param targetZ World-space target Z.
     * @param weight Blend weight in [0, 1].
     * @return
     * False for an invalid chain or zero-length segment, otherwise true.
     * Nonfinite targets/weights throw before changing local transforms.
     */
    bool solveTwoBoneIK(const AnimSkeleton* skeleton, int rootBone, int midBone, int tipBone, float targetX,
                        float targetY, float targetZ, float weight = 1.f);

    /**
     * @brief Solve a direct two-segment chain and optionally orient its tip.
     * @details Goal space is sampled before solving. Convert scene-world coordinates
     * into the evaluated pose coordinate system before passing a goal. Weights clamp
     * to [0, 1]. Stretch is disabled at maxStretchRatio == 1 and otherwise adds
     * reach above startStretchRatio (0..1), capped by maxStretchRatio.
     * @return InvalidInput for invalid indices, hierarchy, goal or options.
     * DegenerateChain for zero-length segments. Failure preserves local transforms.
     * @ownership The skeleton, goal and options are borrowed.
     * @lifetime References are used only during this call.
     * @note Exclusive access to this pose is required during evaluation.
     */
    [[nodiscard]] AnimIKStatus solveTwoBoneIKGoal(const AnimSkeleton &skeleton, int rootBone, int midBone, int tipBone,
                                                  const AnimIKGoal &goal, const AnimTwoBoneIKOptions &options);

    /**
     * @brief Solve a FABRIK root-to-tip chain, preserving local translations and scales.
     * @return Applied includes the best pose reached within the iteration budget.
     * InvalidInput or DegenerateChain leaves the input local transforms intact.
     * @ownership Skeleton, goal and options are borrowed.
     * @lifetime References are used only during this call.
     * @note Exclusive access to this pose is required.
     * @cost Proportional to chain length times iteration budget, plus world-pose updates.
     */
    [[nodiscard]] AnimIKStatus solveFabrikGoal(const AnimSkeleton &skeleton, int rootBone, int tipBone,
                                               const AnimIKGoal &goal, const AnimFabrikOptions &options);

    /** @brief Returns the world position x. */
    float getWorldPositionX(int boneIndex) const;
    /** @brief Returns the world position y. */
    float getWorldPositionY(int boneIndex) const;
    /** @brief Returns the world position z. */
    float getWorldPositionZ(int boneIndex) const;
    /** @brief Returns the world rotation x. */
    float getWorldRotationX(int boneIndex) const;
    /** @brief Returns the world rotation y. */
    float getWorldRotationY(int boneIndex) const;
    /** @brief Returns the world rotation z. */
    float getWorldRotationZ(int boneIndex) const;
    /** @brief Returns the world rotation w. */
    float getWorldRotationW(int boneIndex) const;

    /**
     * @brief Column-major 4x4 world matrix for boneIndex after computeWorld().
     * elementIndex in [0, 15]. Used by CPU skinning (AnimSkin).
     */
    float getWorldMatrixElement(int boneIndex, int elementIndex) const;
    /** @brief Write 16 floats (column-major) into out16 (must not be null). */
    void  getWorldMatrix(int boneIndex, float *out16) const;

    /** @brief Edit local transform. Finish edits before computing world transforms again. */
    TransformTRS       &local(int boneIndex);
    /** @brief Local. */
    const TransformTRS &local(int boneIndex) const;
    /** @brief World. */
    const TransformTRS &world(int boneIndex) const;

private:
    friend class ControlRig;
    AnimIKStatus solveFabrikGoalImpl(const AnimSkeleton &skeleton, int rootBone, int tipBone, const AnimIKGoal &goal,
                                     const AnimFabrikOptions &options, int *iterations);
    friend class AnimClip;
    friend class AnimSkeleton;
    std::optional<std::uint64_t> localTopologyFingerprint_;
    void requireBone(int boneIndex) const;
    bool solveTwoBoneIKPoleImpl(const AnimSkeleton *skeleton, int rootBone, int midBone, int tipBone, float targetX,
                                float targetY, float targetZ, float poleX, float poleY, float poleZ, float weight,
                                const AnimTwoBoneIKOptions &options);

    std::vector<TransformTRS> locals_;
    std::vector<TransformTRS> worlds_;
    std::uint64_t             worldTopologyFingerprint_ = 0;
    bool                      worldCurrent_             = false;
};

}  // namespace eve::animation
