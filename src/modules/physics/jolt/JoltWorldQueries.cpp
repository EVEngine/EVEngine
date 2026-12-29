// Jolt requires its platform header before any other native header.
#include <Jolt/Jolt.h>

// Provider implementation dependencies.
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <algorithm>
#include <cmath>
#include "physics/World3D.h"
#include "physics/jolt/JoltQueryInternal.h"
#include "physics/jolt/JoltWorld.h"
namespace eve::physics::jolt {
namespace {
class ClosestAcceptedHits final : public JPH::AllHitCollisionCollector<JPH::CastRayCollector> {
    const State&  state;
    QueryFilter3D filter;
    uint64_t      maskBits;

public:
    ClosestAcceptedHits(const State& world, QueryFilter3D query, uint64_t mask)
        : state(world), filter(query), maskBits(mask) {}

    void AddHit(const JPH::RayCastResult& hit) override {
        if (!isAcceptedHit(state, hit.mBodyID, hit.mSubShapeID2, filter, maskBits)) return;
        if (!mHits.empty()) {
            if (hit.mFraction > mHits.front().mFraction) return;
            if (hit.mFraction < mHits.front().mFraction) mHits.clear();
        }
        mHits.push_back(hit);
        // Jolt uses a strict cutoff. Keep equal-distance candidates for the shape/triangle tie-break.
        UpdateEarlyOutFraction(std::min(GetEarlyOutFraction(), std::nextafter(hit.mFraction, 2.0f)));
    }
};
RayHit3D closestRayHit(const State& state, const JPH::RRayCast& ray, QueryFilter3D filter, uint64_t maskBits) {
    ClosestAcceptedHits hits(state, filter, maskBits);
    state.system.GetNarrowPhaseQuery().CastRay(ray, JPH::RayCastSettings(), hits);
    RayHit3D result;
    for (const auto& hit : hits.mHits) {
        const auto& native    = *state.system.GetBodyLockInterfaceNoLock().TryGetBody(hit.mBodyID);
        const auto  point     = ray.GetPointOnRay(hit.mFraction);
        auto        candidate = queryHit(state, hit.mBodyID, hit.mSubShapeID2, point,
                                         native.GetWorldSpaceSurfaceNormal(hit.mSubShapeID2, point), hit.mFraction);
        if (!result.hit ||
            std::tie(candidate.shapeId, candidate.triangleIndex) < std::tie(result.shapeId, result.triangleIndex))
            result = candidate;
    }
    return result;
}
}  // namespace
eve::Result<RayHit3D> WorldBackend::rayCastOwned(float x1, float y1, float z1, float x2, float y2, float z2,
                                                 QueryFilter3D filter) {
    if (!isValid()) return rejected<RayHit3D>("World expired", eve::DiagnosticCode::StaleHandle);
    if (!isFinite(x1, y1, z1) || !isFinite(x2, y2, z2))
        return rejected<RayHit3D>("Invalid ray", eve::DiagnosticCode::InvalidArgument);
    auto result  = closestRayHit(*state, {{x1, y1, z1}, {x2 - x1, y2 - y1, z2 - z1}}, filter, filter.maskBits);
    result.world = owner->runtimeHandle();
    return eve::Result<RayHit3D>::success(result);
}
eve::Result<int> WorldBackend::rayCastFiltered(float x1, float y1, float z1, float x2, float y2, float z2,
                                               uint64_t maskBits) {
    if (!isValid()) return rejected<int>("World expired", eve::DiagnosticCode::StaleHandle);
    if (!isFinite(x1, y1, z1) || !isFinite(x2, y2, z2))
        return rejected<int>("Invalid ray", eve::DiagnosticCode::InvalidArgument);
    const QueryFilter3D filter{owner->queryCategoryBits_, 0, owner->queryIgnoredBodyId_, owner->queryIgnoredShapeId_};
    const auto          r       = closestRayHit(*state, {{x1, y1, z1}, {x2 - x1, y2 - y1, z2 - z1}}, filter, maskBits);
    owner->rayHitBodyId_        = r.bodyId;
    owner->rayHitShapeId_       = r.shapeId;
    owner->rayHitShapeTag_      = r.shapeTag;
    owner->rayHitMaterialId_    = r.materialId;
    owner->rayHitTriangleIndex_ = r.triangleIndex;
    owner->rayHitX_             = r.x;
    owner->rayHitY_             = r.y;
    owner->rayHitZ_             = r.z;
    owner->rayHitNormalX_       = r.normalX;
    owner->rayHitNormalY_       = r.normalY;
    owner->rayHitNormalZ_       = r.normalZ;
    owner->rayHitFraction_      = r.fraction;
    return eve::Result<int>::success(r.bodyId);
}
eve::Result<int> WorldBackend::rayCastAll(float x1, float y1, float z1, float x2, float y2, float z2, int maxHits) {
    if (!isValid()) return rejected<int>("World expired", eve::DiagnosticCode::StaleHandle);
    if (!isFinite(x1, y1, z1) || !isFinite(x2, y2, z2) || maxHits < 1 || maxHits > 4096)
        return rejected<int>("Invalid ray", eve::DiagnosticCode::InvalidArgument);
    const JPH::RRayCast                                  ray({x1, y1, z1}, {x2 - x1, y2 - y1, z2 - z1});
    const QueryFilter3D filter{owner->queryCategoryBits_, owner->queryMaskBits_, owner->queryIgnoredBodyId_,
                               owner->queryIgnoredShapeId_};
    JPH::AllHitCollisionCollector<JPH::CastRayCollector> all;
    ClosestAcceptedHits                                  closest(*state, filter, filter.maskBits);
    auto&                                                hits = maxHits == 1 ? closest : all;
    state->system.GetNarrowPhaseQuery().CastRay(ray, JPH::RayCastSettings(), hits);
    auto& values = owner->rayResults_;
    values.clear();
    for (const auto& hit : hits.mHits) {
        if (maxHits != 1 && !isAcceptedHit(*state, hit.mBodyID, hit.mSubShapeID2, filter)) continue;
        const auto& native = *state->system.GetBodyLockInterfaceNoLock().TryGetBody(hit.mBodyID);
        const auto  point  = ray.GetPointOnRay(hit.mFraction);
        auto        r      = queryHit(*state, hit.mBodyID, hit.mSubShapeID2, point,
                                      native.GetWorldSpaceSurfaceNormal(hit.mSubShapeID2, point), hit.mFraction);
        values.push_back({r.bodyId, r.shapeId, r.shapeTag, r.materialId, r.triangleIndex, r.x, r.y, r.z, r.normalX,
                          r.normalY, r.normalZ, r.fraction});
    }
    std::sort(values.begin(), values.end(), [](const auto& a, const auto& b) {
        return std::tie(a.fraction, a.shapeId, a.triangleIndex) < std::tie(b.fraction, b.shapeId, b.triangleIndex);
    });
    if (values.size() > size_t(maxHits)) values.resize(size_t(maxHits));
    const auto r                = values.empty() ? World3D::RayResult{} : values.front();
    owner->rayHitBodyId_        = r.bodyId;
    owner->rayHitShapeId_       = r.shapeId;
    owner->rayHitShapeTag_      = r.shapeTag;
    owner->rayHitMaterialId_    = r.materialId;
    owner->rayHitTriangleIndex_ = r.triangleIndex;
    owner->rayHitX_             = r.x;
    owner->rayHitY_             = r.y;
    owner->rayHitZ_             = r.z;
    owner->rayHitNormalX_       = r.normalX;
    owner->rayHitNormalY_       = r.normalY;
    owner->rayHitNormalZ_       = r.normalZ;
    owner->rayHitFraction_      = r.fraction;
    return eve::Result<int>::success(static_cast<int>(owner->rayResults_.size()));
}
}  // namespace eve::physics::jolt
