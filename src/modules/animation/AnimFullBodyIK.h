#pragma once

#include "animation/AnimPose.h"
#include "animation/ControlRig.h"
#include "common/Result.h"

#include <array>
#include <span>

namespace eve::animation {

struct AnimFullBodyGoal {
    int        bone = -1;
    AnimIKGoal target;
    float      influence = 1.f;
};

struct AnimFullBodyJoint {
    int                         bone      = -1;
    float                       stiffness = 0.f;
    std::array<RigAxisLimit, 3> limits{};
    std::array<float, 3>        preferredAngles{};
    float                       preferenceWeight = 0.f;
};

struct AnimFullBodyOptions {
    AnimIKRootMode rootMode          = AnimIKRootMode::Fixed;
    int            iterations        = 48;
    float          positionTolerance = .002f;
    float          rotationTolerance = .01f;
    float          maxRootOffset     = .5f;
};

struct AnimFullBodyResidual {
    int    bone                 = -1;
    double positionError        = 0.;
    double rotationErrorRadians = 0.;
};

struct AnimFullBodyReport {
    int                               iterations = 0;
    bool                              converged  = false;
    std::vector<AnimFullBodyResidual> goals;
};

/**
 * @brief Jointly solve effectors under root. Returns the best pose within the iteration budget.
 * @details Goal spaces are captured from input before solving. Limits and preferred angles
 * use bind-relative XYZ Euler angles in degrees, composed Rz * Ry * Rx. Joint settings are
 * optional. Stiffness one freezes the local rotation. Root translation is bounded from input.
 * @return Owned report with unweighted model-space residuals. Failure leaves pose unchanged.
 * @ownership Inputs are borrowed only for the synchronous call. No callbacks.
 * @thread Exclusive access to pose is required.
 * @cost Iterations times active joints times pose hierarchy size, plus input validation.
 */
[[nodiscard]] EVENGINE_API_WORLD Result<AnimFullBodyReport> solveFullBodyIK(AnimPose&           pose,
                                                                            const AnimSkeleton& skeleton, int root,
                                                                            std::span<const AnimFullBodyGoal>  goals,
                                                                            std::span<const AnimFullBodyJoint> joints,
                                                                            const AnimFullBodyOptions&         options);

}  // namespace eve::animation
