#include "physics/Physics.h"
#if defined(EVE_PHYSICS_HAS_MODEL3D)
#include "model3d/ModelData.h"
#include "physics/ModelCollider.h"
#endif
#include "common/SdfField3D.h"
#include "physics/Body.h"
#include "physics/Body3D.h"
#include "physics/DistanceField3D.h"
#include "physics/DistanceField3DSdf.h"
#include "physics/Fixture.h"
#include "physics/Fluid2D.h"
#include "physics/Joint2D.h"
#include "physics/Joint3D.h"
#include "physics/Mechanism2D.h"
#include "physics/Mechanism3D.h"
#include "physics/PhysicsCapabilities.h"
#include "physics/Shape3D.h"
#include "physics/TerrainLoadGravity.h"
#include "physics/World.h"
#include "physics/World3D.h"
#include "physics/backend/bake/script/PhysicsBake.h"
#include "physics/bake_recording/PhysicsBakeRecording.h"
#include "physics/forces/ForceBindings.h"
#include "physics/mechanics/Coupling3DBindings.h"
#include "physics/mechanics/Joint2DBindings.h"
#include "physics/softbody/SoftBody3D.h"
#include "physics/softbody/graphics/SoftBody3DRenderer.h"

#include "common/Exception.h"
#include "common/SquirrelBinding.h"
#include "physics/WorldSphereSweepScript.h"

#include <simplesquirrel/simplesquirrel.hpp>

#include <algorithm>
#include <utility>
#include <vector>

namespace eve::physics {

Physics::Physics() { registerPhysicsCapabilities(); }

Module_IMPL(Physics, new Physics());

void Physics::setMeter(float pixelsPerMeter) {
    if (pixelsPerMeter <= 0.f) throw Exception("Physics.setMeter: pixelsPerMeter must be > 0");
    meter_ = pixelsPerMeter;
}

float Physics::getMeter() const { return meter_; }

DistanceField3D* Physics::newDistanceField3D(int width, int height, int depth, float cellSize, float originX,
                                             float originY, float originZ, float outsideDistance) {
    return new DistanceField3D(width, height, depth, cellSize, originX, originY, originZ, outsideDistance);
}

SoftBody3D* Physics::newSoftBody3D(int cols, int rows, int layers, float spacing, float originX, float originY,
                                   float originZ) {
    auto created = SoftBody3D::create(cols, rows, layers, spacing, originX, originY, originZ);
    if (!created) throw Exception("%s", created.status().describe().c_str());
    return std::move(created).takeValue().release();
}

SoftBody3DRenderer* Physics::newSoftBody3DRenderer(SoftBody3D* body) { return new SoftBody3DRenderer(body); }

Fluid2D* Physics::newFluid2D(int capacity) { return new Fluid2D(capacity); }

void Physics::expose(ssq::Table& table) {
    PhysicsBake::expose(table);
    PhysicsBakeRecording::expose(table);
    exposeForceBindings(table);
    exposeJoint2DBindings(table);
    exposeCoupling3DBindings(table);
    auto cls = table.addClass(name, Physics::create, false);
    expose(cls);
    cls.addFunc("bake", [](Physics*) { return PhysicsBake::create(); });
    cls.addFunc("bakeRecording", [](Physics*) { return PhysicsBakeRecording::create(); });
    auto terrainLoadState = table.addClass<TerrainLoadGravityState>("TerrainLoadGravityState");
    terrainLoadState.addFunc("isMonitoring", &TerrainLoadGravityState::isMonitoring);
    terrainLoadState.addFunc("isActivationScheduled", &TerrainLoadGravityState::isActivationScheduled);
    terrainLoadState.addFunc("isCompleted", &TerrainLoadGravityState::isCompleted);
    terrainLoadState.addFunc("getDelayElapsed", &TerrainLoadGravityState::getDelayElapsed);
    table.addFunc("beginTerrainLoadGravity",
                  [vm = table.getHandle()](TerrainLoadGravityState* state, Body3D* body, bool terrainFound) {
                      return eve::script::projectResult(vm, beginTerrainLoadGravity(state, body, terrainFound));
                  });
    table.addFunc("advanceTerrainLoadGravity", [vm = table.getHandle()](TerrainLoadGravityState* state, Body3D* body,
                                                                        bool terrainLoaded, float dt, float delay) {
        return eve::script::projectResult(vm, advanceTerrainLoadGravity(state, body, terrainLoaded, dt, delay),
                                          [](bool activated) { return eve::Value(activated); });
    });

    auto world = table.addClass<World>("World", std::function<World*()>([]() -> World* { return nullptr; }), true);
    world.addFunc("update", &World::update);
    world.addFunc("updateFull", &World::updateFull);
    world.addFunc("setGravity", &World::setGravity);
    world.addFunc("getGravityX", &World::getGravityX);
    world.addFunc("getGravityY", &World::getGravityY);
    world.addFunc("setMeter", &World::setMeter);
    world.addFunc("getMeter", &World::getMeter);
    world.addFunc("newBody", &World::newBody);
    world.addFunc("newDistanceJoint", &World::newDistanceJoint);
    world.addFunc("newRevoluteJoint", &World::newRevoluteJoint);
    world.addFunc("newPrismaticJoint", &World::newPrismaticJoint);
    world.addFunc("newWeldJoint", &World::newWeldJoint);
    world.addFunc("newWheelJoint", &World::newWheelJoint);
    world.addFunc("newMotorJoint", &World::newMotorJoint);
    world.addFunc("newGearJoint", &World::newGearJoint);
    world.addFunc("newShaft", &World::newShaft);
    world.addFunc("newRatchet", &World::newRatchet);
    world.addFunc("newCrankSlider", &World::newCrankSlider);
    world.addFunc("destroyBody", &World::destroyBody);
    world.addFunc("destroy", &World::destroy);
    world.addFunc("drawDebug", &World::drawDebug);
    world.addFunc("rayCast", &World::rayCast);
    world.addFunc("hasRayHit", &World::hasRayHit);
    world.addFunc("getRayHitBodyId", &World::getRayHitBodyId);
    world.addFunc("getRayHitX", &World::getRayHitX);
    world.addFunc("getRayHitY", &World::getRayHitY);
    world.addFunc("getRayHitNormalX", &World::getRayHitNormalX);
    world.addFunc("getRayHitNormalY", &World::getRayHitNormalY);
    world.addFunc("getRayHitFraction", &World::getRayHitFraction);
    world.addFunc("queryAABB", &World::queryAABB);
    world.addFunc("getQueryCount", &World::getQueryCount);
    world.addFunc("getQueryBodyId", &World::getQueryBodyId);
    world.addFunc("getBeginContactCount", &World::getBeginContactCount);
    world.addFunc("getBeginContactBodyAId", &World::getBeginContactBodyAId);
    world.addFunc("getBeginContactBodyBId", &World::getBeginContactBodyBId);
    world.addFunc("getBeginContactFixtureATag", &World::getBeginContactFixtureATag);
    world.addFunc("getBeginContactFixtureBTag", &World::getBeginContactFixtureBTag);
    world.addFunc("getEndContactCount", &World::getEndContactCount);
    world.addFunc("getEndContactBodyAId", &World::getEndContactBodyAId);
    world.addFunc("getEndContactBodyBId", &World::getEndContactBodyBId);
    world.addFunc("getEndContactFixtureATag", &World::getEndContactFixtureATag);
    world.addFunc("getEndContactFixtureBTag", &World::getEndContactFixtureBTag);
    world.addFunc("getBeginTriggerCount", &World::getBeginTriggerCount);
    world.addFunc("getBeginTriggerSensorBodyId", &World::getBeginTriggerSensorBodyId);
    world.addFunc("getBeginTriggerVisitorBodyId", &World::getBeginTriggerVisitorBodyId);
    world.addFunc("getBeginTriggerSensorFixtureTag", &World::getBeginTriggerSensorFixtureTag);
    world.addFunc("getBeginTriggerVisitorFixtureTag", &World::getBeginTriggerVisitorFixtureTag);
    world.addFunc("getEndTriggerCount", &World::getEndTriggerCount);
    world.addFunc("getEndTriggerSensorBodyId", &World::getEndTriggerSensorBodyId);
    world.addFunc("getEndTriggerVisitorBodyId", &World::getEndTriggerVisitorBodyId);
    world.addFunc("getEndTriggerSensorFixtureTag", &World::getEndTriggerSensorFixtureTag);
    world.addFunc("getEndTriggerVisitorFixtureTag", &World::getEndTriggerVisitorFixtureTag);
    world.addFunc("getImpactCount", &World::getImpactCount);
    world.addFunc("getImpactBodyAId", &World::getImpactBodyAId);
    world.addFunc("getImpactBodyBId", &World::getImpactBodyBId);
    world.addFunc("getImpactFixtureATag", &World::getImpactFixtureATag);
    world.addFunc("getImpactFixtureBTag", &World::getImpactFixtureBTag);
    world.addFunc("getImpactPointX", &World::getImpactPointX);
    world.addFunc("getImpactPointY", &World::getImpactPointY);
    world.addFunc("getImpactNormalX", &World::getImpactNormalX);
    world.addFunc("getImpactNormalY", &World::getImpactNormalY);
    world.addFunc("getImpactRelativeNormalSpeed", &World::getImpactRelativeNormalSpeed);
    world.addFunc("getImpactNormalImpulse", &World::getImpactNormalImpulse);
    world.addFunc("getImpactTangentImpulse", &World::getImpactTangentImpulse);
    world.addFunc("clearContactEvents", &World::clearContactEvents);

    auto world3 =
        table.addClass<World3D>("World3D", std::function<World3D*()>([]() -> World3D* { return nullptr; }), true);
    world3.addFunc("queryToken", &World3D::queryToken);
    world3.addFunc("applySweepContactImpulse",
                   [](World3D* self, ssq::Object event, float ix, float iy, float iz, float px, float py, float pz) {
                       return projectSweepContactImpulse(self, event, {ix, iy, iz}, {px, py, pz});
                   });
    world3.addFunc("update", &World3D::update);
    world3.addFunc("updateFull", &World3D::updateFull);
    world3.addFunc("setGravity", &World3D::setGravity);
    world3.addFunc("getGravityX", &World3D::getGravityX);
    world3.addFunc("getGravityY", &World3D::getGravityY);
    world3.addFunc("getGravityZ", &World3D::getGravityZ);
    world3.addFunc("setContinuousCollisionEnabled", &World3D::setContinuousCollisionEnabled);
    world3.addFunc("isContinuousCollisionEnabled", &World3D::isContinuousCollisionEnabled);
    world3.addFunc("setRestitutionThreshold", &World3D::setRestitutionThreshold);
    world3.addFunc("getRestitutionThreshold", &World3D::getRestitutionThreshold);
    world3.addFunc("setHitEventThreshold", &World3D::setHitEventThreshold);
    world3.addFunc("getHitEventThreshold", &World3D::getHitEventThreshold);
    world3.addFunc("setBodyPairCollisionEnabled", &World3D::setBodyPairCollisionEnabled);
    world3.addFunc("isBodyPairCollisionEnabled", &World3D::isBodyPairCollisionEnabled);
    world3.addFunc("setShapePairCollisionEnabled", &World3D::setShapePairCollisionEnabled);
    world3.addFunc("isShapePairCollisionEnabled", &World3D::isShapePairCollisionEnabled);
    world3.addFunc("setContactTuning", &World3D::setContactTuning);
    world3.addFunc("getContactHertz", &World3D::getContactHertz);
    world3.addFunc("getContactDampingRatio", &World3D::getContactDampingRatio);
    world3.addFunc("getContactPushOutSpeed", &World3D::getContactPushOutSpeed);
    world3.addFunc("setContactRecycleDistance", &World3D::setContactRecycleDistance);
    world3.addFunc("getContactRecycleDistance", &World3D::getContactRecycleDistance);
    world3.addFunc("setMaximumLinearSpeed", &World3D::setMaximumLinearSpeed);
    world3.addFunc("getMaximumLinearSpeed", &World3D::getMaximumLinearSpeed);
    world3.addFunc("setWarmStartingEnabled", &World3D::setWarmStartingEnabled);
    world3.addFunc("isWarmStartingEnabled", &World3D::isWarmStartingEnabled);
    world3.addFunc("explode", &World3D::explode);
    world3.addFunc("getExplosionResultCount", &World3D::getExplosionResultCount);
    world3.addFunc("getExplosionResultBodyId", &World3D::getExplosionResultBodyId);
    world3.addFunc("getExplosionResultDeltaVelocityX", &World3D::getExplosionResultDeltaVelocityX);
    world3.addFunc("getExplosionResultDeltaVelocityY", &World3D::getExplosionResultDeltaVelocityY);
    world3.addFunc("getExplosionResultDeltaVelocityZ", &World3D::getExplosionResultDeltaVelocityZ);
    world3.addFunc("getExplosionResultDeltaAngularVelocityX", &World3D::getExplosionResultDeltaAngularVelocityX);
    world3.addFunc("getExplosionResultDeltaAngularVelocityY", &World3D::getExplosionResultDeltaAngularVelocityY);
    world3.addFunc("getExplosionResultDeltaAngularVelocityZ", &World3D::getExplosionResultDeltaAngularVelocityZ);
    world3.addFunc("getBoundsMinX", &World3D::getBoundsMinX);
    world3.addFunc("getBoundsMinY", &World3D::getBoundsMinY);
    world3.addFunc("getBoundsMinZ", &World3D::getBoundsMinZ);
    world3.addFunc("getBoundsMaxX", &World3D::getBoundsMaxX);
    world3.addFunc("getBoundsMaxY", &World3D::getBoundsMaxY);
    world3.addFunc("getBoundsMaxZ", &World3D::getBoundsMaxZ);
    world3.addFunc("getBodyCount", &World3D::getBodyCount);
    world3.addFunc("getShapeCount", &World3D::getShapeCount);
    world3.addFunc("getContactCount", &World3D::getContactCount);
    world3.addFunc("getJointCount", &World3D::getJointCount);
    world3.addFunc("getIslandCount", &World3D::getIslandCount);
    world3.addFunc("getAwakeBodyCount", &World3D::getAwakeBodyCount);
    world3.addFunc("getAwakeContactCount", &World3D::getAwakeContactCount);
    world3.addFunc("getRecycledContactCount", &World3D::getRecycledContactCount);
    world3.addFunc("getStaticTreeHeight", &World3D::getStaticTreeHeight);
    world3.addFunc("getDynamicTreeHeight", &World3D::getDynamicTreeHeight);
    world3.addFunc("getMemoryByteCount", &World3D::getMemoryByteCount);
    world3.addFunc("getProfileStepMs", &World3D::getProfileStepMs);
    world3.addFunc("getProfilePairsMs", &World3D::getProfilePairsMs);
    world3.addFunc("getProfileCollideMs", &World3D::getProfileCollideMs);
    world3.addFunc("getProfileSolveMs", &World3D::getProfileSolveMs);
    world3.addFunc("getProfileBulletsMs", &World3D::getProfileBulletsMs);
    world3.addFunc("getProfileSensorsMs", &World3D::getProfileSensorsMs);
    world3.addFunc("newBody", &World3D::newBody);
    world3.addFunc("newDistanceJoint", &World3D::newDistanceJoint);
    world3.addFunc("newRevoluteJoint", &World3D::newRevoluteJoint);
    world3.addFunc("newPrismaticJoint", &World3D::newPrismaticJoint);
    world3.addFunc("newSphericalJoint", &World3D::newSphericalJoint);
    world3.addFunc("newWheelJoint", &World3D::newWheelJoint);
    world3.addFunc("newWeldJoint", &World3D::newWeldJoint);
    world3.addFunc("newMotorJoint", &World3D::newMotorJoint);
    world3.addFunc("newParallelJoint", &World3D::newParallelJoint);
    world3.addFunc("newFilterJoint", &World3D::newFilterJoint);
    world3.addFunc("newShaft", &World3D::newShaft);
    world3.addFunc("newRatchet", &World3D::newRatchet);
    world3.addFunc("newCrankSlider", &World3D::newCrankSlider);
    world3.addFunc("destroyBody", &World3D::destroyBody);
    world3.addFunc("destroy", &World3D::destroy);
    world3.addFunc("rayCast", &World3D::rayCast);
    world3.addFunc("rayCastAll", &World3D::rayCastAll);
    world3.addFunc("hasRayHit", &World3D::hasRayHit);
    world3.addFunc("getRayHitBodyId", &World3D::getRayHitBodyId);
    world3.addFunc("getRayHitShapeId", &World3D::getRayHitShapeId);
    world3.addFunc("getRayHitShapeTag", &World3D::getRayHitShapeTag);
    world3.addFunc("getRayHitMaterialId", &World3D::getRayHitMaterialId);
    world3.addFunc("getRayHitTriangleIndex", &World3D::getRayHitTriangleIndex);
    world3.addFunc("getRayHitX", &World3D::getRayHitX);
    world3.addFunc("getRayHitY", &World3D::getRayHitY);
    world3.addFunc("getRayHitZ", &World3D::getRayHitZ);
    world3.addFunc("getRayHitNormalX", &World3D::getRayHitNormalX);
    world3.addFunc("getRayHitNormalY", &World3D::getRayHitNormalY);
    world3.addFunc("getRayHitNormalZ", &World3D::getRayHitNormalZ);
    world3.addFunc("getRayHitFraction", &World3D::getRayHitFraction);
    world3.addFunc("getRayResultCount", &World3D::getRayResultCount);
    world3.addFunc("getRayResultBodyId", &World3D::getRayResultBodyId);
    world3.addFunc("getRayResultShapeId", &World3D::getRayResultShapeId);
    world3.addFunc("getRayResultShapeTag", &World3D::getRayResultShapeTag);
    world3.addFunc("getRayResultMaterialId", &World3D::getRayResultMaterialId);
    world3.addFunc("getRayResultTriangleIndex", &World3D::getRayResultTriangleIndex);
    world3.addFunc("getRayResultX", &World3D::getRayResultX);
    world3.addFunc("getRayResultY", &World3D::getRayResultY);
    world3.addFunc("getRayResultZ", &World3D::getRayResultZ);
    world3.addFunc("getRayResultNormalX", &World3D::getRayResultNormalX);
    world3.addFunc("getRayResultNormalY", &World3D::getRayResultNormalY);
    world3.addFunc("getRayResultNormalZ", &World3D::getRayResultNormalZ);
    world3.addFunc("getRayResultFraction", &World3D::getRayResultFraction);
    world3.addFunc("queryAABB", &World3D::queryAABB);
    world3.addFunc("querySphere", &World3D::querySphere);
    world3.addFunc("queryCapsule", &World3D::queryCapsule);
    world3.addFunc("queryBox", &World3D::queryBox);
    world3.addFunc("castSphere", &World3D::castSphere);
    world3.addFunc("castSphereAll", &World3D::castSphereAll);
    world3.addFunc("castCapsule", &World3D::castCapsule);
    world3.addFunc("castCapsuleAll", &World3D::castCapsuleAll);
    world3.addFunc("castBox", &World3D::castBox);
    world3.addFunc("castBoxAll", &World3D::castBoxAll);
    world3.addFunc("closestPoint", &World3D::closestPoint);
    world3.addFunc("hasClosestPoint", &World3D::hasClosestPoint);
    world3.addFunc("getClosestBodyId", &World3D::getClosestBodyId);
    world3.addFunc("getClosestShapeId", &World3D::getClosestShapeId);
    world3.addFunc("getClosestShapeTag", &World3D::getClosestShapeTag);
    world3.addFunc("getClosestX", &World3D::getClosestX);
    world3.addFunc("getClosestY", &World3D::getClosestY);
    world3.addFunc("getClosestZ", &World3D::getClosestZ);
    world3.addFunc("getClosestNormalX", &World3D::getClosestNormalX);
    world3.addFunc("getClosestNormalY", &World3D::getClosestNormalY);
    world3.addFunc("getClosestNormalZ", &World3D::getClosestNormalZ);
    world3.addFunc("getClosestDistance", &World3D::getClosestDistance);
    world3.addFunc("hasShapeCastHit", &World3D::hasShapeCastHit);
    world3.addFunc("getShapeCastBodyId", &World3D::getShapeCastBodyId);
    world3.addFunc("getShapeCastShapeId", &World3D::getShapeCastShapeId);
    world3.addFunc("getShapeCastShapeTag", &World3D::getShapeCastShapeTag);
    world3.addFunc("getShapeCastMaterialId", &World3D::getShapeCastMaterialId);
    world3.addFunc("getShapeCastTriangleIndex", &World3D::getShapeCastTriangleIndex);
    world3.addFunc("getShapeCastX", &World3D::getShapeCastX);
    world3.addFunc("getShapeCastY", &World3D::getShapeCastY);
    world3.addFunc("getShapeCastZ", &World3D::getShapeCastZ);
    world3.addFunc("getShapeCastNormalX", &World3D::getShapeCastNormalX);
    world3.addFunc("getShapeCastNormalY", &World3D::getShapeCastNormalY);
    world3.addFunc("getShapeCastNormalZ", &World3D::getShapeCastNormalZ);
    world3.addFunc("getShapeCastFraction", &World3D::getShapeCastFraction);
    world3.addFunc("getShapeCastResultCount", &World3D::getShapeCastResultCount);
    world3.addFunc("getShapeCastResultBodyId", &World3D::getShapeCastResultBodyId);
    world3.addFunc("getShapeCastResultShapeId", &World3D::getShapeCastResultShapeId);
    world3.addFunc("getShapeCastResultShapeTag", &World3D::getShapeCastResultShapeTag);
    world3.addFunc("getShapeCastResultMaterialId", &World3D::getShapeCastResultMaterialId);
    world3.addFunc("getShapeCastResultTriangleIndex", &World3D::getShapeCastResultTriangleIndex);
    world3.addFunc("getShapeCastResultX", &World3D::getShapeCastResultX);
    world3.addFunc("getShapeCastResultY", &World3D::getShapeCastResultY);
    world3.addFunc("getShapeCastResultZ", &World3D::getShapeCastResultZ);
    world3.addFunc("getShapeCastResultNormalX", &World3D::getShapeCastResultNormalX);
    world3.addFunc("getShapeCastResultNormalY", &World3D::getShapeCastResultNormalY);
    world3.addFunc("getShapeCastResultNormalZ", &World3D::getShapeCastResultNormalZ);
    world3.addFunc("getShapeCastResultFraction", &World3D::getShapeCastResultFraction);
    world3.addFunc("moveCapsule", &World3D::moveCapsule);
    world3.addFunc("getMoverDeltaX", &World3D::getMoverDeltaX);
    world3.addFunc("getMoverDeltaY", &World3D::getMoverDeltaY);
    world3.addFunc("getMoverDeltaZ", &World3D::getMoverDeltaZ);
    world3.addFunc("getMoverNormalX", &World3D::getMoverNormalX);
    world3.addFunc("getMoverNormalY", &World3D::getMoverNormalY);
    world3.addFunc("getMoverNormalZ", &World3D::getMoverNormalZ);
    world3.addFunc("getMoverPlaneCount", &World3D::getMoverPlaneCount);
    world3.addFunc("getMoverIterations", &World3D::getMoverIterations);
    world3.addFunc("setMoverUp", &World3D::setMoverUp);
    world3.addFunc("setMoverSlopeLimit", &World3D::setMoverSlopeLimit);
    world3.addFunc("isMoverGrounded", &World3D::isMoverGrounded);
    world3.addFunc("getMoverGroundDot", &World3D::getMoverGroundDot);
    world3.addFunc("getQueryCount", &World3D::getQueryCount);
    world3.addFunc("getQueryBodyId", &World3D::getQueryBodyId);
    world3.addFunc("getQueryShapeCount", &World3D::getQueryShapeCount);
    world3.addFunc("getQueryShapeId", &World3D::getQueryShapeId);
    world3.addFunc("getQueryShapeTag", &World3D::getQueryShapeTag);
    world3.addFunc("getBeginContactCount", &World3D::getBeginContactCount);
    world3.addFunc("getBeginContactBodyAId", &World3D::getBeginContactBodyAId);
    world3.addFunc("getBeginContactBodyBId", &World3D::getBeginContactBodyBId);
    world3.addFunc("getBeginContactShapeAId", &World3D::getBeginContactShapeAId);
    world3.addFunc("getBeginContactShapeBId", &World3D::getBeginContactShapeBId);
    world3.addFunc("getBeginContactShapeATag", &World3D::getBeginContactShapeATag);
    world3.addFunc("getBeginContactShapeBTag", &World3D::getBeginContactShapeBTag);
    world3.addFunc("getEndContactCount", &World3D::getEndContactCount);
    world3.addFunc("getEndContactBodyAId", &World3D::getEndContactBodyAId);
    world3.addFunc("getEndContactBodyBId", &World3D::getEndContactBodyBId);
    world3.addFunc("getEndContactShapeAId", &World3D::getEndContactShapeAId);
    world3.addFunc("getEndContactShapeBId", &World3D::getEndContactShapeBId);
    world3.addFunc("getEndContactShapeATag", &World3D::getEndContactShapeATag);
    world3.addFunc("getEndContactShapeBTag", &World3D::getEndContactShapeBTag);
    world3.addFunc("getBeginTriggerCount", &World3D::getBeginTriggerCount);
    world3.addFunc("getBeginTriggerSensorBodyId", &World3D::getBeginTriggerSensorBodyId);
    world3.addFunc("getBeginTriggerVisitorBodyId", &World3D::getBeginTriggerVisitorBodyId);
    world3.addFunc("getBeginTriggerSensorShapeId", &World3D::getBeginTriggerSensorShapeId);
    world3.addFunc("getBeginTriggerVisitorShapeId", &World3D::getBeginTriggerVisitorShapeId);
    world3.addFunc("getBeginTriggerSensorShapeTag", &World3D::getBeginTriggerSensorShapeTag);
    world3.addFunc("getBeginTriggerVisitorShapeTag", &World3D::getBeginTriggerVisitorShapeTag);
    world3.addFunc("getEndTriggerCount", &World3D::getEndTriggerCount);
    world3.addFunc("getEndTriggerSensorBodyId", &World3D::getEndTriggerSensorBodyId);
    world3.addFunc("getEndTriggerVisitorBodyId", &World3D::getEndTriggerVisitorBodyId);
    world3.addFunc("getEndTriggerSensorShapeId", &World3D::getEndTriggerSensorShapeId);
    world3.addFunc("getEndTriggerVisitorShapeId", &World3D::getEndTriggerVisitorShapeId);
    world3.addFunc("getEndTriggerSensorShapeTag", &World3D::getEndTriggerSensorShapeTag);
    world3.addFunc("getEndTriggerVisitorShapeTag", &World3D::getEndTriggerVisitorShapeTag);
    world3.addFunc("clearContactEvents", &World3D::clearContactEvents);
    world3.addFunc("queryBodyContacts", &World3D::queryBodyContacts);
    world3.addFunc("getContactPointCount", &World3D::getContactPointCount);
    world3.addFunc("getContactPointShapeId", &World3D::getContactPointShapeId);
    world3.addFunc("getContactPointShapeTag", &World3D::getContactPointShapeTag);
    world3.addFunc("getContactPointOtherBodyId", &World3D::getContactPointOtherBodyId);
    world3.addFunc("getContactPointOtherShapeId", &World3D::getContactPointOtherShapeId);
    world3.addFunc("getContactPointOtherShapeTag", &World3D::getContactPointOtherShapeTag);
    world3.addFunc("getContactPointX", &World3D::getContactPointX);
    world3.addFunc("getContactPointY", &World3D::getContactPointY);
    world3.addFunc("getContactPointZ", &World3D::getContactPointZ);
    world3.addFunc("getContactPointNormalX", &World3D::getContactPointNormalX);
    world3.addFunc("getContactPointNormalY", &World3D::getContactPointNormalY);
    world3.addFunc("getContactPointNormalZ", &World3D::getContactPointNormalZ);
    world3.addFunc("getContactPointSeparation", &World3D::getContactPointSeparation);
    world3.addFunc("getContactPointNormalImpulse", &World3D::getContactPointNormalImpulse);
    world3.addFunc("getContactPointTotalNormalImpulse", &World3D::getContactPointTotalNormalImpulse);
    world3.addFunc("getContactPointNormalVelocity", &World3D::getContactPointNormalVelocity);
    world3.addFunc("isContactPointPersisted", &World3D::isContactPointPersisted);
    world3.addFunc("getHitCount", &World3D::getHitCount);
    world3.addFunc("getHitBodyAId", &World3D::getHitBodyAId);
    world3.addFunc("getHitBodyBId", &World3D::getHitBodyBId);
    world3.addFunc("getHitShapeAId", &World3D::getHitShapeAId);
    world3.addFunc("getHitShapeBId", &World3D::getHitShapeBId);
    world3.addFunc("getHitShapeATag", &World3D::getHitShapeATag);
    world3.addFunc("getHitShapeBTag", &World3D::getHitShapeBTag);
    world3.addFunc("getHitPointX", &World3D::getHitPointX);
    world3.addFunc("getHitPointY", &World3D::getHitPointY);
    world3.addFunc("getHitPointZ", &World3D::getHitPointZ);
    world3.addFunc("getHitNormalX", &World3D::getHitNormalX);
    world3.addFunc("getHitNormalY", &World3D::getHitNormalY);
    world3.addFunc("getHitNormalZ", &World3D::getHitNormalZ);
    world3.addFunc("getHitApproachSpeed", &World3D::getHitApproachSpeed);
    world3.addFunc("getHitNormalImpulse", &World3D::getHitNormalImpulse);
    world3.addFunc("getJointStressCount", &World3D::getJointStressCount);
    world3.addFunc("getJointStressJointId", &World3D::getJointStressJointId);
    world3.addFunc("getJointStressBodyAId", &World3D::getJointStressBodyAId);
    world3.addFunc("getJointStressBodyBId", &World3D::getJointStressBodyBId);
    world3.addFunc("getJointStressKind", &World3D::getJointStressKind);
    world3.addFunc("getJointStressForceX", &World3D::getJointStressForceX);
    world3.addFunc("getJointStressForceY", &World3D::getJointStressForceY);
    world3.addFunc("getJointStressForceZ", &World3D::getJointStressForceZ);
    world3.addFunc("getJointStressTorqueX", &World3D::getJointStressTorqueX);
    world3.addFunc("getJointStressTorqueY", &World3D::getJointStressTorqueY);
    world3.addFunc("getJointStressTorqueZ", &World3D::getJointStressTorqueZ);
    world3.addFunc("setQueryFilter", &World3D::setQueryFilter);
    world3.addFunc("resetQueryFilter", &World3D::resetQueryFilter);
    world3.addFunc("getQueryCategoryBits", &World3D::getQueryCategoryBits);
    world3.addFunc("getQueryMaskBits", &World3D::getQueryMaskBits);
    world3.addFunc("setQueryIgnoredBodyId", &World3D::setQueryIgnoredBodyId);
    world3.addFunc("setQueryIgnoredShapeId", &World3D::setQueryIgnoredShapeId);
    world3.addFunc("getQueryIgnoredBodyId", &World3D::getQueryIgnoredBodyId);
    world3.addFunc("getQueryIgnoredShapeId", &World3D::getQueryIgnoredShapeId);
    world3.addFunc("clearQueryIgnores", &World3D::clearQueryIgnores);

    auto sdf = table.addClass<DistanceField3D>(
        "DistanceField3D", std::function<DistanceField3D*()>([]() -> DistanceField3D* { return nullptr; }), true);
    sdf.addFunc("setDistances", [](DistanceField3D* field, ssq::Array values) {
        std::vector<float> distances;
        distances.reserve(values.size());
        const size_t count = values.size();
        for (size_t i = 0; i < count; ++i) distances.push_back(values.get<float>(i));
        field->setDistances(distances);
    });
    sdf.addFunc("setDistanceRegion",
                [](DistanceField3D* field, int x, int y, int z, int width, int height, int depth, ssq::Array values) {
                    std::vector<float> distances;
                    const size_t       count = values.size();
                    distances.reserve(count);
                    for (size_t i = 0; i < count; ++i) distances.push_back(values.get<float>(i));
                    field->setDistanceRegion(x, y, z, width, height, depth, distances);
                });
    sdf.addFunc("fill", &DistanceField3D::fill);
    sdf.addFunc("fillRegion", &DistanceField3D::fillRegion);
    sdf.addFunc("setDistance", &DistanceField3D::setDistance);
    sdf.addFunc("getDistance", &DistanceField3D::getDistance);
    sdf.addFunc("sample", &DistanceField3D::sample);
    sdf.addFunc("getWidth", &DistanceField3D::getWidth);
    sdf.addFunc("getHeight", &DistanceField3D::getHeight);
    sdf.addFunc("getDepth", &DistanceField3D::getDepth);
    sdf.addFunc("getSampleCount", &DistanceField3D::getSampleCount);
    sdf.addFunc("getCellSize", &DistanceField3D::getCellSize);
    sdf.addFunc("getOriginX", &DistanceField3D::getOriginX);
    sdf.addFunc("getOriginY", &DistanceField3D::getOriginY);
    sdf.addFunc("getOriginZ", &DistanceField3D::getOriginZ);
    sdf.addFunc("getOutsideDistance", &DistanceField3D::getOutsideDistance);
    sdf.addFunc("getRevision", &DistanceField3D::getRevision);
    sdf.addFunc("sampleNormal", &DistanceField3D::sampleNormal);
    sdf.addFunc("getNormalX", &DistanceField3D::getNormalX);
    sdf.addFunc("getNormalY", &DistanceField3D::getNormalY);
    sdf.addFunc("getNormalZ", &DistanceField3D::getNormalZ);
    sdf.addFunc("checkSphere", &DistanceField3D::checkSphere);
    sdf.addFunc("checkCapsule", &DistanceField3D::checkCapsule);
    sdf.addFunc("castSphere", &DistanceField3D::castSphere);
    sdf.addFunc("castCapsule", &DistanceField3D::castCapsule);
    sdf.addFunc("moveCapsule", &DistanceField3D::moveCapsule);
    sdf.addFunc("setMoverUp", &DistanceField3D::setMoverUp);
    sdf.addFunc("setMoverSlopeLimit", &DistanceField3D::setMoverSlopeLimit);
    sdf.addFunc("setMoverSkinWidth", &DistanceField3D::setMoverSkinWidth);
    sdf.addFunc("getMoverSkinWidth", &DistanceField3D::getMoverSkinWidth);
    sdf.addFunc("setMoverGroundSnap", &DistanceField3D::setMoverGroundSnap);
    sdf.addFunc("getMoverGroundSnap", &DistanceField3D::getMoverGroundSnap);
    sdf.addFunc("setMoverStepHeight", &DistanceField3D::setMoverStepHeight);
    sdf.addFunc("getMoverStepHeight", &DistanceField3D::getMoverStepHeight);
    sdf.addFunc("getCollisionDistance", &DistanceField3D::getCollisionDistance);
    sdf.addFunc("getCollisionX", &DistanceField3D::getCollisionX);
    sdf.addFunc("getCollisionY", &DistanceField3D::getCollisionY);
    sdf.addFunc("getCollisionZ", &DistanceField3D::getCollisionZ);
    sdf.addFunc("getSurfaceX", &DistanceField3D::getSurfaceX);
    sdf.addFunc("getSurfaceY", &DistanceField3D::getSurfaceY);
    sdf.addFunc("getSurfaceZ", &DistanceField3D::getSurfaceZ);
    sdf.addFunc("getShapeContactX", &DistanceField3D::getShapeContactX);
    sdf.addFunc("getShapeContactY", &DistanceField3D::getShapeContactY);
    sdf.addFunc("getShapeContactZ", &DistanceField3D::getShapeContactZ);
    sdf.addFunc("getPenetrationDepth", &DistanceField3D::getPenetrationDepth);
    sdf.addFunc("getCastFraction", &DistanceField3D::getCastFraction);
    sdf.addFunc("getCastDistance", &DistanceField3D::getCastDistance);
    sdf.addFunc("didCastStartInside", &DistanceField3D::didCastStartInside);
    sdf.addFunc("getMoverDeltaX", &DistanceField3D::getMoverDeltaX);
    sdf.addFunc("getMoverDeltaY", &DistanceField3D::getMoverDeltaY);
    sdf.addFunc("getMoverDeltaZ", &DistanceField3D::getMoverDeltaZ);
    sdf.addFunc("getMoverNormalX", &DistanceField3D::getMoverNormalX);
    sdf.addFunc("getMoverNormalY", &DistanceField3D::getMoverNormalY);
    sdf.addFunc("getMoverNormalZ", &DistanceField3D::getMoverNormalZ);
    sdf.addFunc("getMoverIterations", &DistanceField3D::getMoverIterations);
    sdf.addFunc("isMoverGrounded", &DistanceField3D::isMoverGrounded);
    sdf.addFunc("getMoverGroundDot", &DistanceField3D::getMoverGroundDot);
    sdf.addFunc("didMoverHitWall", &DistanceField3D::didMoverHitWall);

    auto body = table.addClass<Body>("Body", std::function<Body*()>([]() -> Body* { return nullptr; }), true);
    body.addFunc("getId", &Body::getId);
    body.addFunc("setPosition", &Body::setPosition);
    body.addFunc("getX", &Body::getX);
    body.addFunc("getY", &Body::getY);
    body.addFunc("setAngle", &Body::setAngle);
    body.addFunc("getAngle", &Body::getAngle);
    body.addFunc("setLinearVelocity", &Body::setLinearVelocity);
    body.addFunc("getLinearVelocityX", &Body::getLinearVelocityX);
    body.addFunc("getLinearVelocityY", &Body::getLinearVelocityY);
    body.addFunc("getLinearSpeed", &Body::getLinearSpeed);
    body.addFunc("getMass", &Body::getMass);
    body.addFunc("getWorldCenterX", &Body::getWorldCenterX);
    body.addFunc("getWorldCenterY", &Body::getWorldCenterY);
    body.addFunc("setAngularVelocity", &Body::setAngularVelocity);
    body.addFunc("getAngularVelocity", &Body::getAngularVelocity);
    body.addFunc("applyForce", &Body::applyForce);
    body.addFunc("applyForceAt", &Body::applyForceAt);
    body.addFunc("applyLinearImpulse", &Body::applyLinearImpulse);
    body.addFunc("applyAngularImpulse", &Body::applyAngularImpulse);
    body.addFunc("setType", &Body::setType);
    body.addFunc("getType", &Body::getType);
    body.addFunc("setFixedRotation", &Body::setFixedRotation);
    body.addFunc("isFixedRotation", &Body::isFixedRotation);
    body.addFunc("setActive", &Body::setActive);
    body.addFunc("isActive", &Body::isActive);
    body.addFunc("setBullet", &Body::setBullet);
    body.addFunc("isBullet", &Body::isBullet);
    body.addFunc("setAwake", &Body::setAwake);
    body.addFunc("isAwake", &Body::isAwake);
    body.addFunc("newRectangleFixture", &Body::newRectangleFixture);
    body.addFunc("newRectangleFixtureAt", &Body::newRectangleFixtureAt);
    body.addFunc("newCircleFixture", &Body::newCircleFixture);
    body.addFunc("destroy", &Body::destroy);


    auto mechanism2 = table.addClass<Mechanism2D>(
        "Mechanism2D", std::function<Mechanism2D*()>([]() -> Mechanism2D* { return nullptr; }), true);
    mechanism2.addFunc("getId", &Mechanism2D::getId);
    mechanism2.addFunc("getKind", &Mechanism2D::getKind);
    mechanism2.addFunc("isValid", &Mechanism2D::isValid);
    mechanism2.addFunc("getDriveJoint", &Mechanism2D::getDriveJoint);
    mechanism2.addFunc("getCrankPinJoint", &Mechanism2D::getCrankPinJoint);
    mechanism2.addFunc("getSliderPinJoint", &Mechanism2D::getSliderPinJoint);
    mechanism2.addFunc("getSliderJoint", &Mechanism2D::getSliderJoint);
    mechanism2.addFunc("getDriveAngle", &Mechanism2D::getDriveAngle);
    mechanism2.addFunc("getSliderTranslation", &Mechanism2D::getSliderTranslation);
    mechanism2.addFunc("getSpinSpeed", &Mechanism2D::getSpinSpeed);
    mechanism2.addFunc("setDrive", &Mechanism2D::setDrive);
    mechanism2.addFunc("clearDrive", &Mechanism2D::clearDrive);
    mechanism2.addFunc("isDriveEnabled", &Mechanism2D::isDriveEnabled);
    mechanism2.addFunc("setRatchetDirection", &Mechanism2D::setRatchetDirection);
    mechanism2.addFunc("getRatchetDirection", &Mechanism2D::getRatchetDirection);
    mechanism2.addFunc("setRatchetEngagementTorque", &Mechanism2D::setRatchetEngagementTorque);
    mechanism2.addFunc("getRatchetEngagementTorque", &Mechanism2D::getRatchetEngagementTorque);
    mechanism2.addFunc("destroy", &Mechanism2D::destroy);

    auto body3 = table.addClass<Body3D>("Body3D", std::function<Body3D*()>([]() -> Body3D* { return nullptr; }), true);
    body3.addFunc("getId", &Body3D::getId);
    body3.addFunc("setPosition", &Body3D::setPosition);
    body3.addFunc("getX", &Body3D::getX);
    body3.addFunc("getY", &Body3D::getY);
    body3.addFunc("getZ", &Body3D::getZ);
    body3.addFunc("setRotation", &Body3D::setRotation);
    body3.addFunc("getRotX", &Body3D::getRotX);
    body3.addFunc("getRotY", &Body3D::getRotY);
    body3.addFunc("getRotZ", &Body3D::getRotZ);
    body3.addFunc("getRotW", &Body3D::getRotW);
    body3.addFunc("setLinearVelocity", &Body3D::setLinearVelocity);
    body3.addFunc("getLinearVelocityX", &Body3D::getLinearVelocityX);
    body3.addFunc("getLinearVelocityY", &Body3D::getLinearVelocityY);
    body3.addFunc("getLinearVelocityZ", &Body3D::getLinearVelocityZ);
    body3.addFunc("getMass", &Body3D::getMass);
    body3.addFunc("setAngularVelocity", &Body3D::setAngularVelocity);
    body3.addFunc("getAngularVelocityX", &Body3D::getAngularVelocityX);
    body3.addFunc("getAngularVelocityY", &Body3D::getAngularVelocityY);
    body3.addFunc("getAngularVelocityZ", &Body3D::getAngularVelocityZ);
    body3.addFunc("localToWorldPoint", &Body3D::localToWorldPoint);
    body3.addFunc("worldToLocalPoint", &Body3D::worldToLocalPoint);
    body3.addFunc("localToWorldVector", &Body3D::localToWorldVector);
    body3.addFunc("worldToLocalVector", &Body3D::worldToLocalVector);
    body3.addFunc("getLocalPointVelocity", &Body3D::getLocalPointVelocity);
    body3.addFunc("getWorldPointVelocity", &Body3D::getWorldPointVelocity);
    body3.addFunc("applyForce", &Body3D::applyForce);
    body3.addFunc("applyForceAt", &Body3D::applyForceAt);
    body3.addFunc("applyTorque", &Body3D::applyTorque);
    body3.addFunc("applyLinearImpulse", &Body3D::applyLinearImpulse);
    body3.addFunc("applyLinearImpulseAt", &Body3D::applyLinearImpulseAt);
    body3.addFunc("applyAngularImpulse", &Body3D::applyAngularImpulse);
    body3.addFunc("applyLocalForce", &Body3D::applyLocalForce);
    body3.addFunc("applyLocalForceToCenter", &Body3D::applyLocalForceToCenter);
    body3.addFunc("applyLocalTorque", &Body3D::applyLocalTorque);
    body3.addFunc("applyLocalLinearImpulse", &Body3D::applyLocalLinearImpulse);
    body3.addFunc("applyLocalLinearImpulseToCenter", &Body3D::applyLocalLinearImpulseToCenter);
    body3.addFunc("applyLocalAngularImpulse", &Body3D::applyLocalAngularImpulse);
    body3.addFunc("setTargetTransform", &Body3D::setTargetTransform);
    body3.addFunc("setLinearDamping", &Body3D::setLinearDamping);
    body3.addFunc("getLinearDamping", &Body3D::getLinearDamping);
    body3.addFunc("setAngularDamping", &Body3D::setAngularDamping);
    body3.addFunc("getAngularDamping", &Body3D::getAngularDamping);
    body3.addFunc("setGravityScale", &Body3D::setGravityScale);
    body3.addFunc("getGravityScale", &Body3D::getGravityScale);
    body3.addFunc("setSleepEnabled", &Body3D::setSleepEnabled);
    body3.addFunc("isSleepEnabled", &Body3D::isSleepEnabled);
    body3.addFunc("setSleepThreshold", &Body3D::setSleepThreshold);
    body3.addFunc("getSleepThreshold", &Body3D::getSleepThreshold);
    body3.addFunc("setMotionLocks", &Body3D::setMotionLocks);
    body3.addFunc("isLinearXLocked", &Body3D::isLinearXLocked);
    body3.addFunc("isLinearYLocked", &Body3D::isLinearYLocked);
    body3.addFunc("isLinearZLocked", &Body3D::isLinearZLocked);
    body3.addFunc("isAngularXLocked", &Body3D::isAngularXLocked);
    body3.addFunc("isAngularYLocked", &Body3D::isAngularYLocked);
    body3.addFunc("isAngularZLocked", &Body3D::isAngularZLocked);
    body3.addFunc("getMass", &Body3D::getMass);
    body3.addFunc("setMassProperties", &Body3D::setMassProperties);
    body3.addFunc("resetMassProperties", &Body3D::resetMassProperties);
    body3.addFunc("getInertiaXX", &Body3D::getInertiaXX);
    body3.addFunc("getInertiaYY", &Body3D::getInertiaYY);
    body3.addFunc("getInertiaZZ", &Body3D::getInertiaZZ);
    body3.addFunc("getInertiaXY", &Body3D::getInertiaXY);
    body3.addFunc("getInertiaXZ", &Body3D::getInertiaXZ);
    body3.addFunc("getInertiaYZ", &Body3D::getInertiaYZ);
    body3.addFunc("getLocalCenterX", &Body3D::getLocalCenterX);
    body3.addFunc("getLocalCenterY", &Body3D::getLocalCenterY);
    body3.addFunc("getLocalCenterZ", &Body3D::getLocalCenterZ);
    body3.addFunc("getWorldCenterX", &Body3D::getWorldCenterX);
    body3.addFunc("getWorldCenterY", &Body3D::getWorldCenterY);
    body3.addFunc("getWorldCenterZ", &Body3D::getWorldCenterZ);
    body3.addFunc("setType", &Body3D::setType);
    body3.addFunc("getType", &Body3D::getType);
    body3.addFunc("setFixedRotation", &Body3D::setFixedRotation);
    body3.addFunc("isFixedRotation", &Body3D::isFixedRotation);
    body3.addFunc("setActive", &Body3D::setActive);
    body3.addFunc("isActive", &Body3D::isActive);
    body3.addFunc("setBullet", &Body3D::setBullet);
    body3.addFunc("isBullet", &Body3D::isBullet);
    body3.addFunc("setAwake", &Body3D::setAwake);
    body3.addFunc("isAwake", &Body3D::isAwake);
    body3.addFunc("newBoxShape", &Body3D::newBoxShape);
    body3.addFunc("newSphereShape", &Body3D::newSphereShape);
    body3.addFunc("newCapsuleShape", &Body3D::newCapsuleShape);
    body3.addFunc("newConvexHullShape", [](Body3D* body, ssq::Array values, int maxVertices) {
        std::vector<float> vertices;
        vertices.reserve(values.size());
        for (size_t i = 0; i < values.size(); ++i) vertices.push_back(values.get<float>(i));
        return body->newConvexHullShape(vertices, maxVertices);
    });
    body3.addFunc("newTriangleMeshShape", [](Body3D* body, ssq::Array vertexValues, ssq::Array indexValues) {
        std::vector<float>   vertices;
        std::vector<int32_t> indices;
        vertices.reserve(vertexValues.size());
        indices.reserve(indexValues.size());
        for (size_t i = 0; i < vertexValues.size(); ++i) vertices.push_back(vertexValues.get<float>(i));
        for (size_t i = 0; i < indexValues.size(); ++i) indices.push_back(indexValues.get<int32_t>(i));
        return body->newTriangleMeshShape(vertices, indices);
    });
    body3.addFunc("newTriangleMeshShapeFull",
                  [](Body3D* body, ssq::Array vertexValues, ssq::Array indexValues, bool weldVertices,
                     float weldTolerance, bool identifyEdges, bool useMedianSplit) {
                      std::vector<float>   vertices;
                      std::vector<int32_t> indices;
                      vertices.reserve(vertexValues.size());
                      indices.reserve(indexValues.size());
                      for (size_t i = 0; i < vertexValues.size(); ++i) vertices.push_back(vertexValues.get<float>(i));
                      for (size_t i = 0; i < indexValues.size(); ++i) indices.push_back(indexValues.get<int32_t>(i));
                      return body->newTriangleMeshShape(vertices, indices, weldVertices, weldTolerance, identifyEdges,
                                                        useMedianSplit);
                  });
    body3.addFunc("newHeightFieldShape", [](Body3D* body, int countX, int countZ, float cellSizeX, float cellSizeZ,
                                            ssq::Array values) {
        std::vector<float> heights;
        heights.reserve(values.size());
        for (size_t i = 0; i < values.size(); ++i) heights.push_back(values.get<float>(i));
        if (heights.empty()) throw eve::Exception("Body3D.newHeightFieldShape: heights is empty");
        const auto range = std::minmax_element(heights.begin(), heights.end());
        return body->newHeightFieldShape(countX, countZ, cellSizeX, cellSizeZ, heights, *range.first, *range.second);
    });
    body3.addFunc("newHeightFieldShapeFull",
                  [](Body3D* body, int countX, int countZ, float cellSizeX, float cellSizeZ, ssq::Array values,
                     float globalMin, float globalMax, bool clockwiseWinding) {
                      std::vector<float> heights;
                      heights.reserve(values.size());
                      for (size_t i = 0; i < values.size(); ++i) heights.push_back(values.get<float>(i));
                      return body->newHeightFieldShape(countX, countZ, cellSizeX, cellSizeZ, heights, globalMin,
                                                       globalMax, clockwiseWinding);
                  });
    body3.addFunc("destroy", &Body3D::destroy);

    auto joint3 =
        table.addClass<Joint3D>("Joint3D", std::function<Joint3D*()>([]() -> Joint3D* { return nullptr; }), true);
    joint3.addFunc("getId", &Joint3D::getId);
    joint3.addFunc("getKind", &Joint3D::getKind);
    joint3.addFunc("getBodyAId", &Joint3D::getBodyAId);
    joint3.addFunc("getBodyBId", &Joint3D::getBodyBId);
    joint3.addFunc("setCollideConnected", &Joint3D::setCollideConnected);
    joint3.addFunc("getCollideConnected", &Joint3D::getCollideConnected);
    joint3.addFunc("setForceThreshold", &Joint3D::setForceThreshold);
    joint3.addFunc("getForceThreshold", &Joint3D::getForceThreshold);
    joint3.addFunc("setTorqueThreshold", &Joint3D::setTorqueThreshold);
    joint3.addFunc("getTorqueThreshold", &Joint3D::getTorqueThreshold);
    joint3.addFunc("getConstraintForceX", &Joint3D::getConstraintForceX);
    joint3.addFunc("getConstraintForceY", &Joint3D::getConstraintForceY);
    joint3.addFunc("getConstraintForceZ", &Joint3D::getConstraintForceZ);
    joint3.addFunc("getConstraintTorqueX", &Joint3D::getConstraintTorqueX);
    joint3.addFunc("getConstraintTorqueY", &Joint3D::getConstraintTorqueY);
    joint3.addFunc("getConstraintTorqueZ", &Joint3D::getConstraintTorqueZ);
    joint3.addFunc("getLinearSeparation", &Joint3D::getLinearSeparation);
    joint3.addFunc("getAngularSeparation", &Joint3D::getAngularSeparation);
    joint3.addFunc("setDistanceLength", &Joint3D::setDistanceLength);
    joint3.addFunc("getDistanceLength", &Joint3D::getDistanceLength);
    joint3.addFunc("getDistanceCurrentLength", &Joint3D::getDistanceCurrentLength);
    joint3.addFunc("setDistanceSpring", &Joint3D::setDistanceSpring);
    joint3.addFunc("setDistanceLimits", &Joint3D::setDistanceLimits);
    joint3.addFunc("setDistanceMotor", &Joint3D::setDistanceMotor);
    joint3.addFunc("setRevoluteSpring", &Joint3D::setRevoluteSpring);
    joint3.addFunc("setRevoluteLimits", &Joint3D::setRevoluteLimits);
    joint3.addFunc("setRevoluteMotor", &Joint3D::setRevoluteMotor);
    joint3.addFunc("getRevoluteAngle", &Joint3D::getRevoluteAngle);
    joint3.addFunc("getRevoluteMotorTorque", &Joint3D::getRevoluteMotorTorque);
    joint3.addFunc("setPrismaticSpring", &Joint3D::setPrismaticSpring);
    joint3.addFunc("setPrismaticLimits", &Joint3D::setPrismaticLimits);
    joint3.addFunc("setPrismaticMotor", &Joint3D::setPrismaticMotor);
    joint3.addFunc("getPrismaticTranslation", &Joint3D::getPrismaticTranslation);
    joint3.addFunc("getPrismaticSpeed", &Joint3D::getPrismaticSpeed);
    joint3.addFunc("getPrismaticMotorForce", &Joint3D::getPrismaticMotorForce);
    joint3.addFunc("setSphericalConeLimit", &Joint3D::setSphericalConeLimit);
    joint3.addFunc("setSphericalTwistLimits", &Joint3D::setSphericalTwistLimits);
    joint3.addFunc("setSphericalMotor", &Joint3D::setSphericalMotor);
    joint3.addFunc("getSphericalConeAngle", &Joint3D::getSphericalConeAngle);
    joint3.addFunc("getSphericalTwistAngle", &Joint3D::getSphericalTwistAngle);
    joint3.addFunc("setWheelSuspension", &Joint3D::setWheelSuspension);
    joint3.addFunc("setWheelSuspensionLimits", &Joint3D::setWheelSuspensionLimits);
    joint3.addFunc("setWheelSpinMotor", &Joint3D::setWheelSpinMotor);
    joint3.addFunc("setWheelSteering", &Joint3D::setWheelSteering);
    joint3.addFunc("setWheelSteeringLimits", &Joint3D::setWheelSteeringLimits);
    joint3.addFunc("getWheelSpinSpeed", &Joint3D::getWheelSpinSpeed);
    joint3.addFunc("getWheelSpinTorque", &Joint3D::getWheelSpinTorque);
    joint3.addFunc("getWheelSteeringAngle", &Joint3D::getWheelSteeringAngle);
    joint3.addFunc("getWheelSteeringTorque", &Joint3D::getWheelSteeringTorque);
    joint3.addFunc("setWeldLinearSpring", &Joint3D::setWeldLinearSpring);
    joint3.addFunc("setWeldAngularSpring", &Joint3D::setWeldAngularSpring);
    joint3.addFunc("getWeldLinearHertz", &Joint3D::getWeldLinearHertz);
    joint3.addFunc("getWeldLinearDampingRatio", &Joint3D::getWeldLinearDampingRatio);
    joint3.addFunc("getWeldAngularHertz", &Joint3D::getWeldAngularHertz);
    joint3.addFunc("getWeldAngularDampingRatio", &Joint3D::getWeldAngularDampingRatio);
    joint3.addFunc("setMotorLinearVelocity", &Joint3D::setMotorLinearVelocity);
    joint3.addFunc("setMotorAngularVelocity", &Joint3D::setMotorAngularVelocity);
    joint3.addFunc("setMotorVelocityLimits", &Joint3D::setMotorVelocityLimits);
    joint3.addFunc("setMotorLinearSpring", &Joint3D::setMotorLinearSpring);
    joint3.addFunc("setMotorAngularSpring", &Joint3D::setMotorAngularSpring);
    joint3.addFunc("getMotorLinearVelocityX", &Joint3D::getMotorLinearVelocityX);
    joint3.addFunc("getMotorLinearVelocityY", &Joint3D::getMotorLinearVelocityY);
    joint3.addFunc("getMotorLinearVelocityZ", &Joint3D::getMotorLinearVelocityZ);
    joint3.addFunc("getMotorAngularVelocityX", &Joint3D::getMotorAngularVelocityX);
    joint3.addFunc("getMotorAngularVelocityY", &Joint3D::getMotorAngularVelocityY);
    joint3.addFunc("getMotorAngularVelocityZ", &Joint3D::getMotorAngularVelocityZ);
    joint3.addFunc("setParallelSpring", &Joint3D::setParallelSpring);
    joint3.addFunc("getParallelHertz", &Joint3D::getParallelHertz);
    joint3.addFunc("getParallelDampingRatio", &Joint3D::getParallelDampingRatio);
    joint3.addFunc("getParallelMaxTorque", &Joint3D::getParallelMaxTorque);
    joint3.addFunc("destroy", &Joint3D::destroy);

    auto mechanism3 = table.addClass<Mechanism3D>(
        "Mechanism3D", std::function<Mechanism3D*()>([]() -> Mechanism3D* { return nullptr; }), true);
    mechanism3.addFunc("getId", &Mechanism3D::getId);
    mechanism3.addFunc("getKind", &Mechanism3D::getKind);
    mechanism3.addFunc("isValid", &Mechanism3D::isValid);
    mechanism3.addFunc("getDriveJoint", &Mechanism3D::getDriveJoint);
    mechanism3.addFunc("getCrankPinJoint", &Mechanism3D::getCrankPinJoint);
    mechanism3.addFunc("getSliderPinJoint", &Mechanism3D::getSliderPinJoint);
    mechanism3.addFunc("getSliderJoint", &Mechanism3D::getSliderJoint);
    mechanism3.addFunc("getDriveAngle", &Mechanism3D::getDriveAngle);
    mechanism3.addFunc("getSliderTranslation", &Mechanism3D::getSliderTranslation);
    mechanism3.addFunc("getSpinSpeed", &Mechanism3D::getSpinSpeed);
    mechanism3.addFunc("setDrive", &Mechanism3D::setDrive);
    mechanism3.addFunc("clearDrive", &Mechanism3D::clearDrive);
    mechanism3.addFunc("isDriveEnabled", &Mechanism3D::isDriveEnabled);
    mechanism3.addFunc("setRatchetDirection", &Mechanism3D::setRatchetDirection);
    mechanism3.addFunc("getRatchetDirection", &Mechanism3D::getRatchetDirection);
    mechanism3.addFunc("setRatchetEngagementTorque", &Mechanism3D::setRatchetEngagementTorque);
    mechanism3.addFunc("getRatchetEngagementTorque", &Mechanism3D::getRatchetEngagementTorque);
    mechanism3.addFunc("destroy", &Mechanism3D::destroy);

    auto fixture =
        table.addClass<Fixture>("Fixture", std::function<Fixture*()>([]() -> Fixture* { return nullptr; }), true);
    fixture.addFunc("setSensor", &Fixture::setSensor);
    fixture.addFunc("isSensor", &Fixture::isSensor);
    fixture.addFunc("setFriction", &Fixture::setFriction);
    fixture.addFunc("getFriction", &Fixture::getFriction);
    fixture.addFunc("setRestitution", &Fixture::setRestitution);
    fixture.addFunc("getRestitution", &Fixture::getRestitution);
    fixture.addFunc("setDensity", &Fixture::setDensity);
    fixture.addFunc("getDensity", &Fixture::getDensity);
    fixture.addFunc("setTag", &Fixture::setTag);
    fixture.addFunc("getTag", &Fixture::getTag);
    fixture.addFunc("setCategoryBits", &Fixture::setCategoryBits);
    fixture.addFunc("getCategoryBits", &Fixture::getCategoryBits);
    fixture.addFunc("setMaskBits", &Fixture::setMaskBits);
    fixture.addFunc("getMaskBits", &Fixture::getMaskBits);
    fixture.addFunc("setGroupIndex", &Fixture::setGroupIndex);
    fixture.addFunc("getGroupIndex", &Fixture::getGroupIndex);
    fixture.addFunc("getBodyId", &Fixture::getBodyId);
    fixture.addFunc("getBody", &Fixture::getBody);
    fixture.addFunc("testPoint", &Fixture::testPoint);
    fixture.addFunc("destroy", &Fixture::destroy);

    auto shape3 =
        table.addClass<Shape3D>("Shape3D", std::function<Shape3D*()>([]() -> Shape3D* { return nullptr; }), true);
    shape3.addFunc("getId", &Shape3D::getId);
    shape3.addFunc("setTag", &Shape3D::setTag);
    shape3.addFunc("getTag", &Shape3D::getTag);
    shape3.addFunc("setHitEventsEnabled", &Shape3D::setHitEventsEnabled);
    shape3.addFunc("areHitEventsEnabled", &Shape3D::areHitEventsEnabled);
    shape3.addFunc("setOneWay", &Shape3D::setOneWay);
    shape3.addFunc("disableOneWay", &Shape3D::disableOneWay);
    shape3.addFunc("isOneWay", &Shape3D::isOneWay);
    shape3.addFunc("getKind", &Shape3D::getKind);
    shape3.addFunc("setBoxSize", &Shape3D::setBoxSize);
    shape3.addFunc("setSphereRadius", &Shape3D::setSphereRadius);
    shape3.addFunc("setCapsuleSize", &Shape3D::setCapsuleSize);
    shape3.addFunc("setConvexHullVertices", [](Shape3D* shape, ssq::Array values, int maxVertices) {
        std::vector<float> vertices;
        vertices.reserve(values.size());
        for (size_t i = 0; i < values.size(); ++i) vertices.push_back(values.get<float>(i));
        shape->setConvexHullVertices(vertices, maxVertices);
    });
    shape3.addFunc("getConvexHullPointCount", &Shape3D::getConvexHullPointCount);
    shape3.addFunc("getConvexHullMaxVertices", &Shape3D::getConvexHullMaxVertices);
    shape3.addFunc("setTriangleMeshData", [](Shape3D* shape, ssq::Array vertexValues, ssq::Array indexValues) {
        std::vector<float>   vertices;
        std::vector<int32_t> indices;
        vertices.reserve(vertexValues.size());
        indices.reserve(indexValues.size());
        for (size_t i = 0; i < vertexValues.size(); ++i) vertices.push_back(vertexValues.get<float>(i));
        for (size_t i = 0; i < indexValues.size(); ++i) indices.push_back(indexValues.get<int32_t>(i));
        shape->setTriangleMeshData(vertices, indices);
    });
    shape3.addFunc(
        "setTriangleMeshDataFull", [](Shape3D* shape, ssq::Array vertexValues, ssq::Array indexValues,
                                      bool weldVertices, float weldTolerance, bool identifyEdges, bool useMedianSplit) {
            std::vector<float>   vertices;
            std::vector<int32_t> indices;
            vertices.reserve(vertexValues.size());
            indices.reserve(indexValues.size());
            for (size_t i = 0; i < vertexValues.size(); ++i) vertices.push_back(vertexValues.get<float>(i));
            for (size_t i = 0; i < indexValues.size(); ++i) indices.push_back(indexValues.get<int32_t>(i));
            shape->setTriangleMeshData(vertices, indices, weldVertices, weldTolerance, identifyEdges, useMedianSplit);
        });
    shape3.addFunc("getTriangleMeshVertexCount", &Shape3D::getTriangleMeshVertexCount);
    shape3.addFunc("getTriangleMeshTriangleCount", &Shape3D::getTriangleMeshTriangleCount);
    shape3.addFunc("setTriangleMeshMaterialIndices", [](Shape3D* shape, ssq::Array values) {
        std::vector<int32_t> indices;
        indices.reserve(values.size());
        for (size_t i = 0; i < values.size(); ++i) indices.push_back(values.get<int32_t>(i));
        shape->setTriangleMeshMaterialIndices(indices);
    });
    shape3.addFunc("getTriangleMeshMaterialIndex", &Shape3D::getTriangleMeshMaterialIndex);
    shape3.addFunc("getTriangleMeshMaterialCount", &Shape3D::getTriangleMeshMaterialCount);
    shape3.addFunc("setTriangleMeshMaterial", &Shape3D::setTriangleMeshMaterial);
    shape3.addFunc("getTriangleMeshMaterialFriction", &Shape3D::getTriangleMeshMaterialFriction);
    shape3.addFunc("getTriangleMeshMaterialRestitution", &Shape3D::getTriangleMeshMaterialRestitution);
    shape3.addFunc("getTriangleMeshMaterialRollingResistance", &Shape3D::getTriangleMeshMaterialRollingResistance);
    shape3.addFunc("getTriangleMeshMaterialId", &Shape3D::getTriangleMeshMaterialId);
    shape3.addFunc("setHeightFieldHeights", [](Shape3D* shape, ssq::Array values) {
        std::vector<float> heights;
        heights.reserve(values.size());
        for (size_t i = 0; i < values.size(); ++i) heights.push_back(values.get<float>(i));
        shape->setHeightFieldHeights(heights);
    });
    shape3.addFunc("setHeightFieldRegion", [](Shape3D* shape, int x, int z, int width, int depth, ssq::Array values) {
        std::vector<float> heights;
        heights.reserve(values.size());
        for (size_t i = 0; i < values.size(); ++i) heights.push_back(values.get<float>(i));
        shape->setHeightFieldRegion(x, z, width, depth, heights);
    });
    shape3.addFunc("getHeightFieldHeight", &Shape3D::getHeightFieldHeight);
    shape3.addFunc("getHeightFieldCountX", &Shape3D::getHeightFieldCountX);
    shape3.addFunc("getHeightFieldCountZ", &Shape3D::getHeightFieldCountZ);
    shape3.addFunc("getHeightFieldCellSizeX", &Shape3D::getHeightFieldCellSizeX);
    shape3.addFunc("getHeightFieldCellSizeZ", &Shape3D::getHeightFieldCellSizeZ);
    shape3.addFunc("getHeightFieldGlobalMin", &Shape3D::getHeightFieldGlobalMin);
    shape3.addFunc("getHeightFieldGlobalMax", &Shape3D::getHeightFieldGlobalMax);
    shape3.addFunc("getBoxWidth", &Shape3D::getBoxWidth);
    shape3.addFunc("getBoxHeight", &Shape3D::getBoxHeight);
    shape3.addFunc("getBoxDepth", &Shape3D::getBoxDepth);
    shape3.addFunc("getRadius", &Shape3D::getRadius);
    shape3.addFunc("getCapsuleHeight", &Shape3D::getCapsuleHeight);
    shape3.addFunc("setLocalTransform", &Shape3D::setLocalTransform);
    shape3.addFunc("setLocalPosition", &Shape3D::setLocalPosition);
    shape3.addFunc("setLocalRotation", &Shape3D::setLocalRotation);
    shape3.addFunc("getLocalX", &Shape3D::getLocalX);
    shape3.addFunc("getLocalY", &Shape3D::getLocalY);
    shape3.addFunc("getLocalZ", &Shape3D::getLocalZ);
    shape3.addFunc("getLocalRotX", &Shape3D::getLocalRotX);
    shape3.addFunc("getLocalRotY", &Shape3D::getLocalRotY);
    shape3.addFunc("getLocalRotZ", &Shape3D::getLocalRotZ);
    shape3.addFunc("getLocalRotW", &Shape3D::getLocalRotW);
    shape3.addFunc("setSensor", &Shape3D::setSensor);
    shape3.addFunc("isSensor", &Shape3D::isSensor);
    shape3.addFunc("setFriction", &Shape3D::setFriction);
    shape3.addFunc("getFriction", &Shape3D::getFriction);
    shape3.addFunc("setRestitution", &Shape3D::setRestitution);
    shape3.addFunc("getRestitution", &Shape3D::getRestitution);
    shape3.addFunc("setRollingResistance", &Shape3D::setRollingResistance);
    shape3.addFunc("getRollingResistance", &Shape3D::getRollingResistance);
    shape3.addFunc("setTangentVelocity", &Shape3D::setTangentVelocity);
    shape3.addFunc("getTangentVelocityX", &Shape3D::getTangentVelocityX);
    shape3.addFunc("getTangentVelocityY", &Shape3D::getTangentVelocityY);
    shape3.addFunc("getTangentVelocityZ", &Shape3D::getTangentVelocityZ);
    shape3.addFunc("setMaterialId", &Shape3D::setMaterialId);
    shape3.addFunc("getMaterialId", &Shape3D::getMaterialId);
    shape3.addFunc("setExplosionScale", &Shape3D::setExplosionScale);
    shape3.addFunc("getExplosionScale", &Shape3D::getExplosionScale);
    shape3.addFunc("setFrictionCombineMode", &Shape3D::setFrictionCombineMode);
    shape3.addFunc("getFrictionCombineMode", &Shape3D::getFrictionCombineMode);
    shape3.addFunc("setRestitutionCombineMode", &Shape3D::setRestitutionCombineMode);
    shape3.addFunc("getRestitutionCombineMode", &Shape3D::getRestitutionCombineMode);
    shape3.addFunc("setDensity", &Shape3D::setDensity);
    shape3.addFunc("getDensity", &Shape3D::getDensity);
    shape3.addFunc("setCategoryBits",
                   [](Shape3D* shape, int64_t bits) { shape->setCategoryBits(static_cast<uint64_t>(bits)); });
    shape3.addFunc("getCategoryBits", [](Shape3D* shape) { return static_cast<int64_t>(shape->getCategoryBits()); });
    shape3.addFunc("setMaskBits",
                   [](Shape3D* shape, int64_t bits) { shape->setMaskBits(static_cast<uint64_t>(bits)); });
    shape3.addFunc("getMaskBits", [](Shape3D* shape) { return static_cast<int64_t>(shape->getMaskBits()); });
    shape3.addFunc("setGroupIndex", &Shape3D::setGroupIndex);
    shape3.addFunc("getGroupIndex", &Shape3D::getGroupIndex);
    shape3.addFunc("getBody", [](Shape3D* shape) { return shape->getBody(); });
    shape3.addFunc("testPoint", &Shape3D::testPoint);
    shape3.addFunc("destroy", &Shape3D::destroy);

    auto soft3 = table.addClass<SoftBody3D>(
        "SoftBody3D", std::function<SoftBody3D*()>([]() -> SoftBody3D* { return nullptr; }), true);
    soft3.addFunc("update", &SoftBody3D::update);
    soft3.addFunc("setGravity", &SoftBody3D::setGravity);
    soft3.addFunc("getGravityX", &SoftBody3D::getGravityX);
    soft3.addFunc("getGravityY", &SoftBody3D::getGravityY);
    soft3.addFunc("getGravityZ", &SoftBody3D::getGravityZ);
    soft3.addFunc("setDeformationResistance", &SoftBody3D::setDeformationResistance);
    soft3.addFunc("getDeformationResistance", &SoftBody3D::getDeformationResistance);
    soft3.addFunc("setIterations", &SoftBody3D::setIterations);
    soft3.addFunc("getIterations", &SoftBody3D::getIterations);
    soft3.addFunc("setDamping", &SoftBody3D::setDamping);
    soft3.addFunc("getDamping", &SoftBody3D::getDamping);
    soft3.addFunc("setParticleRadius", &SoftBody3D::setParticleRadius);
    soft3.addFunc("getParticleRadius", &SoftBody3D::getParticleRadius);
    soft3.addFunc("setParticleMass", &SoftBody3D::setParticleMass);
    soft3.addFunc("getParticleMass", &SoftBody3D::getParticleMass);
    soft3.addFunc("setPlasticity", &SoftBody3D::setPlasticity);
    soft3.addFunc("getPlasticYield", &SoftBody3D::getPlasticYield);
    soft3.addFunc("getPlasticCreep", &SoftBody3D::getPlasticCreep);
    soft3.addFunc("getPlasticRecovery", &SoftBody3D::getPlasticRecovery);
    soft3.addFunc("getMaxDeformation", &SoftBody3D::getMaxDeformation);
    soft3.addFunc("setSelfCollision", &SoftBody3D::setSelfCollision);
    soft3.addFunc("getSelfCollision", &SoftBody3D::getSelfCollision);
    soft3.addFunc("setBounds", &SoftBody3D::setBounds);
    soft3.addFunc("clearBounds", &SoftBody3D::clearBounds);
    soft3.addFunc("pin", &SoftBody3D::pin);
    soft3.addFunc("unpin", &SoftBody3D::unpin);
    soft3.addFunc("isPinned", &SoftBody3D::isPinned);
    soft3.addFunc("grabAt", &SoftBody3D::grabAt);
    soft3.addFunc("moveGrab", &SoftBody3D::moveGrab);
    soft3.addFunc("releaseGrab", &SoftBody3D::releaseGrab);
    soft3.addFunc("isGrabbing", &SoftBody3D::isGrabbing);
    soft3.addFunc("getGrabIndex", &SoftBody3D::getGrabIndex);
    soft3.addFunc("applyForce", &SoftBody3D::applyForce);
    soft3.addFunc("interactAt", &SoftBody3D::interactAt);
    soft3.addFunc("setCollideWorld", &SoftBody3D::setCollideWorld);
    soft3.addFunc("getCollideWorld", &SoftBody3D::getCollideWorld);
    soft3.addFunc("reset", &SoftBody3D::reset);
    soft3.addFunc("getCols", &SoftBody3D::getCols);
    soft3.addFunc("getRows", &SoftBody3D::getRows);
    soft3.addFunc("getLayers", &SoftBody3D::getLayers);
    soft3.addFunc("getParticleCount", &SoftBody3D::getParticleCount);
    soft3.addFunc("getParticleX", &SoftBody3D::getParticleX);
    soft3.addFunc("getParticleY", &SoftBody3D::getParticleY);
    soft3.addFunc("getParticleZ", &SoftBody3D::getParticleZ);
    soft3.addFunc("setParticlePosition", &SoftBody3D::setParticlePosition);
    soft3.addFunc("getVolumeRatio", &SoftBody3D::getVolumeRatio);
    soft3.addFunc("destroy", &SoftBody3D::destroy);

    auto soft3Renderer = table.addClass<SoftBody3DRenderer>(
        "SoftBody3DRenderer", std::function<SoftBody3DRenderer*()>([]() -> SoftBody3DRenderer* { return nullptr; }),
        true);
    soft3Renderer.addFunc("setBody", &SoftBody3DRenderer::setBody);
    soft3Renderer.addFunc("setColor", &SoftBody3DRenderer::setColor);
    soft3Renderer.addFunc("draw", &SoftBody3DRenderer::draw);

    auto fluid =
        table.addClass<Fluid2D>("Fluid2D", std::function<Fluid2D*()>([]() -> Fluid2D* { return nullptr; }), true);
    fluid.addFunc("update", &Fluid2D::update);
    fluid.addFunc("setGravity", &Fluid2D::setGravity);
    fluid.addFunc("getGravityX", &Fluid2D::getGravityX);
    fluid.addFunc("getGravityY", &Fluid2D::getGravityY);
    fluid.addFunc("setSmoothingRadius", &Fluid2D::setSmoothingRadius);
    fluid.addFunc("getSmoothingRadius", &Fluid2D::getSmoothingRadius);
    fluid.addFunc("setRestDensity", &Fluid2D::setRestDensity);
    fluid.addFunc("getRestDensity", &Fluid2D::getRestDensity);
    fluid.addFunc("setPressureStiffness", &Fluid2D::setPressureStiffness);
    fluid.addFunc("getPressureStiffness", &Fluid2D::getPressureStiffness);
    fluid.addFunc("setNearPressureStiffness", &Fluid2D::setNearPressureStiffness);
    fluid.addFunc("getNearPressureStiffness", &Fluid2D::getNearPressureStiffness);
    fluid.addFunc("setViscosity", &Fluid2D::setViscosity);
    fluid.addFunc("getViscosity", &Fluid2D::getViscosity);
    fluid.addFunc("setIterations", &Fluid2D::setIterations);
    fluid.addFunc("getIterations", &Fluid2D::getIterations);
    fluid.addFunc("setBounds", &Fluid2D::setBounds);
    fluid.addFunc("clearBounds", &Fluid2D::clearBounds);
    fluid.addFunc("emit", &Fluid2D::emit);
    fluid.addFunc("clear", &Fluid2D::clear);
    fluid.addFunc("interactAt", &Fluid2D::interactAt);
    fluid.addFunc("setColor", &Fluid2D::setColor);
    fluid.addFunc("setParticleSize", &Fluid2D::setParticleSize);
    fluid.addFunc("getParticleSize", &Fluid2D::getParticleSize);
    fluid.addFunc("draw", &Fluid2D::draw);
    fluid.addFunc("getCapacity", &Fluid2D::getCapacity);
    fluid.addFunc("getParticleCount", &Fluid2D::getParticleCount);
    fluid.addFunc("getParticleX", &Fluid2D::getParticleX);
    fluid.addFunc("getParticleY", &Fluid2D::getParticleY);
    fluid.addFunc("getParticleVx", &Fluid2D::getParticleVx);
    fluid.addFunc("getParticleVy", &Fluid2D::getParticleVy);
    fluid.addFunc("destroy", &Fluid2D::destroy);
}

void Physics::expose(ssq::Class& cls) {
    const auto vm = cls.getHandle();
    cls.addFunc("getName", &Physics::getName);
    cls.addFunc("setMeter", &Physics::setMeter);
    cls.addFunc("getMeter", &Physics::getMeter);
    cls.addFunc("newWorld", &Physics::newWorld);
    cls.addFunc("newWorld3D", &Physics::newWorld3D);
    cls.addFunc("newWorld3DWithBackend", &Physics::newWorld3DWithBackend);
    cls.addFunc("newDistanceField3D", &Physics::newDistanceField3D);
    cls.addFunc("distanceField3DFromSdfBlob", [vm](Physics*, ssq::Object object) -> DistanceField3D* {
        auto value = script::valueFromSquirrel(object);
        if (!value) throw Exception("Physics.distanceField3DFromSdfBlob: invalid Value");
        auto blob = decodeSdfField3DBlob(value.value());
        if (!blob) throw Exception("Physics.distanceField3DFromSdfBlob: invalid SDF blob");
        auto field = distanceFieldFromSdfField3DBlob(blob.value());
        if (!field) throw Exception("Physics.distanceField3DFromSdfBlob: cannot import VertexGrid blob");
        (void)vm;
        return new DistanceField3D(std::move(field).takeValue());
    });
#if defined(EVE_PHYSICS_HAS_MODEL3D)
    cls.addFunc("createModelCollider",
                [vm](Physics*, Body3D* body, model3d::ModelData* model, ssq::Table options) -> ssq::Table {
                    const auto invalid = [vm](const char* message) {
                        return script::projectStatusResult(
                            vm, Status::failure(Diagnostic::error(DiagnosticCode::InvalidArgument, message,
                                                                  "physics.createModelCollider")));
                    };
                    if (!body || !model) return invalid("A target body and loaded model are required");

                    auto decoded = script::valueFromSquirrel(options);
                    if (!decoded) return script::projectStatusResult(vm, decoded.status());
                    const auto& fields = decoded.value();
                    const auto* mode   = fields.find("mode");
                    if (!mode || !mode->isString()) return invalid("Expected staticMesh or convexHull mode");

                    ModelColliderRecipe recipe;
                    if (mode->asString() == "convexHull")
                        recipe.mode = ModelColliderMode::ConvexHull;
                    else if (mode->asString() != "staticMesh")
                        return invalid("Expected staticMesh or convexHull mode");

                    if (const auto* index = fields.find("meshIndex")) {
                        if (!index->isInt64() || !std::in_range<int>(index->asInt()))
                            return invalid("Collider meshIndex must be an integer in range");
                        recipe.meshIndex = static_cast<int>(index->asInt());
                    }
                    if (const auto* budget = fields.find("maxHullVertices")) {
                        if (!budget->isInt64() || !std::in_range<int>(budget->asInt()))
                            return invalid("Collider maxHullVertices must be an integer in range");
                        recipe.maxHullVertices = static_cast<int>(budget->asInt());
                    }
                    if (const auto* scale = fields.find("scale")) {
                        if (!scale->isArray() || scale->arraySize() != 3)
                            return invalid("Collider scale requires three components");
                        for (std::size_t axis = 0; axis < recipe.scale.size(); ++axis) {
                            const auto& component = scale->at(axis);
                            if (!component.isInt64() && !component.isDouble())
                                return invalid("Collider scale components must be numbers");
                            recipe.scale[axis] = component.isInt64() ? static_cast<float>(component.asInt())
                                                                     : static_cast<float>(component.asDouble());
                        }
                    }

                    auto result    = createModelCollider(*body, *model, recipe);
                    auto projected = script::projectStatusResult(vm, result.status());
                    if (result) {
                        projected.set("value", &result.value().get());
                        script::markResultHasValue(projected);
                    }
                    return projected;
                });
#endif
    cls.addFunc("sdfField3DBlobFromDistanceField", [vm](Physics*, DistanceField3D* field) {
        if (!field)
            return script::projectStatusResult(
                vm, Status::failure(Diagnostic::error(DiagnosticCode::InvalidArgument, "Missing distance field",
                                                      "physics.sdf.field3d")));
        auto blob = sdfField3DBlobFromDistanceField(*field);
        if (!blob) return script::projectStatusResult(vm, blob.status());
        auto encoded = encodeSdfField3DBlob(blob.value());
        if (!encoded) return script::projectStatusResult(vm, encoded.status());
        return script::projectStatusResult(vm, Status::success(), std::move(encoded).takeValue());
    });
    cls.addFunc("newSoftBody3D", &Physics::newSoftBody3D);
    cls.addFunc("newSoftBody3DRenderer", &Physics::newSoftBody3DRenderer);
    cls.addFunc("newFluid2D", &Physics::newFluid2D);
}

}  // namespace eve::physics
