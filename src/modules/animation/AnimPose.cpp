#include "animation/AnimPose.h"
#include <array>
#include <optional>
#include "animation/AnimSkeleton.h"
#include "animation/AnimTransformInternal.h"

#include "common/Exception.h"

#include <ik.hpp>

#if defined(__SSE2__) || defined(_M_X64) || defined(_M_IX86_FP)
#include <immintrin.h>
#endif

namespace eve::animation {

namespace {

struct Quat {
    float x = 0.f, y = 0.f, z = 0.f, w = 1.f;
};

Quat quatMul(const Quat& a, const Quat& b) {
    return {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
            a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}

Quat quatInverse(const Quat& q) { return {-q.x, -q.y, -q.z, q.w}; }

bool fromTo(float ax, float ay, float az, float bx, float by, float bz, Quat& out) {
    const float al = std::sqrt(ax * ax + ay * ay + az * az);
    const float bl = std::sqrt(bx * bx + by * by + bz * bz);
    if (al < 1e-6f || bl < 1e-6f) return false;
    ax /= al;
    ay /= al;
    az /= al;
    bx /= bl;
    by /= bl;
    bz /= bl;
    const float dot = clampf(ax * bx + ay * by + az * bz, -1.f, 1.f);
    const float cx          = ay * bz - az * by;
    const float cy          = az * bx - ax * bz;
    const float cz          = ax * by - ay * bx;
    const float crossLength = std::hypot(cx, cy, cz);
    if (dot < 0.f && crossLength < 1e-7f) {
        float       ox = std::fabs(ax) < 0.8f ? 1.f : 0.f;
        float       oy = std::fabs(ax) < 0.8f ? 0.f : 1.f;
        float       oz = 0.f;
        const float cx = ay * oz - az * oy;
        const float cy = az * ox - ax * oz;
        const float cz = ax * oy - ay * ox;
        const float cl = std::sqrt(cx * cx + cy * cy + cz * cz);
        out            = {cx / cl, cy / cl, cz / cl, 0.f};
        return true;
    }
    if (crossLength < 1e-7f) {
        out = {};
        return true;
    }
    // atan2 preserves the small deviation from pi for nearly folded chains;
    // 1 + dot loses that deviation when the float dot rounds to -1.
    const float halfAngle = 0.5f * std::atan2(crossLength, dot);
    const float scale     = std::sin(halfAngle) / crossLength;
    out                   = {cx * scale, cy * scale, cz * scale, std::cos(halfAngle)};
    return true;
}

Quat worldToLocalRotation(const AnimSkeleton* skeleton, const AnimPose* pose, int bone, const Quat& world) {
    const int parent = skeleton->getParent(bone);
    if (parent < 0) return world;
    const auto& p = pose->world(parent);
    return quatMul(quatInverse({p.qx, p.qy, p.qz, p.qw}), world);
}

void blendLocalRotation(TransformTRS& local, const Quat& target, float weight) {
    slerpQuat(local.qx, local.qy, local.qz, local.qw, target.x, target.y, target.z, target.w, clampf(weight, 0.f, 1.f),
              local.qx, local.qy, local.qz, local.qw);
}

struct ResolvedIKGoal {
    Mat4  space;
    float x, y, z;
    Quat  rotation;
};

std::optional<ResolvedIKGoal> resolveIKGoal(AnimPose& pose, const AnimSkeleton& skeleton, const AnimIKGoal& goal) {
    if (goal.spaceBone < -1 || goal.spaceBone >= pose.getBoneCount() || !std::isfinite(goal.positionWeight) ||
        !std::isfinite(goal.rotationWeight))
        return std::nullopt;
    pose.computeWorld(&skeleton);
    const auto&    space = goal.spaceBone == -1 ? TransformTRS::identity() : pose.world(goal.spaceBone);
    ResolvedIKGoal resolved{Mat4::fromTRS(space), 0.f, 0.f, 0.f, {}};
    resolved.space.transformPoint(goal.x, goal.y, goal.z, resolved.x, resolved.y, resolved.z);
    if (!std::isfinite(resolved.x) || !std::isfinite(resolved.y) || !std::isfinite(resolved.z)) return std::nullopt;
    if (goal.rotationWeight > 0.f) {
        const double length =
            std::hypot(std::hypot(double(goal.qx), double(goal.qy)), std::hypot(double(goal.qz), double(goal.qw)));
        if (!std::isfinite(length) || length < 1e-7) return std::nullopt;
        resolved.rotation = quatMul(
            {space.qx, space.qy, space.qz, space.qw},
            {float(goal.qx / length), float(goal.qy / length), float(goal.qz / length), float(goal.qw / length)});
    }
    return resolved;
}

void applyIKTipRotation(AnimPose& pose, const AnimSkeleton& skeleton, int tipBone, const Quat& target, float weight) {
    if (weight <= 0.f) return;
    blendLocalRotation(pose.local(tipBone), worldToLocalRotation(&skeleton, &pose, tipBone, target), weight);
    pose.computeWorld(&skeleton);
}


}  // namespace

AnimPose::AnimPose(int boneCount) { resize(boneCount); }

void AnimPose::resize(int boneCount) {
    if (boneCount < 0) throw Exception("AnimPose.resize: boneCount must be >= 0");
    if (boneCount == getBoneCount()) return;
    worldCurrent_ = false;
    localTopologyFingerprint_.reset();
    locals_.assign(static_cast<size_t>(boneCount), TransformTRS::identity());
    worlds_.assign(static_cast<size_t>(boneCount), TransformTRS::identity());
}

void AnimPose::requireBone(int boneIndex) const {
    if (boneIndex < 0 || boneIndex >= getBoneCount()) {
        throw Exception("AnimPose: invalid bone index %d", boneIndex);
    }
}

void AnimPose::copyFrom(const AnimPose* other) {
    if (!other) throw Exception("AnimPose.copyFrom: other is null");
    locals_ = other->locals_;
    worlds_ = other->worlds_;
    localTopologyFingerprint_ = other->localTopologyFingerprint_;
    worldCurrent_             = other->worldCurrent_;
    worldTopologyFingerprint_ = other->worldTopologyFingerprint_;
}

void AnimPose::blendFrom(const AnimPose* a, const AnimPose* b, float t) {
    if (!a || !b) throw Exception("AnimPose.blendFrom: pose is null");
    if (a->getBoneCount() != b->getBoneCount()) {
        throw Exception("AnimPose.blendFrom: bone count mismatch");
    }
    if (a->localTopologyFingerprint_ && b->localTopologyFingerprint_ &&
        a->localTopologyFingerprint_ != b->localTopologyFingerprint_)
        throw Exception("AnimPose.blendFrom: incompatible skeleton topology");
    const auto topology = a->localTopologyFingerprint_ ? a->localTopologyFingerprint_ : b->localTopologyFingerprint_;
    resize(a->getBoneCount());
    localTopologyFingerprint_ = topology;
    worldCurrent_             = false;
    for (int i = 0; i < getBoneCount(); ++i) {
        const TransformTRS& av = a->locals_[static_cast<size_t>(i)];
        const TransformTRS& bv = b->locals_[static_cast<size_t>(i)];
        TransformTRS& out = locals_[static_cast<size_t>(i)];
#if defined(__SSE2__) || defined(_M_X64) || defined(_M_IX86_FP)
        const __m128 weight = _mm_set1_ps(clampf(t, 0.f, 1.f));
        const __m128 oneMinus = _mm_sub_ps(_mm_set1_ps(1.f), weight);
        alignas(16) float values[4];
        _mm_store_ps(values, _mm_add_ps(_mm_mul_ps(_mm_setr_ps(av.px, av.py, av.pz, 0.f), oneMinus),
                                        _mm_mul_ps(_mm_setr_ps(bv.px, bv.py, bv.pz, 0.f), weight)));
        out.px = values[0]; out.py = values[1]; out.pz = values[2];
        _mm_store_ps(values, _mm_add_ps(_mm_mul_ps(_mm_setr_ps(av.sx, av.sy, av.sz, 0.f), oneMinus),
                                        _mm_mul_ps(_mm_setr_ps(bv.sx, bv.sy, bv.sz, 0.f), weight)));
        out.sx = values[0]; out.sy = values[1]; out.sz = values[2];
#else
        out.px = lerpf(av.px, bv.px, t); out.py = lerpf(av.py, bv.py, t); out.pz = lerpf(av.pz, bv.pz, t);
        out.sx = lerpf(av.sx, bv.sx, t); out.sy = lerpf(av.sy, bv.sy, t); out.sz = lerpf(av.sz, bv.sz, t);
#endif
        slerpQuat(av.qx, av.qy, av.qz, av.qw, bv.qx, bv.qy, bv.qz, bv.qw, clampf(t, 0.f, 1.f),
                  out.qx, out.qy, out.qz, out.qw);
    }
}

TransformTRS& AnimPose::local(int boneIndex) {
    requireBone(boneIndex);
    worldCurrent_ = false;
    return locals_[static_cast<size_t>(boneIndex)];
}

const TransformTRS& AnimPose::local(int boneIndex) const {
    requireBone(boneIndex);
    return locals_[static_cast<size_t>(boneIndex)];
}

void AnimPose::setLocalPosition(int boneIndex, float x, float y, float z) {
    auto& t = local(boneIndex);
    t.px    = x;
    t.py    = y;
    t.pz    = z;
}

void AnimPose::setLocalRotation(int boneIndex, float x, float y, float z, float w) {
    auto& t = local(boneIndex);
    t.qx    = x;
    t.qy    = y;
    t.qz    = z;
    t.qw    = w;
    t.normalizeRotation();
}

void AnimPose::setLocalScale(int boneIndex, float x, float y, float z) {
    auto& t = local(boneIndex);
    t.sx    = x;
    t.sy    = y;
    t.sz    = z;
}

float AnimPose::getLocalPositionX(int boneIndex) const {
    requireBone(boneIndex);
    return locals_[static_cast<size_t>(boneIndex)].px;
}
float AnimPose::getLocalPositionY(int boneIndex) const {
    requireBone(boneIndex);
    return locals_[static_cast<size_t>(boneIndex)].py;
}
float AnimPose::getLocalPositionZ(int boneIndex) const {
    requireBone(boneIndex);
    return locals_[static_cast<size_t>(boneIndex)].pz;
}
float AnimPose::getLocalRotationX(int boneIndex) const {
    requireBone(boneIndex);
    return locals_[static_cast<size_t>(boneIndex)].qx;
}
float AnimPose::getLocalRotationY(int boneIndex) const {
    requireBone(boneIndex);
    return locals_[static_cast<size_t>(boneIndex)].qy;
}
float AnimPose::getLocalRotationZ(int boneIndex) const {
    requireBone(boneIndex);
    return locals_[static_cast<size_t>(boneIndex)].qz;
}
float AnimPose::getLocalRotationW(int boneIndex) const {
    requireBone(boneIndex);
    return locals_[static_cast<size_t>(boneIndex)].qw;
}
float AnimPose::getLocalScaleX(int boneIndex) const {
    requireBone(boneIndex);
    return locals_[static_cast<size_t>(boneIndex)].sx;
}
float AnimPose::getLocalScaleY(int boneIndex) const {
    requireBone(boneIndex);
    return locals_[static_cast<size_t>(boneIndex)].sy;
}
float AnimPose::getLocalScaleZ(int boneIndex) const {
    requireBone(boneIndex);
    return locals_[static_cast<size_t>(boneIndex)].sz;
}

bool AnimPose::matchesSkeleton(const AnimSkeleton& skeleton) const noexcept {
    return getBoneCount() == skeleton.getBoneCount() &&
           (!localTopologyFingerprint_ || *localTopologyFingerprint_ == skeleton.topologyFingerprint());
}

void AnimPose::computeWorld(const AnimSkeleton* skeleton) {
    if (!skeleton) throw Exception("AnimPose.computeWorld: skeleton is null");
    if (!matchesSkeleton(*skeleton)) throw Exception("AnimPose.computeWorld: incompatible skeleton topology");
    worlds_.resize(locals_.size());
    for (int i = 0; i < getBoneCount(); ++i) {
        const int parent = skeleton->getParent(i);
        if (parent < 0) {
            worlds_[static_cast<size_t>(i)] = locals_[static_cast<size_t>(i)];
        } else {
            worlds_[static_cast<size_t>(i)] =
                detail::mulTRS(worlds_[static_cast<size_t>(parent)], locals_[static_cast<size_t>(i)]);
        }
    }
    worldTopologyFingerprint_ = skeleton->topologyFingerprint();
    worldCurrent_             = true;
}

bool AnimPose::aimBone(const AnimSkeleton* skeleton, int boneIndex, float targetX, float targetY, float targetZ,
                       float weight) {
    if (!skeleton) throw Exception("AnimPose.aimBone: skeleton is null");
    requireBone(boneIndex);
    computeWorld(skeleton);
    const auto& bone = world(boneIndex);
    const Mat4  mat  = Mat4::fromTRS(bone);
    Quat        delta;
    if (!fromTo(mat.m[8], mat.m[9], mat.m[10], targetX - bone.px, targetY - bone.py, targetZ - bone.pz, delta)) {
        return false;
    }
    const Quat desiredWorld = quatMul(delta, {bone.qx, bone.qy, bone.qz, bone.qw});
    const auto desiredLocal = worldToLocalRotation(skeleton, this, boneIndex, desiredWorld);
    blendLocalRotation(local(boneIndex), desiredLocal, weight);
    computeWorld(skeleton);
    return true;
}

bool AnimPose::solveTwoBoneIK(const AnimSkeleton* skeleton, int rootBone, int midBone, int tipBone, float targetX,
                              float targetY, float targetZ, float weight) {
    if (!skeleton) throw Exception("AnimPose.solveTwoBoneIK: skeleton is null");
    requireBone(midBone);
    computeWorld(skeleton);
    const auto pole = world(midBone);
    return solveTwoBoneIKPoleImpl(skeleton, rootBone, midBone, tipBone, targetX, targetY, targetZ, pole.px, pole.py,
                                  pole.pz, weight, {});
}

AnimIKStatus AnimPose::solveTwoBoneIKGoal(const AnimSkeleton& skeleton, int rootBone, int midBone, int tipBone,
                                          const AnimIKGoal& goal, const AnimTwoBoneIKOptions& options) {
    const auto validBone = [this](int bone) { return bone >= 0 && bone < getBoneCount(); };
    if (!matchesSkeleton(skeleton) || !validBone(rootBone) || !validBone(midBone) || !validBone(tipBone) ||
        skeleton.getParent(midBone) != rootBone || skeleton.getParent(tipBone) != midBone ||
        !std::isfinite(options.startStretchRatio) || !std::isfinite(options.maxStretchRatio) ||
        options.startStretchRatio < 0.f || options.startStretchRatio > 1.f || options.maxStretchRatio < 1.f)
        return AnimIKStatus::InvalidInput;

    const auto target = resolveIKGoal(*this, skeleton, goal);
    if (!target) return AnimIKStatus::InvalidInput;
    auto pole = world(midBone);
    if (options.usePole)
        target->space.transformPoint(options.poleX, options.poleY, options.poleZ, pole.px, pole.py, pole.pz);
    for (float value : {pole.px, pole.py, pole.pz})
        if (!std::isfinite(value)) return AnimIKStatus::InvalidInput;

    if (goal.positionWeight > 0.f &&
        !solveTwoBoneIKPoleImpl(&skeleton, rootBone, midBone, tipBone, target->x, target->y, target->z, pole.px,
                                pole.py, pole.pz, goal.positionWeight, options))
        return AnimIKStatus::DegenerateChain;

    applyIKTipRotation(*this, skeleton, tipBone, target->rotation, goal.rotationWeight);
    return AnimIKStatus::Applied;
}

AnimIKStatus AnimPose::solveFabrikGoal(const AnimSkeleton& skeleton, int rootBone, int tipBone, const AnimIKGoal& goal,
                                       const AnimFabrikOptions& options) {
    return solveFabrikGoalImpl(skeleton, rootBone, tipBone, goal, options, nullptr);
}

AnimIKStatus AnimPose::solveFabrikGoalImpl(const AnimSkeleton& skeleton, int rootBone, int tipBone,
                                           const AnimIKGoal& goal, const AnimFabrikOptions& options, int* iterations) {
    if (iterations) *iterations = 0;
    const auto validBone = [this](int bone) { return bone >= 0 && bone < getBoneCount(); };
    if (!matchesSkeleton(skeleton) || !validBone(rootBone) || !validBone(tipBone) || rootBone == tipBone ||
        options.iterations < 1 || options.iterations > 256 || !std::isfinite(options.tolerance) ||
        options.tolerance <= 0.f)
        return AnimIKStatus::InvalidInput;

    std::vector<int> chain;
    for (int bone = tipBone; bone >= 0; bone = skeleton.getParent(bone)) {
        chain.push_back(bone);
        if (bone == rootBone) break;
    }
    if (chain.back() != rootBone) return AnimIKStatus::InvalidInput;
    std::reverse(chain.begin(), chain.end());

    const auto target = resolveIKGoal(*this, skeleton, goal);
    if (!target) return AnimIKStatus::InvalidInput;
    const auto position = [](const TransformTRS& t) -> ::ik::vec3 { return {t.px, t.py, t.pz}; };

    if (goal.positionWeight > 0.f) {
        ::ik::skeleton3d limb;
        ::ik::ecs3d      state(static_cast<unsigned>(chain.size()));
        auto*            segment = limb.root;
        // Use chain-root-relative positions to keep the kernel independent of large parent translations.
        const auto origin  = position(world(rootBone));
        state.position_[0] = {0.f, 0.f, 0.f};
        float chainLength  = 0.f;
        for (size_t i = 1; i < chain.size(); ++i) {
            state.position_[i] = position(world(chain[i])) - origin;
            const auto  offset = state.position_[i] - state.position_[i - 1];
            const float length = std::hypot(offset[0], offset[1], offset[2]);
            if (!std::isfinite(length) || length < 1e-6f) return AnimIKStatus::DegenerateChain;
            segment = segment->createBone(length);
            chainLength += length;
        }
        const auto  desired       = ::ik::vec3{target->x, target->y, target->z} - origin;
        const float desiredLength = std::hypot(desired[0], desired[1], desired[2]);
        if (!std::isfinite(chainLength) || !std::isfinite(desiredLength)) return AnimIKStatus::InvalidInput;
        // An exactly straight limb aimed along its own axis needs a bend seed to shorten.
        if (chain.size() > 2 && desiredLength < chainLength - options.tolerance) {
            const auto  axis    = ::ik::normalize(state.position_[1]);
            const float epsilon = chainLength * 1e-5f;
            const auto  onAxis  = [axis, epsilon](const ::ik::vec3& point) {
                return ::ik::length(::ik::cross(axis, point)) <= epsilon;
            };
            if (onAxis(desired) && std::all_of(state.position_.begin() + 2, state.position_.end(), onAxis)) {
                unsigned leastAligned = 0;
                for (unsigned i = 1; i < 3; ++i)
                    if (std::abs(axis[i]) < std::abs(axis[leastAligned])) leastAligned = i;
                ::ik::vec3 reference{0.f, 0.f, 0.f};
                reference[leastAligned] = 1.f;
                const auto bend         = ::ik::normalize(::ik::cross(axis, reference));
                state.position_[1]      = state.position_[1] + bend * (::ik::length(state.position_[1]) * .1f);
            }
        }
        limb.topologicalSort();
        ::ik::solver3d solver;
        const auto     tip = static_cast<unsigned>(chain.size() - 1);
        solver.setTolerance(options.tolerance).addTarget(tip, desired);
        // The external solver exposes convergence but keeps its iteration counter private.
        // Count one-pass solves only in the diagnostic path.
        if (iterations) {
            solver.setMaxIterations(1);
            for (int pass = 0; pass < options.iterations; ++pass) {
                ++*iterations;
                if (solver.solveChain(limb, state, 0, tip)) break;
            }
        } else {
            solver.setMaxIterations(static_cast<unsigned>(options.iterations));
            solver.solveChain(limb, state, 0, tip);
        }

        std::vector<Quat> localRotations;
        localRotations.reserve(chain.size() - 1);
        Quat parentRotation;
        if (const int parent = skeleton.getParent(rootBone); parent >= 0) {
            const auto& t  = world(parent);
            parentRotation = {t.qx, t.qy, t.qz, t.qw};
        }
        for (size_t i = 0; i + 1 < chain.size(); ++i) {
            const auto& bone   = world(chain[i]);
            const auto  before = position(world(chain[i + 1])) - position(bone);
            const auto  after  = state.position_[i + 1] - state.position_[i];
            Quat        delta;
            if (!std::isfinite(after[0]) || !std::isfinite(after[1]) || !std::isfinite(after[2]) ||
                !fromTo(before[0], before[1], before[2], after[0], after[1], after[2], delta))
                return AnimIKStatus::DegenerateChain;
            const Quat solved = quatMul(delta, {bone.qx, bone.qy, bone.qz, bone.qw});
            localRotations.push_back(quatMul(quatInverse(parentRotation), solved));
            parentRotation = solved;
        }
        for (size_t i = 0; i < localRotations.size(); ++i)
            blendLocalRotation(local(chain[i]), localRotations[i], goal.positionWeight);
        computeWorld(&skeleton);
    }
    applyIKTipRotation(*this, skeleton, tipBone, target->rotation, goal.rotationWeight);
    return AnimIKStatus::Applied;
}

bool AnimPose::solveTwoBoneIKPoleImpl(const AnimSkeleton* skeleton, int rootBone, int midBone, int tipBone,
                                      float targetX, float targetY, float targetZ, float poleX, float poleY,
                                      float poleZ, float weight, const AnimTwoBoneIKOptions& options) {
    if (!skeleton) throw Exception("AnimPose.solveTwoBoneIK: skeleton is null");
    requireBone(rootBone);
    requireBone(midBone);
    requireBone(tipBone);
    if (skeleton->getParent(midBone) != rootBone || skeleton->getParent(tipBone) != midBone) return false;

    if (!std::isfinite(targetX) || !std::isfinite(targetY) || !std::isfinite(targetZ) || !std::isfinite(poleX) ||
        !std::isfinite(poleY) || !std::isfinite(poleZ) || !std::isfinite(weight))
        throw Exception("AnimPose.solveTwoBoneIK: nonfinite target or weight");
    computeWorld(skeleton);
    using Vector  = std::array<double, 3>;
    auto position = [](const TransformTRS& t) -> Vector { return {t.px, t.py, t.pz}; };
    auto sub      = [](Vector a, Vector b) -> Vector { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; };
    auto dot      = [](Vector a, Vector b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; };
    auto cross    = [](Vector a, Vector b) -> Vector {
        return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
    };
    const Vector a = position(world(rootBone)), b = position(world(midBone)), c = position(world(tipBone));
    const Vector ab = sub(b, a), bc = sub(c, b);
    double       upper = std::sqrt(dot(ab, ab)), lower = std::sqrt(dot(bc, bc));
    if (upper < 1e-7 || lower < 1e-7) return false;
    Vector direction = sub(Vector{targetX, targetY, targetZ}, a);
    double distance  = std::sqrt(dot(direction, direction));
    if (distance < 1e-7) {
        direction = sub(c, a);
        distance  = std::sqrt(dot(direction, direction));
    }
    if (distance < 1e-7) {
        direction = ab;
        distance  = upper;
    }
    for (auto& value : direction) value /= distance;
    const double requested =
        std::sqrt(dot(sub(Vector{targetX, targetY, targetZ}, a), sub(Vector{targetX, targetY, targetZ}, a)));
    const double originalLength = upper + lower;
    const double stretch        = std::min(double(options.maxStretchRatio),
                                           1.0 + std::max(0.0, requested / originalLength - options.startStretchRatio));
    upper *= stretch;
    lower *= stretch;
    const double reach     = std::clamp(requested, std::max(std::abs(upper - lower), 1e-7), upper + lower);
    const double along     = (upper * upper - lower * lower + reach * reach) / (2 * reach);
    const double height    = std::sqrt(std::max(upper * upper - along * along, 0.0));
    Vector       pole      = sub(Vector{poleX, poleY, poleZ}, a);
    const double projected = dot(pole, direction);
    for (int i = 0; i < 3; ++i) pole[i] -= projected * direction[i];
    double poleLength = std::sqrt(dot(pole, pole));
    if (poleLength < 1e-7) {
        pole       = cross(cross(ab, bc), direction);
        poleLength = std::sqrt(dot(pole, pole));
    }
    if (poleLength < 1e-7) {
        // A fully straight chain has no bend plane. Choose the least parallel
        // axis deterministically; subsequent calls retain the resulting plane.
        int axis = 0;
        for (int i = 1; i < 3; ++i)
            if (std::abs(direction[i]) < std::abs(direction[axis])) axis = i;
        pole                    = {0, 0, 0};
        pole[axis]              = 1;
        const double projection = dot(pole, direction);
        for (int i = 0; i < 3; ++i) pole[i] -= projection * direction[i];
        poleLength = std::sqrt(dot(pole, pole));
    }
    Vector knee{}, tip{};
    for (int i = 0; i < 3; ++i) {
        knee[i] = a[i] + direction[i] * along + pole[i] * height / poleLength;
        tip[i]  = a[i] + direction[i] * reach;
    }
    const auto originalRoot = local(rootBone), originalMid = local(midBone);
    Quat       delta;
    if (!fromTo(float(ab[0]), float(ab[1]), float(ab[2]), float(knee[0] - a[0]), float(knee[1] - a[1]),
                float(knee[2] - a[2]), delta))
        return false;
    const auto root = world(rootBone);
    const Quat rootRotation =
        worldToLocalRotation(skeleton, this, rootBone, quatMul(delta, {root.qx, root.qy, root.qz, root.qw}));
    const auto originalTip = local(tipBone);
    if (stretch > 1.0) {
        for (int bone : {midBone, tipBone}) {
            auto& transform = local(bone);
            transform.px    = float(transform.px * stretch);
            transform.py    = float(transform.py * stretch);
            transform.pz    = float(transform.pz * stretch);
        }
    }
    blendLocalRotation(local(rootBone), rootRotation, 1.f);
    computeWorld(skeleton);
    const auto mid = world(midBone), end = world(tipBone);
    if (fromTo(end.px - mid.px, end.py - mid.py, end.pz - mid.pz, float(tip[0] - mid.px), float(tip[1] - mid.py),
               float(tip[2] - mid.pz), delta)) {
        const Quat midRotation =
            worldToLocalRotation(skeleton, this, midBone, quatMul(delta, {mid.qx, mid.qy, mid.qz, mid.qw}));
        blendLocalRotation(local(midBone), midRotation, 1.f);
    }
    const auto solvedRoot = local(rootBone), solvedMid = local(midBone);
    local(rootBone) = originalRoot;
    local(midBone)  = originalMid;
    local(tipBone)  = originalTip;
    if (stretch > 1.0) {
        const double blendedStretch = 1.0 + (stretch - 1.0) * clampf(weight, 0.f, 1.f);
        for (int bone : {midBone, tipBone}) {
            auto& transform = local(bone);
            transform.px    = float(transform.px * blendedStretch);
            transform.py    = float(transform.py * blendedStretch);
            transform.pz    = float(transform.pz * blendedStretch);
        }
    }
    blendLocalRotation(local(rootBone), {solvedRoot.qx, solvedRoot.qy, solvedRoot.qz, solvedRoot.qw}, weight);
    blendLocalRotation(local(midBone), {solvedMid.qx, solvedMid.qy, solvedMid.qz, solvedMid.qw}, weight);
    computeWorld(skeleton);
    return true;
}

float AnimPose::getWorldPositionX(int boneIndex) const {
    requireBone(boneIndex);
    return worlds_[static_cast<size_t>(boneIndex)].px;
}
float AnimPose::getWorldPositionY(int boneIndex) const {
    requireBone(boneIndex);
    return worlds_[static_cast<size_t>(boneIndex)].py;
}
float AnimPose::getWorldPositionZ(int boneIndex) const {
    requireBone(boneIndex);
    return worlds_[static_cast<size_t>(boneIndex)].pz;
}
float AnimPose::getWorldRotationX(int boneIndex) const {
    requireBone(boneIndex);
    return worlds_[static_cast<size_t>(boneIndex)].qx;
}
float AnimPose::getWorldRotationY(int boneIndex) const {
    requireBone(boneIndex);
    return worlds_[static_cast<size_t>(boneIndex)].qy;
}
float AnimPose::getWorldRotationZ(int boneIndex) const {
    requireBone(boneIndex);
    return worlds_[static_cast<size_t>(boneIndex)].qz;
}
float AnimPose::getWorldRotationW(int boneIndex) const {
    requireBone(boneIndex);
    return worlds_[static_cast<size_t>(boneIndex)].qw;
}

const TransformTRS& AnimPose::world(int boneIndex) const {
    requireBone(boneIndex);
    return worlds_[static_cast<size_t>(boneIndex)];
}

float AnimPose::getWorldMatrixElement(int boneIndex, int elementIndex) const {
    requireBone(boneIndex);
    if (elementIndex < 0 || elementIndex > 15) {
        throw Exception("AnimPose.getWorldMatrixElement: elementIndex must be 0..15");
    }
    const Mat4 mat = Mat4::fromTRS(worlds_[static_cast<size_t>(boneIndex)]);
    return mat.m[elementIndex];
}

void AnimPose::getWorldMatrix(int boneIndex, float* out16) const {
    requireBone(boneIndex);
    if (!out16) throw Exception("AnimPose.getWorldMatrix: out16 is null");
    const Mat4 mat = Mat4::fromTRS(worlds_[static_cast<size_t>(boneIndex)]);
    for (int i = 0; i < 16; ++i) out16[i] = mat.m[i];
}

}  // namespace eve::animation
