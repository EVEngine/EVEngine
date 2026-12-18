#include "animation/AnimFullBodyIK.h"

#include "animation/AnimSkeleton.h"
#include "animation/ControlRigInternal.h"

#include <ik/vec.hpp>

namespace eve::animation {
namespace {

using Point              = ::ik::vec<double, 3>;
constexpr double radians = 0.017453292519943295;

Point point(const TransformTRS& t) { return {t.px, t.py, t.pz}; }

TransformTRS rotationOnly(const TransformTRS& t) {
    TransformTRS out;
    out.qx = t.qx;
    out.qy = t.qy;
    out.qz = t.qz;
    out.qw = t.qw;
    return out;
}

TransformTRS inverseRotation(const TransformTRS& t) {
    auto out = rotationOnly(t);
    out.qx   = -out.qx;
    out.qy   = -out.qy;
    out.qz   = -out.qz;
    return out;
}

TransformTRS axisAngle(Point axis, double angle) {
    TransformTRS out;
    const double sine = std::sin(angle / 2.);
    out.qx            = float(axis[0] * sine);
    out.qy            = float(axis[1] * sine);
    out.qz            = float(axis[2] * sine);
    out.qw            = float(std::cos(angle / 2.));
    return out;
}

Point bendAxis(Point radius) {
    unsigned leastAligned = 0;
    for (unsigned axis = 1; axis < 3; ++axis)
        if (std::abs(radius[axis]) < std::abs(radius[leastAligned])) leastAligned = axis;
    Point reference{0., 0., 0.};
    reference[leastAligned] = 1.;
    return ::ik::normalize(::ik::cross(radius, reference));
}

Point angularError(const TransformTRS& actual, const TransformTRS& target) {
    const auto   delta = detail::mulTRS(rotationOnly(target), inverseRotation(actual));
    const Point  vector{delta.qx, delta.qy, delta.qz};
    const double magnitude = ::ik::length(vector);
    if (magnitude < 1e-10) return {0., 0., 0.};
    const double angle = 2. * std::atan2(magnitude, std::abs(delta.qw));
    return vector * (std::copysign(angle, delta.qw) / magnitude);
}

void setRotation(TransformTRS& target, const TransformTRS& rotation) {
    target.qx = rotation.qx;
    target.qy = rotation.qy;
    target.qz = rotation.qz;
    target.qw = rotation.qw;
}

struct Target {
    int          bone;
    TransformTRS goal;
    double       positionWeight, rotationWeight;
};
struct Joint {
    const AnimFullBodyJoint* settings = nullptr;
    RigControlLimits         limits;
    TransformTRS             preference;
    std::vector<size_t>      targets;
};

double measure(const AnimPose& pose, const std::vector<Target>& targets, const AnimFullBodyOptions& options,
               AnimFullBodyReport& report) {
    double cost      = 0.;
    report.converged = true;
    for (size_t i = 0; i < targets.size(); ++i) {
        const auto& target     = targets[i];
        auto&       residual   = report.goals[i];
        residual.bone          = target.bone;
        const auto& actual     = pose.world(target.bone);
        residual.positionError = ::ik::length(point(actual) - point(target.goal));
        residual.rotationErrorRadians =
            target.rotationWeight > 0. ? ::ik::length(angularError(actual, target.goal)) : 0.;
        cost += target.positionWeight * residual.positionError * residual.positionError +
                target.rotationWeight * residual.rotationErrorRadians * residual.rotationErrorRadians;
        report.converged &= (target.positionWeight == 0. || residual.positionError <= options.positionTolerance) &&
                            (target.rotationWeight == 0. || residual.rotationErrorRadians <= options.rotationTolerance);
    }
    return cost;
}

}  // namespace

Result<AnimFullBodyReport> solveFullBodyIK(AnimPose& pose, const AnimSkeleton& skeleton, int root,
                                           std::span<const AnimFullBodyGoal>  goals,
                                           std::span<const AnimFullBodyJoint> settings,
                                           const AnimFullBodyOptions&         options) {
    using rig_detail::error;
    const auto validBone = [&](int bone) { return bone >= 0 && bone < pose.getBoneCount(); };
    if (!validBone(root) || !pose.matchesSkeleton(skeleton) || goals.empty() || goals.size() > 32 ||
        options.iterations < 1 || options.iterations > 256 || !(options.positionTolerance > 0.f) ||
        !(options.rotationTolerance > 0.f) || options.maxRootOffset < 0.f ||
        !std::isfinite(options.positionTolerance) || !std::isfinite(options.rotationTolerance) ||
        !std::isfinite(options.maxRootOffset) ||
        (options.rootMode != AnimIKRootMode::Fixed && options.rootMode != AnimIKRootMode::RotationOnly &&
         options.rootMode != AnimIKRootMode::Free))
        return error<AnimFullBodyReport>("invalid Full Body IK configuration");

    AnimPose candidate;
    candidate.copyFrom(&pose);
    candidate.computeWorld(&skeleton);
    for (int bone = 0; bone < candidate.getBoneCount(); ++bone)
        if (!rig_detail::validTRS(std::as_const(candidate).local(bone)) || !rig_detail::validTRS(candidate.world(bone)))
            return error<AnimFullBodyReport>("Full Body IK requires finite poses with positive uniform scale");

    std::vector<Joint>  joints(static_cast<size_t>(pose.getBoneCount()));
    std::vector<Target> targets;
    targets.reserve(goals.size());
    for (const auto& g : goals) {
        const auto& input = g.target;
        if (!validBone(g.bone) || (input.spaceBone != -1 && !validBone(input.spaceBone)) ||
            !std::isfinite(g.influence) || g.influence <= 0.f || !std::isfinite(input.positionWeight) ||
            !std::isfinite(input.rotationWeight))
            return error<AnimFullBodyReport>("invalid Full Body IK goal");
        const auto   space = input.spaceBone < 0 ? TransformTRS::identity() : candidate.world(input.spaceBone);
        TransformTRS target;
        Mat4::fromTRS(space).transformPoint(input.x, input.y, input.z, target.px, target.py, target.pz);
        const double rotationWeight = double(g.influence) * std::clamp(input.rotationWeight, 0.f, 1.f);
        if (rotationWeight > 0.) {
            const double length = std::hypot(std::hypot(double(input.qx), double(input.qy)),
                                             std::hypot(double(input.qz), double(input.qw)));
            if (!std::isfinite(length) || length < 1e-7) return error<AnimFullBodyReport>("invalid goal rotation");
            TransformTRS q;
            q.qx = float(input.qx / length);
            q.qy = float(input.qy / length);
            q.qz = float(input.qz / length);
            q.qw = float(input.qw / length);
            setRotation(target, detail::mulTRS(rotationOnly(space), q));
        }
        if (!rig_detail::validTRS(target)) return error<AnimFullBodyReport>("invalid Full Body IK target");
        int ancestor = g.bone;
        for (; ancestor >= 0 && ancestor != root; ancestor = skeleton.getParent(ancestor))
            joints[ancestor].targets.push_back(targets.size());
        if (ancestor != root) return error<AnimFullBodyReport>("goal bone must descend from Full Body IK root");
        joints[root].targets.push_back(targets.size());
        targets.push_back(
            {g.bone, target, double(g.influence) * std::clamp(input.positionWeight, 0.f, 1.f), rotationWeight});
    }
    const bool active = std::any_of(targets.begin(), targets.end(), [](const auto& target) {
        return target.positionWeight > 0. || target.rotationWeight > 0.;
    });
    for (const auto& setting : settings) {
        if (!validBone(setting.bone) || joints[setting.bone].targets.empty() || joints[setting.bone].settings ||
            !std::isfinite(setting.stiffness) || setting.stiffness < 0.f || setting.stiffness > 1.f ||
            !std::isfinite(setting.preferenceWeight) || setting.preferenceWeight < 0.f ||
            setting.preferenceWeight > 1.f ||
            !std::all_of(setting.preferredAngles.begin(), setting.preferredAngles.end(),
                         [](float angle) { return std::isfinite(angle) && std::abs(angle) <= 180.f; }))
            return error<AnimFullBodyReport>("invalid Full Body IK joint settings");
        auto& joint             = joints[setting.bone];
        joint.settings          = &setting;
        joint.limits.reference  = rotationOnly(skeleton.bindLocal(setting.bone));
        joint.limits.rotation   = setting.limits;
        TransformTRS preference = joint.limits.reference;
        for (unsigned i = 0; i < 3; ++i) {
            Point axis{0., 0., 0.};
            axis[2 - i] = 1.;
            preference  = detail::mulTRS(preference, axisAngle(axis, setting.preferredAngles[2 - i] * radians));
        }
        auto projected = constrainRigControl(joint.limits, preference);
        if (!projected.ok()) return Result<AnimFullBodyReport>::failure(projected.status());
        joint.preference = projected.value();
        if (active && setting.stiffness < 1.f && (setting.bone != root || options.rootMode != AnimIKRootMode::Fixed)) {
            auto input = constrainRigControl(joint.limits, rotationOnly(candidate.local(setting.bone)));
            if (!input.ok()) return Result<AnimFullBodyReport>::failure(input.status());
            setRotation(candidate.local(setting.bone), input.value());
        }
    }
    candidate.computeWorld(&skeleton);
    AnimPose best;
    best.copyFrom(&candidate);
    AnimFullBodyReport report;
    report.goals.resize(targets.size());
    double      bestCost    = measure(candidate, targets, options, report);
    int         performed   = 0;
    const Point initialRoot = point(candidate.world(root));
    for (; performed < options.iterations && !report.converged; ++performed) {
        if (options.rootMode == AnimIKRootMode::Free && options.maxRootOffset > 0.f) {
            Point  correction{0., 0., 0.};
            double weight = 0.;
            for (const auto& target : targets) {
                correction =
                    correction + (point(target.goal) - point(candidate.world(target.bone))) * target.positionWeight;
                weight += target.positionWeight;
            }
            if (weight > 0.) {
                const auto&  current = candidate.world(root);
                auto         offset  = point(current) - initialRoot + correction * (.25 / weight);
                const double length  = ::ik::length(offset);
                if (length > options.maxRootOffset) offset = offset * (options.maxRootOffset / length);
                const auto moved      = initialRoot + offset;
                auto       world      = current;
                world.px              = float(moved[0]);
                world.py              = float(moved[1]);
                world.pz              = float(moved[2]);
                const int parent      = skeleton.getParent(root);
                candidate.local(root) = parent < 0 ? world : rig_detail::relative(candidate.world(parent), world);
                candidate.computeWorld(&skeleton);
            }
        }
        // Distal-to-proximal updates keep the smaller joints active while the shared body
        // responds to the combined residuals of all descendant goals.
        for (int bone = pose.getBoneCount() - 1; bone >= root; --bone) {
            const auto& joint    = joints[bone];
            const float mobility = joint.settings ? 1.f - joint.settings->stiffness : 1.f;
            if (joint.targets.empty() || mobility == 0.f || (bone == root && options.rootMode == AnimIKRootMode::Fixed))
                continue;
            const auto pivot = point(candidate.world(bone));
            Point      gradient{0., 0., 0.};
            double     curvature = 0.;
            Point      shorterRadius{0., 0., 0.};
            for (size_t index : joint.targets) {
                const auto& target  = targets[index];
                const auto& current = candidate.world(target.bone);
                const auto  radius  = point(current) - pivot;
                const auto  desired = point(target.goal) - pivot;
                const auto  swing   = ::ik::cross(radius, desired);
                gradient            = gradient + swing * target.positionWeight;
                if (target.positionWeight > 0. && ::ik::length(swing) < 1e-9 &&
                    ::ik::length(desired) + options.positionTolerance < ::ik::length(radius))
                    shorterRadius = radius;
                if (target.rotationWeight > 0.)
                    gradient = gradient + angularError(current, target.goal) * target.rotationWeight;
                curvature += ::ik::dot(radius, radius) * target.positionWeight + target.rotationWeight;
            }
            const int  parent         = skeleton.getParent(bone);
            const auto parentRotation = parent < 0 ? TransformTRS::identity() : rotationOnly(candidate.world(parent));
            if (joint.settings && joint.settings->preferenceWeight > 0.f) {
                const auto   preferred = detail::mulTRS(parentRotation, joint.preference);
                const double strength  = joint.settings->preferenceWeight * std::max(curvature, 1e-6);
                gradient               = gradient + angularError(candidate.world(bone), preferred) * strength;
                curvature += strength;
            }
            const double magnitude = ::ik::length(gradient);
            if (curvature < 1e-10 || (magnitude < 1e-10 && ::ik::length(shorterRadius) < 1e-9)) continue;
            // A straight chain has no first-order shortening gradient. Seed a small bend
            // only for an aligned inward target; the best-pose check rejects harmful seeds.
            const auto delta = magnitude < 1e-10 ? axisAngle(bendAxis(shorterRadius), .1 * mobility)
                                                 : axisAngle(gradient / magnitude,
                                                             mobility * std::min(.35, .85 * magnitude / curvature));
            auto       next  = detail::mulTRS(inverseRotation(parentRotation),
                                              detail::mulTRS(delta, rotationOnly(candidate.world(bone))));
            if (joint.settings) {
                auto constrained = constrainRigControl(joint.limits, next);
                if (!constrained.ok()) return Result<AnimFullBodyReport>::failure(constrained.status());
                next = constrained.value();
            }
            setRotation(candidate.local(bone), next);
            candidate.computeWorld(&skeleton);
        }
        const double cost = measure(candidate, targets, options, report);
        if (!std::isfinite(cost)) return error<AnimFullBodyReport>("Full Body IK produced a nonfinite residual");
        if (cost < bestCost || report.converged) {
            bestCost = cost;
            best.copyFrom(&candidate);
        }
    }
    best.computeWorld(&skeleton);
    for (int bone = 0; bone < best.getBoneCount(); ++bone)
        if (!rig_detail::validTRS(std::as_const(best).local(bone)) || !rig_detail::validTRS(best.world(bone)))
            return error<AnimFullBodyReport>("Full Body IK produced an invalid pose");
    measure(best, targets, options, report);
    report.iterations = performed;
    pose              = std::move(best);
    return Result<AnimFullBodyReport>::success(std::move(report));
}
}  // namespace eve::animation
