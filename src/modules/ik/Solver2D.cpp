#include "ik/Solver2D.h"
#include "ik/Skeleton2D.h"
#include "ik/Skeleton3D.h"
#include "ik/Solver3D.h"
#include "ik/detail/SkeletonImpl.h"

#include "common/Exception.h"

#include "ik.hpp"

#include <algorithm>
#include <optional>
#include <utility>
#include <vector>

namespace eve::ik {

namespace {

template <unsigned Dimensions>
struct SolverStorage {
    using Target = typename ::ik::solver<Dimensions>::target;
    ::ik::solver<Dimensions> solver;
    std::vector<Target>      targets;
    bool                     targetsChanged = false;
    bool                     keepTrace      = false;
    int                      maxIterations  = 16;
    float                    tolerance      = 1e-3f;
    float                    force          = 0.f;

    static unsigned nativeId(const SkeletonStorage<Dimensions> &skeleton, unsigned stable) {
        const auto *bone = skeleton.boneAt(static_cast<int>(stable));
        return bone ? bone->id : stable;
    }

    void projectTargets(const SkeletonStorage<Dimensions> &skeleton) {
        const auto &native = solver.targets();
        if (!targetsChanged && std::equal(targets.begin(), targets.end(), native.begin(), native.end(),
                                          [&](const Target &target, const Target &projected) {
                                              return nativeId(skeleton, target.bone_id) == projected.bone_id;
                                          }))
            return;

        targetsChanged = true;
        solver.clearTargets();
        for (const auto &target : targets)
            solver.addTarget(nativeId(skeleton, target.bone_id), target.position, target.weight);
        targetsChanged = false;
    }
};

}  // namespace

struct Solver2D::Impl : SolverStorage<2> {};

Solver2D::Solver2D() : impl_(std::make_unique<Impl>()) {}
Solver2D::~Solver2D() = default;

void Solver2D::setKeepTrace(bool keep) {
    impl_->keepTrace = keep;
    impl_->solver.setKeepTrace(keep);
}

bool Solver2D::getKeepTrace() const { return impl_->keepTrace; }

void Solver2D::setMaxIterations(int iterations) {
    if (iterations < 0) {
        throw Exception("Solver2D.setMaxIterations: iterations must be >= 0");
    }
    impl_->maxIterations = iterations;
    impl_->solver.setMaxIterations(static_cast<unsigned>(iterations));
}

int Solver2D::getMaxIterations() const { return impl_->maxIterations; }

void Solver2D::setTolerance(float tol) {
    if (tol < 0.f) {
        throw Exception("Solver2D.setTolerance: tolerance must be >= 0");
    }
    impl_->tolerance = tol;
    impl_->solver.setTolerance(tol);
}

float Solver2D::getTolerance() const { return impl_->tolerance; }

void Solver2D::setForce(float force) {
    impl_->force = force;
    impl_->solver.setForce(force);
}

float Solver2D::getForce() const { return impl_->force; }

void Solver2D::setInfluence(float influence) {
    if (influence < 0.f || influence > 1.f) {
        throw Exception("Solver2D.setInfluence: influence must be in [0, 1]");
    }
    impl_->solver.setInfluence(influence);
}

float Solver2D::getInfluence() const { return impl_->solver.getInfluence(); }

void Solver2D::clearTargets() {
    impl_->targets.clear();
    impl_->solver.clearTargets();
}

void Solver2D::addTarget(int boneId, float x, float y, float weight) {
    if (boneId < 0) {
        throw Exception("Solver2D.addTarget: boneId must be >= 0");
    }
    impl_->targets.push_back({static_cast<unsigned>(boneId), ::ik::vec2{x, y}, weight});
    impl_->targetsChanged = true;
}

int Solver2D::getTargetCount() const { return static_cast<int>(impl_->targets.size()); }

bool Solver2D::solve(Skeleton2D *skeleton) {
    if (!skeleton) {
        throw Exception("Solver2D.solve: skeleton is null");
    }
    impl_->projectTargets(*skeleton->impl_);
    return impl_->solver.solve(skeleton->impl_->sk, skeleton->impl_->state);
}

void Solver2D::step(Skeleton2D *skeleton, float dt) {
    if (!skeleton) {
        throw Exception("Solver2D.step: skeleton is null");
    }
    impl_->projectTargets(*skeleton->impl_);
    impl_->solver.step(skeleton->impl_->sk, skeleton->impl_->state, dt);
}

void Solver2D::requireChain(Skeleton2D *skeleton, int rootBoneId, int tipBoneId) const {
    if (!skeleton) {
        throw Exception("Solver2D.solveChain: skeleton is null");
    }
    if (rootBoneId < 0 || tipBoneId < 0) {
        throw Exception("Solver2D.solveChain: bone ids must be >= 0");
    }
    const int count = skeleton->getBoneCount();
    if (rootBoneId >= count || tipBoneId >= count) {
        throw Exception("Solver2D.solveChain: bone id out of range");
    }
    if (rootBoneId == tipBoneId) {
        throw Exception("Solver2D.solveChain: root and tip must differ");
    }
    int  b     = tipBoneId;
    bool found = false;
    while (b >= 0) {
        if (b == rootBoneId) {
            found = true;
            break;
        }
        b = skeleton->getParent(b);
    }
    if (!found) {
        throw Exception("Solver2D.solveChain: tipBoneId is not a descendant of rootBoneId");
    }
}

bool Solver2D::solveChain(Skeleton2D *skeleton, int rootBoneId, int tipBoneId) {
    requireChain(skeleton, rootBoneId, tipBoneId);
    impl_->projectTargets(*skeleton->impl_);
    return impl_->solver.solveChain(skeleton->impl_->sk, skeleton->impl_->state,
                                    skeleton->impl_->boneAt(rootBoneId)->id, skeleton->impl_->boneAt(tipBoneId)->id);
}

void Solver2D::stepChain(Skeleton2D *skeleton, int rootBoneId, int tipBoneId, float dt) {
    requireChain(skeleton, rootBoneId, tipBoneId);
    impl_->projectTargets(*skeleton->impl_);
    impl_->solver.stepChain(skeleton->impl_->sk, skeleton->impl_->state, skeleton->impl_->boneAt(rootBoneId)->id,
                            skeleton->impl_->boneAt(tipBoneId)->id, dt);
}

int Solver2D::getTraceSize() const { return static_cast<int>(impl_->solver.traceSize()); }

void Solver2D::clearTrace() { impl_->solver.clearTrace(); }

// ---------------------------------------------------------------------------
// Solver3D
// ---------------------------------------------------------------------------

struct Solver3D::Impl : SolverStorage<3> {
    struct TipRotation {
        unsigned   boneId;
        ::ik::vec2 angles;
        float      weight;
    };
    std::optional<TipRotation> tipRotation;

    void projectTargets(const SkeletonStorage<3> &skeleton) {
        SolverStorage<3>::projectTargets(skeleton);
        if (tipRotation)
            solver.setTipRotation(nativeId(skeleton, tipRotation->boneId), tipRotation->angles, tipRotation->weight);
    }
};

Solver3D::Solver3D() : impl_(std::make_unique<Impl>()) {}
Solver3D::~Solver3D() = default;

void Solver3D::setKeepTrace(bool keep) {
    impl_->keepTrace = keep;
    impl_->solver.setKeepTrace(keep);
}

bool Solver3D::getKeepTrace() const { return impl_->keepTrace; }

void Solver3D::setMaxIterations(int iterations) {
    if (iterations < 0) {
        throw Exception("Solver3D.setMaxIterations: iterations must be >= 0");
    }
    impl_->maxIterations = iterations;
    impl_->solver.setMaxIterations(static_cast<unsigned>(iterations));
}

int Solver3D::getMaxIterations() const { return impl_->maxIterations; }

void Solver3D::setTolerance(float tol) {
    if (tol < 0.f) {
        throw Exception("Solver3D.setTolerance: tolerance must be >= 0");
    }
    impl_->tolerance = tol;
    impl_->solver.setTolerance(tol);
}

float Solver3D::getTolerance() const { return impl_->tolerance; }

void Solver3D::setForce(float force) {
    impl_->force = force;
    impl_->solver.setForce(force);
}

float Solver3D::getForce() const { return impl_->force; }

void Solver3D::setInfluence(float influence) {
    if (influence < 0.f || influence > 1.f) {
        throw Exception("Solver3D.setInfluence: influence must be in [0, 1]");
    }
    impl_->solver.setInfluence(influence);
}

float Solver3D::getInfluence() const { return impl_->solver.getInfluence(); }

void Solver3D::clearTargets() {
    impl_->targets.clear();
    impl_->solver.clearTargets();
}

void Solver3D::addTarget(int boneId, float x, float y, float z, float weight) {
    if (boneId < 0) {
        throw Exception("Solver3D.addTarget: boneId must be >= 0");
    }
    impl_->targets.push_back({static_cast<unsigned>(boneId), ::ik::vec3{x, y, z}, weight});
    impl_->targetsChanged = true;
}

int Solver3D::getTargetCount() const { return static_cast<int>(impl_->targets.size()); }

bool Solver3D::solve(Skeleton3D *skeleton) {
    if (!skeleton) {
        throw Exception("Solver3D.solve: skeleton is null");
    }
    impl_->projectTargets(*skeleton->impl_);
    return impl_->solver.solve(skeleton->impl_->sk, skeleton->impl_->state);
}

void Solver3D::step(Skeleton3D *skeleton, float dt) {
    if (!skeleton) {
        throw Exception("Solver3D.step: skeleton is null");
    }
    impl_->projectTargets(*skeleton->impl_);
    impl_->solver.step(skeleton->impl_->sk, skeleton->impl_->state, dt);
}

void Solver3D::requireChain(Skeleton3D *skeleton, int rootBoneId, int tipBoneId) const {
    if (!skeleton) {
        throw Exception("Solver3D.solveChain: skeleton is null");
    }
    if (rootBoneId < 0 || tipBoneId < 0) {
        throw Exception("Solver3D.solveChain: bone ids must be >= 0");
    }
    const int count = skeleton->getBoneCount();
    if (rootBoneId >= count || tipBoneId >= count) {
        throw Exception("Solver3D.solveChain: bone id out of range");
    }
    if (rootBoneId == tipBoneId) {
        throw Exception("Solver3D.solveChain: root and tip must differ");
    }
    int  b     = tipBoneId;
    bool found = false;
    while (b >= 0) {
        if (b == rootBoneId) {
            found = true;
            break;
        }
        b = skeleton->getParent(b);
    }
    if (!found) {
        throw Exception("Solver3D.solveChain: tipBoneId is not a descendant of rootBoneId");
    }
}

bool Solver3D::solveChain(Skeleton3D *skeleton, int rootBoneId, int tipBoneId) {
    requireChain(skeleton, rootBoneId, tipBoneId);
    impl_->projectTargets(*skeleton->impl_);
    return impl_->solver.solveChain(skeleton->impl_->sk, skeleton->impl_->state,
                                    skeleton->impl_->boneAt(rootBoneId)->id, skeleton->impl_->boneAt(tipBoneId)->id);
}

void Solver3D::stepChain(Skeleton3D *skeleton, int rootBoneId, int tipBoneId, float dt) {
    requireChain(skeleton, rootBoneId, tipBoneId);
    impl_->projectTargets(*skeleton->impl_);
    impl_->solver.stepChain(skeleton->impl_->sk, skeleton->impl_->state, skeleton->impl_->boneAt(rootBoneId)->id,
                            skeleton->impl_->boneAt(tipBoneId)->id, dt);
}

void Solver3D::setPole(float x, float y, float z, float weight) { impl_->solver.setPole(::ik::vec3{x, y, z}, weight); }

void Solver3D::clearPole() { impl_->solver.clearPole(); }

bool Solver3D::hasPole() const { return impl_->solver.hasPole(); }

float Solver3D::getPoleWeight() const { return impl_->solver.getPoleWeight(); }

void Solver3D::setTipRotation(int boneId, float yaw, float pitch, float weight) {
    if (boneId < 0) {
        throw Exception("Solver3D.setTipRotation: boneId must be >= 0");
    }
    impl_->tipRotation =
        Impl::TipRotation{static_cast<unsigned>(boneId), {yaw, pitch}, std::min(1.f, std::max(0.f, weight))};
}

void Solver3D::clearTipRotation() {
    impl_->tipRotation.reset();
    impl_->solver.clearTipRotation();
}

float Solver3D::getTipRotationWeight() const { return impl_->tipRotation ? impl_->tipRotation->weight : 0.f; }

int Solver3D::getTraceSize() const { return static_cast<int>(impl_->solver.traceSize()); }

void Solver3D::clearTrace() { impl_->solver.clearTrace(); }

}  // namespace eve::ik
