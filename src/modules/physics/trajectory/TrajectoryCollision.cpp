#include "physics/trajectory/TrajectoryCollision.h"

#include "common/AttachmentPoint.h"
#include "physics/Body3D.h"
#include "physics/Shape3D.h"
#include "physics/World3D.h"
#include "physics/World3DInternal.h"

#include <cmath>
#include <utility>

namespace eve::physics::trajectory {
namespace {

bool finiteSample(const TrajectorySample& sample) {
    return sample.valid && std::isfinite(sample.start.x) && std::isfinite(sample.start.y) &&
           std::isfinite(sample.start.z) && std::isfinite(sample.end.x) && std::isfinite(sample.end.y) &&
           std::isfinite(sample.end.z);
}

AttachmentPoint translation(const TrajectorySample& previous, const TrajectorySample& current) {
    return {current.start.x - previous.start.x, current.start.y - previous.start.y, current.start.z - previous.start.z};
}

Result<TrajectorySample> sampleColliderPose(const IAttachmentPointSource& source, const BoneColliderDefinition& def) {
    const bool sphere      = def.kind == BoneColliderShapeKind::Sphere;
    const bool oneBone     = def.endBoneName.empty();
    auto       firstOffset = def.localOffset;
    auto       lastOffset  = def.endLocalOffset;
    if (!sphere && oneBone) {
        lastOffset = firstOffset;
        firstOffset.y -= def.halfHeight;
        lastOffset.y += def.halfHeight;
    }

    auto start = source.sampleAttachmentPoint(def.boneName, firstOffset);
    if (!start) return Result<TrajectorySample>::failure(start.status());
    TrajectorySample sample{start.value(), start.value(), true};
    if (!sphere) {
        const auto& endBone = oneBone ? def.boneName : def.endBoneName;
        auto        end     = source.sampleAttachmentPoint(endBone, lastOffset);
        if (!end) return Result<TrajectorySample>::failure(end.status());
        sample.end = end.value();
    }
    if (!finiteSample(sample))
        return Result<TrajectorySample>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "trajectory sample is non-finite", "sample"));
    return Result<TrajectorySample>::success(sample);
}

}  // namespace

TrajectoryCollisionRuntime::TrajectoryCollisionRuntime(World3D& world)
    : world_(&world),
      worldLifetime_(world.lifetimeToken()),
      worldHandle_(world.runtimeHandle()),
      worldEpoch_(world.queryEpoch()) {}

TrajectoryCollisionRuntime::~TrajectoryCollisionRuntime() = default;

World3D* TrajectoryCollisionRuntime::liveWorld() const noexcept {
    auto lifetime = worldLifetime_.lock();
    if (!lifetime || !world_ || !world_->isValid() || world_->runtimeHandle() != worldHandle_ ||
        world_->queryEpoch() != worldEpoch_)
        return nullptr;
    return world_;
}

Result<void> TrajectoryCollisionRuntime::registerCollider(BoneColliderDefinition definition) {
    auto valid = definition.validate();
    if (!valid) return Result<void>::failure(valid.status());

    std::vector<std::pair<ArmedCollider*, TrajectorySample>> samples;
    if (colliders_.contains(definition.colliderId)) {
        for (auto& [key, armed] : armed_) {
            if (std::get<1>(key) != definition.colliderId) continue;
            auto sample = sampleCollider(armed.subject, definition);
            if (!sample) return Result<void>::failure(sample.status());
            samples.emplace_back(&armed, sample.value());
        }
    }
    colliders_[definition.colliderId] = std::move(definition);
    for (const auto& [armed, sample] : samples) armed->current = sample;
    return Result<void>::success();
}

Result<void> TrajectoryCollisionRuntime::unregisterCollider(std::string_view colliderId) {
    if (colliderId.empty())
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "bone collider id is empty", "colliderId"));
    const std::string id(colliderId);
    const auto found = colliders_.find(id);
    if (found == colliders_.end())
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::NotFound, "bone collider catalog entry missing", id));

    for (auto it = armed_.begin(); it != armed_.end();) {
        if (it->second.colliderId == id)
            it = armed_.erase(it);
        else
            ++it;
    }
    for (auto it = hitMemory_.begin(); it != hitMemory_.end();) {
        if (std::get<1>(it->first) == id)
            it = hitMemory_.erase(it);
        else
            ++it;
    }
    colliders_.erase(found);
    return Result<void>::success();
}

Result<void> TrajectoryCollisionRuntime::bindPoseSource(SubjectRef subject, IAttachmentPointSource& source) {
    if (!subject.isValid())
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "trajectory subject is nil", "subject"));
    const std::string subjectKey   = subject.format();
    const auto [binding, inserted] = poses_.try_emplace(subjectKey, &source);
    if (inserted || binding->second == &source) return Result<void>::success();

    std::vector<std::pair<ArmedCollider*, TrajectorySample>> samples;
    for (auto& [key, armed] : armed_) {
        if (std::get<0>(key) != subjectKey) continue;
        auto sample = sampleColliderPose(source, colliders_.at(armed.colliderId));
        if (!sample) return Result<void>::failure(sample.status());
        samples.emplace_back(&armed, sample.value());
    }
    binding->second = &source;
    for (const auto& [armed, sample] : samples) armed->current = sample;
    return Result<void>::success();
}

Result<void> TrajectoryCollisionRuntime::clearPoseSource(SubjectRef subject) {
    if (!subject.isValid())
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "trajectory subject is nil", "subject"));
    const std::string key = subject.format();
    poses_.erase(key);
    for (auto it = armed_.begin(); it != armed_.end();) {
        if (std::get<0>(it->first) == key)
            it = armed_.erase(it);
        else
            ++it;
    }
    for (auto it = hitMemory_.begin(); it != hitMemory_.end();) {
        if (std::get<0>(it->first) == key)
            it = hitMemory_.erase(it);
        else
            ++it;
    }
    return Result<void>::success();
}

Result<TrajectorySample> TrajectoryCollisionRuntime::sampleCollider(
    SubjectRef subject, const BoneColliderDefinition& def) const {
    const auto poseIt = poses_.find(subject.format());
    if (poseIt == poses_.end())
        return Result<TrajectorySample>::failure(Diagnostic::error(
            DiagnosticCode::PreconditionViolation, "trajectory pose source is unbound", subject.format()));
    return sampleColliderPose(*poseIt->second, def);
}

Result<void> TrajectoryCollisionRuntime::arm(SubjectRef subject, std::string_view colliderId) {
    if (!subject.isValid())
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "trajectory subject is nil", "subject"));
    if (colliderId.empty())
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "bone collider id is empty", "colliderId"));
    const std::string id(colliderId);
    const auto        catalog = colliders_.find(id);
    if (catalog == colliders_.end())
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::NotFound, "bone collider catalog entry missing", id));
    if (!liveWorld())
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::StaleHandle, "trajectory world was destroyed or restored", "world"));

    auto sample = sampleCollider(subject, catalog->second);
    if (!sample) return Result<void>::failure(sample.status());
    ArmedKey key{subject.format(), id};
    ArmedCollider armed;
    armed.subject    = subject;
    armed.colliderId = id;
    armed.current    = sample.value();
    armed_[key]      = std::move(armed);
    return Result<void>::success();
}

Result<void> TrajectoryCollisionRuntime::disarm(SubjectRef subject, std::string_view colliderId) {
    if (!subject.isValid())
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "trajectory subject is nil", "subject"));
    if (colliderId.empty())
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "bone collider id is empty", "colliderId"));
    const std::string id(colliderId);
    const ArmedKey    key{subject.format(), id};
    const auto        found = armed_.find(key);
    if (found == armed_.end())
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::NotFound, "armed bone collider is missing", id));
    armed_.erase(found);
    for (auto it = hitMemory_.begin(); it != hitMemory_.end();) {
        if (std::get<0>(it->first) == subject.format() && std::get<1>(it->first) == id)
            it = hitMemory_.erase(it);
        else
            ++it;
    }
    return Result<void>::success();
}

void TrajectoryCollisionRuntime::sweepArmed(World3D& world, const ArmedCollider& armed,
                                            const BoneColliderDefinition& def, AttachmentPoint delta,
                                            std::vector<TrajectoryHit>& outHits) {
    const auto& previous = armed.current;
    // Stationary frame: still overlap-test with a zero-length cast so resting contacts register once.
    QueryFilter3D filter;
    filter.categoryBits  = def.categoryBits;
    filter.maskBits      = def.maskBits;
    filter.ignoredBodyId = def.ignoredBodyId;

    world3d_detail::ScopedQueryState3D scoped(world, filter);
    int hitCount = 0;
    if (def.kind == BoneColliderShapeKind::Sphere) {
        hitCount = world.castSphereAll(previous.start.x, previous.start.y, previous.start.z, def.radius, delta.x,
                                       delta.y, delta.z, def.maxHits);
    } else {
        // Capsule endpoints move by the same translation as the start sample. Dual-socket blades
        // whose endpoints diverge within one frame are approximated by the start delta (UE5
        // single-sweep weapon traces use the same previous→current translation).
        hitCount =
            world.castCapsuleAll(previous.start.x, previous.start.y, previous.start.z, previous.end.x, previous.end.y,
                                 previous.end.z, def.radius, delta.x, delta.y, delta.z, def.maxHits);
    }

    for (int i = 0; i < hitCount; ++i) {
        const int bodyId  = world.getShapeCastResultBodyId(i);
        const int shapeId = world.getShapeCastResultShapeId(i);
        HitMemoryKey memory{armed.subject.format(), armed.colliderId, bodyId, shapeId};
        if (hitMemory_.contains(memory)) continue;
        hitMemory_[memory] = true;

        TrajectoryHit hit;
        hit.subject     = armed.subject;
        hit.colliderId  = armed.colliderId;
        hit.world       = worldHandle_;
        hit.bodyId      = bodyId;
        hit.shapeId     = shapeId;
        hit.shapeTag    = world.getShapeCastResultShapeTag(i);
        hit.materialId  = world.getShapeCastResultMaterialId(i);
        hit.x           = world.getShapeCastResultX(i);
        hit.y           = world.getShapeCastResultY(i);
        hit.z           = world.getShapeCastResultZ(i);
        hit.normalX     = world.getShapeCastResultNormalX(i);
        hit.normalY     = world.getShapeCastResultNormalY(i);
        hit.normalZ     = world.getShapeCastResultNormalZ(i);
        hit.fraction    = world.getShapeCastResultFraction(i);
        if (Body3D* body = world.findBodyById(bodyId)) hit.body = body->runtimeHandle();
        if (Shape3D* shape = world.findShapeById(shapeId)) hit.shape = shape->runtimeHandle();
        outHits.push_back(std::move(hit));
    }
}

Result<TrajectoryFrame> TrajectoryCollisionRuntime::advance(SimulationTick tick) {
    if (tick.value() < lastTick_.value())
        return Result<TrajectoryFrame>::failure(Diagnostic::error(
            DiagnosticCode::InvalidArgument, "trajectory tick must be non-decreasing", "tick"));
    World3D* world = liveWorld();
    if (!world)
        return Result<TrajectoryFrame>::failure(
            Diagnostic::error(DiagnosticCode::StaleHandle, "trajectory world was destroyed or restored", "world"));

    TrajectoryFrame frame;
    frame.tick = tick;

    struct PendingSweep {
        ArmedCollider&                armed;
        const BoneColliderDefinition& definition;
        TrajectorySample              sample;
        AttachmentPoint               delta;
    };
    std::vector<PendingSweep> pending;
    pending.reserve(armed_.size());
    for (auto& [key, armed] : armed_) {
        (void)key;
        const auto catalog = colliders_.find(armed.colliderId);
        if (catalog == colliders_.end())
            return Result<TrajectoryFrame>::failure(Diagnostic::error(
                DiagnosticCode::NotFound, "armed bone collider catalog entry missing", armed.colliderId));

        auto sample = sampleCollider(armed.subject, catalog->second);
        if (!sample) return Result<TrajectoryFrame>::failure(sample.status());
        const AttachmentPoint delta = translation(armed.current, sample.value());
        if (!std::isfinite(delta.x) || !std::isfinite(delta.y) || !std::isfinite(delta.z))
            return Result<TrajectoryFrame>::failure(
                Diagnostic::error(DiagnosticCode::InvalidArgument, "trajectory translation is non-finite", "sample"));
        pending.push_back({armed, catalog->second, sample.value(), delta});
    }
    for (const auto& sweep : pending) {
        sweepArmed(*world, sweep.armed, sweep.definition, sweep.delta, frame.hits);
        sweep.armed.current = sweep.sample;
    }

    lastTick_ = tick;
    return Result<TrajectoryFrame>::success(std::move(frame));
}

Result<TrajectorySample> TrajectoryCollisionRuntime::sampleArmed(SubjectRef subject,
                                                                 std::string_view colliderId) const {
    if (!liveWorld())
        return Result<TrajectorySample>::failure(
            Diagnostic::error(DiagnosticCode::StaleHandle, "trajectory world was destroyed or restored", "world"));
    if (!subject.isValid())
        return Result<TrajectorySample>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "trajectory subject is nil", "subject"));
    if (colliderId.empty())
        return Result<TrajectorySample>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "bone collider id is empty", "colliderId"));
    const ArmedKey key{subject.format(), std::string(colliderId)};
    const auto     found = armed_.find(key);
    if (found == armed_.end())
        return Result<TrajectorySample>::failure(
            Diagnostic::error(DiagnosticCode::NotFound, "armed bone collider sample missing",
                              std::string(colliderId)));
    return Result<TrajectorySample>::success(found->second.current);
}

}  // namespace eve::physics::trajectory
