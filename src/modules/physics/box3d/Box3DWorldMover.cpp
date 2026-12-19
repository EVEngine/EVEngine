// eve-hot-path
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <utility>
#include "physics/Joint3D.h"
#include "physics/Mechanism3D.h"
#include "physics/box3d/Box3DBody.h"
#include "physics/box3d/Box3DWorld.h"
#include "physics/box3d/Box3DWorldInternal.h"
namespace eve::physics::box3d {
using namespace world3d_detail;

void WorldBackend::do_setMoverUp(float x, float y, float z) {
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z))
        throw eve::Exception("World3D.setMoverUp: values must be finite");
    const float lengthSquared = x * x + y * y + z * z;
    if (lengthSquared <= 1e-12f) throw eve::Exception("World3D.setMoverUp: direction must be non-zero");
    const float inverseLength = 1.f / std::sqrt(lengthSquared);
    moverUp_                  = b3Vec3{x * inverseLength, y * inverseLength, z * inverseLength};
}

eve::Result<void> WorldBackend::setMoverUp(float x, float y, float z) {
    return checked("physics.world3d.setMoverUp", [&] {
        do_setMoverUp(x, y, z);
        return eve::Result<void>::success();
    });
}

CapsuleMove3D WorldBackend::solveCapsule(float ax, float ay, float az, float bx, float by, float bz, float radius,
                                         float dx, float dy, float dz, b3Vec3 up, float slopeCos, float &groundDot) {
    if (!std::isfinite(ax) || !std::isfinite(ay) || !std::isfinite(az) || !std::isfinite(bx) || !std::isfinite(by) ||
        !std::isfinite(bz) || !(radius > 0.f) || !std::isfinite(radius) || !std::isfinite(dx) || !std::isfinite(dy) ||
        !std::isfinite(dz))
        throw eve::Exception("World3D.moveCapsule: all values must be finite; radius > 0");

    CapsuleMove3D result;
    result.world = owner_->runtimeHandle_;

    constexpr int planeCapacity = 16;
    struct PlaneCollector {
        WorldBackend    *world = nullptr;
        b3CollisionPlane planes[planeCapacity]{};
        int              count      = 0;
        b3Vec3           steepNormals[planeCapacity]{};
        int              steepCount = 0;
        b3Vec3           desired    = b3Vec3_zero;
        b3Vec3           up         = b3Vec3_axisY;
        b3Vec3           bestNormal = b3Vec3_zero;
        float            bestDot    = 0.f;
        float            slopeCos   = 0.f;

        static bool callback(b3ShapeId shapeId, const b3PlaneResult *results, int resultCount, void *context) {
            auto *self = static_cast<PlaneCollector *>(context);
            if (b3Shape_IsSensor(shapeId) || self->world->do_shouldIgnoreQueryShape(shapeId)) return true;
            for (int i = 0; i < resultCount && self->count < planeCapacity; ++i) {
                const b3Plane &plane = results[i].plane;
                self->planes[self->count++] =
                    b3CollisionPlane{.plane = plane, .pushLimit = FLT_MAX, .push = 0.f, .clipVelocity = true};
                const float upDot = b3Dot(plane.normal, self->up);
                // Clip uphill intent independently of penetration recovery to avoid solver slop creep.
                if (upDot > 0.f && upDot < self->slopeCos && self->steepCount < planeCapacity) {
                    const b3Vec3 horizontal = plane.normal - upDot * self->up;
                    const float  length     = b3Length(horizontal);
                    if (length > 1e-6f) self->steepNormals[self->steepCount++] = (1.f / length) * horizontal;
                }
                const float d = b3Dot(plane.normal, self->desired);
                if (d < self->bestDot) {
                    self->bestDot    = d;
                    self->bestNormal = plane.normal;
                }
            }
            return true;
        }
    } collector;
    collector.world = this;
    collector.up       = up;
    collector.slopeCos = slopeCos;

    const b3Pos     start{ax, ay, az};
    b3Pos           current = start;
    const b3Pos     target{ax + dx, ay + dy, az + dz};
    b3Capsule       mover{b3Vec3_zero, b3Vec3{bx - ax, by - ay, bz - az}, radius};
    b3QueryFilter   filter           = do_makeQueryFilter();
    constexpr float toleranceSquared = 1e-8f;

    for (int pass = 0; pass < 5; ++pass) {
        collector.count   = 0;
        collector.steepCount = 0;
        collector.desired = target - current;
        b3World_CollideMover(worldId_, current, &mover, filter, &PlaneCollector::callback, &collector);
        result.planeCount += collector.count;
        result.constrained = result.constrained || collector.count > 0;

        b3Vec3 targetDelta = target - current;
        for (int i = 0; i < collector.steepCount; ++i) {
            const auto  normal = collector.steepNormals[i];
            const float inward = b3Dot(targetDelta, normal);
            if (inward < 0.f) targetDelta = targetDelta - inward * normal;
        }
        b3PlaneSolverResult solved      = b3SolvePlanes(targetDelta, collector.planes, collector.count);
        b3Vec3              delta       = solved.delta;
        struct MoverFilter {
            WorldBackend *world = nullptr;
            static bool   callback(b3ShapeId shapeId, void *context) {
                auto *self = static_cast<MoverFilter *>(context);
                return !b3Shape_IsSensor(shapeId) && !self->world->do_shouldIgnoreQueryShape(shapeId);
            }
        } moverFilter{this};
        const float fraction =
            b3World_CastMover(worldId_, current, &mover, delta, filter, &MoverFilter::callback, &moverFilter);
        if (fraction < 1.f) result.constrained = true;
        delta                    = fraction * delta;
        current                  = current + delta;
        result.iterations        = pass + 1;

        if (b3LengthSquared(delta) <= toleranceSquared) break;
        if (b3LengthSquared(target - current) <= toleranceSquared) break;
    }

    const b3Vec3 total = current - start;
    // Grounding describes support at the destination, not planes left behind.
    struct SupportCollector {
        WorldBackend *world  = nullptr;
        b3Vec3        up     = b3Vec3_axisY;
        b3Vec3        normal = b3Vec3_zero;
        float         upDot  = -1.f;

        static bool callback(b3ShapeId shapeId, const b3PlaneResult *results, int count, void *context) {
            auto *self = static_cast<SupportCollector *>(context);
            if (b3Shape_IsSensor(shapeId) || self->world->do_shouldIgnoreQueryShape(shapeId)) return true;
            for (int i = 0; i < count; ++i) {
                const float upDot = b3Dot(results[i].plane.normal, self->up);
                if (upDot > self->upDot) {
                    self->upDot  = upDot;
                    self->normal = results[i].plane.normal;
                }
            }
            return true;
        }
    } support{this, up};
    b3World_CollideMover(worldId_, current, &mover, filter, &SupportCollector::callback, &support);
    if (b3LengthSquared(collector.bestNormal) <= toleranceSquared) collector.bestNormal = support.normal;
    result.deltaX   = total.x;
    result.deltaY   = total.y;
    result.deltaZ   = total.z;
    result.normalX  = collector.bestNormal.x;
    result.normalY  = collector.bestNormal.y;
    result.normalZ  = collector.bestNormal.z;
    result.grounded = support.upDot >= slopeCos;
    groundDot       = support.upDot;
    return result;
}

eve::Result<bool> WorldBackend::moveCapsule(float ax, float ay, float az, float bx, float by, float bz, float radius,
                                            float dx, float dy, float dz) {
    return checked("physics.world3d.moveCapsule", [&] {
        float      groundDot     = -1.f;
        const auto result        = isValid() ? solveCapsule(ax, ay, az, bx, by, bz, radius, dx, dy, dz, moverUp_,
                                                            owner_->moverSlopeCos_, groundDot)
                                             : CapsuleMove3D{};
        owner_->moverDeltaX_     = result.deltaX;
        owner_->moverDeltaY_     = result.deltaY;
        owner_->moverDeltaZ_     = result.deltaZ;
        owner_->moverNormalX_    = result.normalX;
        owner_->moverNormalY_    = result.normalY;
        owner_->moverNormalZ_    = result.normalZ;
        owner_->moverPlaneCount_ = result.planeCount;
        owner_->moverIterations_ = result.iterations;
        owner_->moverGrounded_   = result.grounded;
        owner_->moverGroundDot_  = groundDot;
        return eve::Result<bool>::success(result.constrained);
    });
}

eve::Result<CapsuleMove3D> WorldBackend::moveCapsuleOwned(float ax, float ay, float az, float bx, float by, float bz,
                                                          float radius, float dx, float dy, float dz,
                                                          QueryFilter3D filter, CapsuleMovePolicy3D policy) {
    if (!isValid())
        return ownedQueryFailure<CapsuleMove3D>(eve::DiagnosticCode::StaleHandle, "physics world is no longer valid",
                                                "world");
    const float upLengthSquared = policy.upX * policy.upX + policy.upY * policy.upY + policy.upZ * policy.upZ;
    if (!std::isfinite(policy.upX) || !std::isfinite(policy.upY) || !std::isfinite(policy.upZ) ||
        upLengthSquared <= 1e-12f || !std::isfinite(policy.maxSlopeRadians) || policy.maxSlopeRadians < 0.f ||
        policy.maxSlopeRadians >= 1.57079633f)
        return ownedQueryFailure<CapsuleMove3D>(eve::DiagnosticCode::InvalidArgument, "capsule mover policy is invalid",
                                                "policy");
    try {
        ScopedQueryState3D queryState(*owner_, filter);
        const float        inverseUpLength = 1.f / std::sqrt(upLengthSquared);
        const b3Vec3       up{policy.upX * inverseUpLength, policy.upY * inverseUpLength, policy.upZ * inverseUpLength};
        float              groundDot = -1.f;
        return eve::Result<CapsuleMove3D>::success(
            solveCapsule(ax, ay, az, bx, by, bz, radius, dx, dy, dz, up, std::cos(policy.maxSlopeRadians), groundDot));
    } catch (const std::exception &error) {
        return ownedQueryFailure<CapsuleMove3D>(eve::DiagnosticCode::InvalidArgument, error.what(), "capsuleMove");
    }
}

ClothProbeStatus WorldBackend::do_pointProbeFiltered(float x, float y, float z, float radius, ClothContact3D *out,
                                                     uint64_t categoryBits, uint64_t maskBits) const {
    if (out) *out = ClothContact3D{};
    if (!isValid() || radius <= 0.f || !out) return ClothProbeStatus::Miss;

    const b3Vec3 target{x, y, z};
    for (Shape3D *s : owner_->shapes_) {
        if (!s || !s->isValid() || s->isSensor()) continue;
        if ((maskBits & s->getCategoryBits()) == 0 || (s->getMaskBits() & categoryBits) == 0) continue;
        // Box3D closest-point proxies are convex-only. Concave surfaces are handled by
        // swept queries (and rigid contact generation), not b3Shape_GetClosestPoint.
        const std::string kind = s->getKind();
        if (kind == "triangleMesh" || kind == "heightField") continue;
        const b3Vec3 closest = b3Shape_GetClosestPoint(box3d::Access::shapeId(*s), target);
        const b3Vec3 delta   = target - closest;
        const float  d       = std::sqrt(delta.x * delta.x + delta.y * delta.y + delta.z * delta.z);
        const float  depth   = radius - d;
        if (depth > 0.f && depth > out->depth) {
            out->hit   = true;
            out->depth = depth;
            if (d > 1e-6f) {
                out->nx = delta.x / d;
                out->ny = delta.y / d;
                out->nz = delta.z / d;
            } else {
                out->nx = 0.f;
                out->ny = 1.f;
                out->nz = 0.f;
            }
            out->body        = s->getBody();
            out->friction    = s->getFriction();
            out->restitution = s->getRestitution();
        }
    }
    return out->hit ? ClothProbeStatus::Hit : ClothProbeStatus::Miss;
}

eve::Result<ClothContact3D> WorldBackend::pointProbeFiltered(float x, float y, float z, float radius,
                                                             uint64_t categoryBits, uint64_t maskBits) const {
    return checked("physics.world3d.pointProbeFiltered", [&] {
        ClothContact3D hit;
        do_pointProbeFiltered(x, y, z, radius, &hit, categoryBits, maskBits);
        return eve::Result<ClothContact3D>::success(hit);
    });
}

}  // namespace eve::physics::box3d
