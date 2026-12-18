#pragma once
#include "animation/AnimFullBodyIK.h"
#include "common/Export.h"


#include <variant>
#include <vector>

namespace eve::animation {

class AnimSkeleton;

/**
 * @brief Ordered main-thread post-process stack with aim, limb IK and foot planting.
 *
 * The skeleton is borrowed and must outlive the stack. Targets are owning values.
 */
class EVENGINE_API_WORLD AnimConstraintStack {
public:
    /** @brief Construct for a non-null borrowed skeleton. */
    explicit AnimConstraintStack(AnimSkeleton* skeleton);
    /** @brief Anim constraint stack. */
    AnimConstraintStack(const AnimConstraintStack&)            = default;
    /** @brief Operator =. */
    AnimConstraintStack& operator=(const AnimConstraintStack&) = default;

    /** @brief Rebind the borrowed skeleton; changing it clears old index constraints. */
    void setSkeleton(AnimSkeleton* skeleton);
    /**
     * @brief Return the borrowed skeleton, or null after explicit unbinding.
     * @ownership Borrowed; ownership remains with the animation source.
     * @lifetime Valid until setSkeleton(), skeleton destruction, or stack destruction.
     */
    AnimSkeleton* getSkeleton() const { return skeleton_; }

    /** @brief Remove all constraints. */
    void clear() { constraints_.clear(); }
    /** @brief Return constraint count. */
    int getCount() const { return static_cast<int>(constraints_.size()); }
    /** @brief Append a weighted bone aim constraint. */
    void addAim(int bone, float targetX, float targetY, float targetZ, float weight = 1.f);
    /** @brief Append a weighted two-bone IK constraint. */
    void addTwoBoneIK(int root, int mid, int tip, float targetX, float targetY, float targetZ,
                      float weight = 1.f);
    /**
     * @brief Append a limb constraint, copying goal and options for subsequent applies.
     * @note Main-thread only. Invalid input is reported by apply; degenerate limbs are skipped.
     */
    void addTwoBoneIKGoal(int root, int mid, int tip, const AnimIKGoal& goal, const AnimTwoBoneIKOptions& options);
    /** @brief Append a FABRIK chain, copying its goal and settings. Main-thread only. */
    void addFabrikGoal(int root, int tip, const AnimIKGoal& goal, const AnimFabrikOptions& options);
    /** @brief Append a Full Body IK step with an owned copy of the supplied goals and joint settings.
     * @note Main-thread only. Malformed inputs are reported when the stack is applied.
     * @cost Copies the goal and joint arrays once per insertion.
     */
    void addFullBodyIK(int root, std::span<const AnimFullBodyGoal> goals, std::span<const AnimFullBodyJoint> joints,
                       const AnimFullBodyOptions& options);
    /** @brief Plant a foot at groundY + soleOffset and orient its local +Z toward the ground normal. */
    void addFootIK(int hip, int knee, int foot, float groundY, float normalX = 0.f, float normalY = 1.f,
                   float normalZ = 0.f, float soleOffset = 0.f, float weight = 1.f);
    /** @brief Apply constraints in insertion order and refresh world transforms. Main-thread only. */
    void apply(AnimPose* pose) const;

private:
    enum class Type { Aim, TwoBone, Foot, TwoBoneGoal, FabrikGoal, FullBody };
    struct FullBody {
        std::vector<AnimFullBodyGoal>  goals;
        std::vector<AnimFullBodyJoint> joints;
        AnimFullBodyOptions            options;
    };
    struct Constraint {
        Type type = Type::Aim;
        int a = -1, b = -1, c = -1;
        float x = 0.f, y = 0.f, z = 0.f;
        float nx = 0.f, ny = 1.f, nz = 0.f;
        float offset = 0.f, weight = 1.f;
        AnimIKGoal                                                                      goal{};
        std::variant<std::monostate, AnimTwoBoneIKOptions, AnimFabrikOptions, FullBody> options{};
    };
    AnimSkeleton* skeleton_ = nullptr;
    std::vector<Constraint> constraints_;
};

}  // namespace eve::animation
