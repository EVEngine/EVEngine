// clang-format off
/* eve-test-policy:
{
  "schema": "evengine.test-policy",
  "version": 1,
  "origins": [
    "camera.cpp"
  ]
}
*/
// clang-format on

#include "camera/CameraController.h"
#include "camera/CameraController2D.h"
#include "camera/CinemaDirector.h"
#include "common/CameraObstruction.h"
#include "common/Capability.h"
#include "graphics/RenderSystem.h"
#include "graphics/RenderSystem3D.h"
#include "zeroerr/assert.h"
#include "zeroerr/unittest.h"

#include <cmath>
#include <cstdint>
#include <limits>
#include <string>

using namespace eve::camera;
using eve::graphics::Camera3D;

namespace {
bool near(float actual, float expected, float tolerance = 1e-3f) { return std::fabs(actual - expected) < tolerance; }

struct CameraRig {
    CameraController controller;
    Camera3D*        camera = Camera3D::createCamera();
    CameraRig() { controller.setCamera(camera); }
};

class ObstructionProbe final : public eve::ICameraObstructionQuery {
public:
    bool sphereCast(float, float, float, float, float, float, float, std::uint64_t mask, int ignored,
                    eve::CameraObstructionHit* hit) override {
        lastMask    = mask;
        lastIgnored = ignored;
        *hit        = {true, 42, .3f, 0.f, 0.f, 3.f, 0.f, 0.f, -1.f};
        return true;
    }
    std::uint64_t lastMask    = 0;
    int           lastIgnored = -1;
};

struct ScopedObstruction {
    explicit ScopedObstruction(ObstructionProbe& probe)
        : probe(probe), previous(eve::cap::query<eve::ICameraObstructionQuery>()) {
        eve::cap::provide<eve::ICameraObstructionQuery>(&probe);
    }
    ~ScopedObstruction() {
        if (previous)
            eve::cap::provide<eve::ICameraObstructionQuery>(previous);
        else
            eve::cap::revoke<eve::ICameraObstructionQuery>(&probe);
    }
    ObstructionProbe&             probe;
    eve::ICameraObstructionQuery* previous;
};
}  // namespace

TEST_CASE("camera.spec.modeAndPose") {
    SUB_CASE("mode parser accepts supported modes and preserves last valid mode on unknown input") {
        CameraController controller;
        REQUIRE(controller.getMode() == "follow");
        for (const char* mode : {"orbit", "topdown", "ortho", "firstperson", "cinematic", "lockon"}) {
            controller.setMode(mode);
            REQUIRE(controller.getMode() == mode);
        }
        controller.setMode("unsupported");
        REQUIRE(controller.getMode() == "lockon");
    };
    SUB_CASE("follow snap applies target and offset exactly") {
        CameraRig rig;
        rig.controller.setTarget(0.f, 0.f, 0.f);
        rig.controller.setOffset(0.f, 2.f, 6.f);
        rig.controller.snap();
        REQUIRE(near(rig.camera->data()->eyeX, 0.f));
        REQUIRE(near(rig.camera->data()->eyeY, 2.f));
        REQUIRE(near(rig.camera->data()->eyeZ, 6.f));
        REQUIRE(near(rig.camera->data()->targetX, 0.f));
    };
    SUB_CASE("orbit and topdown use their distinct eye and up vectors") {
        CameraRig rig;
        rig.controller.setTarget(4.f, 1.f, -2.f);
        rig.controller.setRadius(10.f);
        rig.controller.setAzimuth(0.f);
        rig.controller.setElevation(0.f);
        rig.controller.setMode("orbit");
        rig.controller.snap();
        REQUIRE(near(rig.camera->data()->eyeX, 4.f));
        REQUIRE(near(rig.camera->data()->eyeY, 1.f));
        REQUIRE(near(rig.camera->data()->eyeZ, 8.f));
        rig.controller.setMode("topdown");
        rig.controller.snap();
        REQUIRE(near(rig.camera->data()->eyeX, 4.f));
        REQUIRE(near(rig.camera->data()->eyeY, 11.f));
        REQUIRE(!rig.camera->isOrthographic());
        rig.controller.setOrthoHeight(24.f);
        rig.controller.setMode("ortho");
        rig.controller.snap();
        REQUIRE(near(rig.camera->data()->eyeX, 4.f));
        REQUIRE(near(rig.camera->data()->eyeY, 11.f));
        REQUIRE(rig.camera->isOrthographic());
        REQUIRE(near(rig.camera->getOrthoHeight(), 24.f));
        rig.controller.setMode("follow");
        REQUIRE(!rig.camera->isOrthographic());
        REQUIRE(near(rig.camera->data()->eyeZ, -2.f));
        REQUIRE(near(rig.camera->data()->upZ, -1.f));
    };
    SUB_CASE("lockon looks at midpoint and first-person looks forward from the target") {
        CameraRig rig;
        rig.controller.setTarget(0.f, 0.f, 0.f);
        rig.controller.setOffset(0.f, 2.f, 6.f);
        rig.controller.setLookAhead(0.f, 1.2f, 0.f);
        rig.controller.setSecondaryTarget(4.f, 0.f, 0.f);
        rig.controller.setMode("lockon");
        rig.controller.snap();
        REQUIRE(rig.controller.hasSecondaryTarget());
        REQUIRE(near(rig.camera->data()->eyeX, -6.f));
        REQUIRE(near(rig.camera->data()->targetX, 2.f));
        REQUIRE(near(rig.camera->data()->targetY, 1.2f));
        rig.controller.clearSecondaryTarget();
        REQUIRE(!rig.controller.hasSecondaryTarget());
        rig.controller.setYaw(0.f);
        rig.controller.setPitch(0.f);
        rig.controller.setMode("firstperson");
        rig.controller.snap();
        REQUIRE(near(rig.camera->data()->eyeX, 0.f));
        REQUIRE(near(rig.camera->data()->targetZ, 100.f));
    };
}

TEST_CASE("camera.spec.lensMotionAndObstruction") {
    SUB_CASE("lens clamps FOV and composes an off-center target") {
        CameraRig rig;
        rig.controller.setFov(200.f);
        REQUIRE(near(rig.controller.getFov(), 179.f));
        rig.controller.setComposition(.25f, 0.f);
        rig.controller.setTarget(0.f, 0.f, 0.f);
        rig.controller.setOffset(0.f, 0.f, 10.f);
        rig.controller.snap();
        REQUIRE(near(rig.camera->data()->fovYDeg, 179.f));
        REQUIRE(std::fabs(rig.camera->data()->targetX) > 1.f);
    };
    SUB_CASE("input and FOV impulse alter orbit and presentation temporarily") {
        CameraRig rig;
        rig.controller.setMode("orbit");
        rig.controller.setRadius(10.f);
        rig.controller.addInput(90.f, 10.f, -2.f);
        rig.controller.snap();
        REQUIRE(glm::length(glm::vec3(rig.camera->data()->eyeX, rig.camera->data()->eyeY, rig.camera->data()->eyeZ)) <
                8.1f);
        rig.controller.addFovImpulse(20.f, 1.f);
        rig.controller.update(.1f);
        REQUIRE(rig.camera->data()->fovYDeg > rig.controller.getFov());
    };
    SUB_CASE("smooth follow converges while maximum speed limits a single subsequent step") {
        CameraRig rig;
        rig.controller.setTarget(0.f, 0.f, 0.f);
        rig.controller.setOffset(0.f, 2.f, 6.f);
        rig.controller.setSmooth(10.f);
        rig.controller.update(1.f / 60.f);
        REQUIRE(near(rig.camera->data()->eyeY, 2.f, .01f));
        rig.controller.setTarget(10.f, 10.f, 10.f);
        for (int i = 0; i < 600; ++i) rig.controller.update(1.f / 60.f);
        REQUIRE(near(rig.camera->data()->eyeX, 10.f, .1f));
        REQUIRE(near(rig.camera->data()->eyeY, 12.f, .1f));
        rig.controller.setMaxSpeed(1.f);
        rig.controller.setTarget(100.f, 0.f, 0.f);
        const float before = rig.camera->data()->eyeX;
        rig.controller.update(1.f / 60.f);
        REQUIRE(std::fabs(rig.camera->data()->eyeX - before) <= 1.f / 60.f + .001f);
    };
    SUB_CASE("static collision retracts and recovers after clearing boxes") {
        CameraRig rig;
        rig.controller.setTarget(0.f, 0.f, 0.f);
        rig.controller.setOffset(0.f, 0.f, 10.f);
        rig.controller.setSmooth(100.f);
        rig.controller.setCollisionEnabled(true);
        rig.controller.setCollisionRadius(.25f);
        rig.controller.addCollisionBox(-1.f, -1.f, 4.f, 1.f, 1.f, 5.f);
        rig.controller.update(1.f / 60.f);
        REQUIRE(rig.controller.isObstructed());
        REQUIRE(rig.camera->data()->eyeZ < 4.f);
        rig.controller.clearCollisionBoxes();
        rig.controller.update(1.f / 60.f);
        REQUIRE(!rig.controller.isObstructed());
    };
    SUB_CASE("a new obstruction clamps the final eye immediately despite follow damping") {
        CameraRig rig;
        rig.controller.setOffset(0.f, 0.f, 10.f);
        rig.controller.setSmooth(1.f);
        rig.controller.setCollisionEnabled(true);
        rig.controller.snap();
        REQUIRE(near(rig.camera->data()->eyeZ, 10.f));

        rig.controller.addCollisionBox(-1.f, -1.f, 4.f, 1.f, 1.f, 5.f);
        rig.controller.update(1.f / 60.f);
        REQUIRE(rig.controller.isObstructed());
        REQUIRE(rig.camera->data()->eyeZ < 3.75f);
        rig.controller.snap();
        REQUIRE(rig.camera->data()->eyeZ < 3.75f);
    };
    SUB_CASE("obstruction offsets preserve distance until every alternate is blocked") {
        CameraRig rig;
        rig.controller.setOffset(0.f, 0.f, 10.f);
        rig.controller.setCollisionEnabled(true);
        rig.controller.setCollisionRadius(.1f);
        REQUIRE(rig.controller.setOcclusionOffsets(4.f, 4.f).ok());
        rig.controller.addCollisionBox(-1.f, -1.f, 4.f, 1.f, 1.f, 5.f);
        rig.controller.snap();
        REQUIRE(near(rig.camera->getEyeX(), 4.f));
        REQUIRE(near(rig.camera->getEyeZ(), 10.f));
        REQUIRE(rig.controller.captureDebugState().occlusionCandidate == 0);

        rig.controller.addCollisionBox(1.f, -1.f, 4.f, 3.f, 1.f, 5.f);
        rig.controller.snap();
        REQUIRE(near(rig.camera->getEyeX(), -4.f));
        REQUIRE(rig.controller.captureDebugState().occlusionCandidate == 1);

        rig.controller.addCollisionBox(-3.f, -1.f, 4.f, -1.f, 1.f, 5.f);
        rig.controller.snap();
        REQUIRE(near(rig.camera->getEyeY(), 4.f));
        REQUIRE(rig.controller.captureDebugState().occlusionCandidate == 2);

        rig.controller.addCollisionBox(-1.f, 1.f, 4.f, 1.f, 3.f, 5.f);
        rig.controller.snap();
        REQUIRE(rig.camera->getEyeZ() < 4.f);
        REQUIRE(rig.controller.captureDebugState().occlusionCandidate == -1);
    };
    SUB_CASE("position impulses cannot push the final eye through an obstruction") {
        CameraRig rig;
        rig.controller.setOffset(0.f, 0.f, 10.f);
        rig.controller.setCollisionEnabled(true);
        rig.controller.addCollisionBox(-10.f, -10.f, 4.f, 10.f, 10.f, 5.f);
        rig.controller.addImpulse(2.f, 0.f, 1.f, 2);
        rig.controller.update(0.f);
        REQUIRE(rig.controller.isObstructed());
        REQUIRE(rig.camera->data()->eyeZ < 3.75f);
    };
    SUB_CASE("lock-on framing adapts to viewport aspect while preserving the base lens") {
        CameraRig rig;
        rig.controller.setMode("lockon");
        rig.controller.setTarget(0.f, 0.f, 0.f);
        rig.controller.setSecondaryTarget(0.f, 4.f, 6.f);
        rig.controller.setOffset(0.f, 0.f, 4.f);
        rig.controller.setFov(20.f);
        REQUIRE(rig.controller.setLockOnFraming(1.f, .1f, 100.f).ok());
        rig.controller.snap();
        REQUIRE(rig.camera->data()->fovYDeg > 20.f);
        REQUIRE(near(rig.controller.getFov(), 20.f));

        REQUIRE(rig.controller.setCameraRoll(90.f).ok());
        REQUIRE(rig.controller.setLockOnFraming(.5f, .1f, 100.f).ok());
        rig.controller.snap();
        const float portraitFov = rig.camera->data()->fovYDeg;
        REQUIRE(rig.controller.setLockOnFraming(2.f, .1f, 100.f).ok());
        rig.controller.snap();
        REQUIRE(rig.camera->data()->fovYDeg < portraitFov);
        rig.controller.clearSecondaryTarget();
        rig.controller.snap();
        REQUIRE(near(rig.camera->data()->fovYDeg, 20.f));
    };
    SUB_CASE("capability query carries mask and ignored body into obstruction cast") {
        ObstructionProbe  probe;
        ScopedObstruction registration(probe);
        CameraRig         rig;
        rig.controller.setTarget(0.f, 0.f, 0.f);
        rig.controller.setOffset(0.f, 0.f, 10.f);
        rig.controller.setCollisionEnabled(true);
        rig.controller.setCollisionMask(7);
        rig.controller.setCollisionIgnoredBody(9);
        rig.controller.update(0.f);
        REQUIRE(rig.controller.isObstructed());
        REQUIRE(rig.controller.getCollisionBodyId() == 42);
        REQUIRE(rig.camera->data()->eyeZ < 3.f);
        REQUIRE(probe.lastMask == 7);
        REQUIRE(probe.lastIgnored == 9);
    };
}

TEST_CASE("camera.spec.lateUpdateToolsAndAuthoredMotion") {
    SUB_CASE("resetMotion drops follow lag and records the current collision probe") {
        CameraRig rig;
        rig.controller.setOffset(0.f, 0.f, 10.f);
        rig.controller.setTarget(0.f, 0.f, 0.f);
        rig.controller.snap();
        REQUIRE(rig.controller.addRig("follow", "follow", 1));
        REQUIRE(rig.controller.activateRig("follow", 2.f));
        rig.controller.update(0.5f);
        REQUIRE(rig.controller.captureDebugState().blendWeight < 1.f);
        rig.controller.setTarget(20.f, 0.f, 0.f);
        rig.controller.setCollisionEnabled(true);
        rig.controller.addCollisionBox(18.f, -2.f, 4.f, 22.f, 2.f, 5.f);
        rig.controller.resetMotion();
        const auto state = rig.controller.captureDebugState();
        REQUIRE(state.activeRig == "follow");
        REQUIRE(near(state.eye.x, 20.f));
        REQUIRE(near(state.blendWeight, 1.f));
        REQUIRE(state.probeValid);
        REQUIRE(state.obstructed);
        REQUIRE(near(state.probeStart.x, 20.f));
        REQUIRE(state.probeEnd.z > state.probeLimit.z);
        REQUIRE(state.probeLimit.z > state.eye.z);
    };
    SUB_CASE("pose-only timelines play, scrub and survive an asset round-trip") {
        CameraRig rig;
        auto&     controller = rig.controller;
        controller.setMode("cinematic");
        REQUIRE(controller.setTimelinePose(0.f, 0.f, 2.f, 10.f, 0.f, 0.f, 0.f).ok());
        REQUIRE(controller.setTimelinePose(1.f, 10.f, 2.f, 10.f, 0.f, 0.f, 0.f).ok());
        REQUIRE(controller.setTimelinePose(3.f, 10.f, 6.f, 10.f, 0.f, 2.f, 0.f).ok());
        REQUIRE(controller.setTimelinePose(3.f, 10.f, 6.f, 8.f, 0.f, 2.f, 0.f).ok());
        controller.playTimeline(false);
        controller.update(.5f);
        REQUIRE(controller.isTimelinePlaying());
        REQUIRE(rig.camera->getEyeX() > 5.25f);
        REQUIRE(rig.camera->getEyeX() < 6.f);
        const auto scriptPose = rig.camera->getEyeX();
        CameraRig  restored;
        restored.controller.setMode("cinematic");
        REQUIRE(restored.controller.deserializeAsset(controller.serializeAsset()));
        REQUIRE(!restored.controller.deserializeAsset(R"({"version":1,"floats":[{"property":"unknown"}]})"));
        restored.controller.seekTimeline(.5f);
        restored.controller.snap();
        REQUIRE(near(restored.camera->getEyeX(), scriptPose));
        controller.update(5.f);
        REQUIRE(!controller.isTimelinePlaying());
        REQUIRE(near(controller.getTimelineTime(), 3.f));
        REQUIRE(near(rig.camera->getEyeZ(), 8.f));
    };
    SUB_CASE("spatial shake honors radius, channel, and attack-decay envelope") {
        CameraRig  rig;
        const auto sample = [&](float distance, unsigned int channels, float age) {
            auto& camera = rig.controller;
            camera.clearImpulses();
            camera.snap();
            camera.setShakeChannels(channels);
            CameraShakeProfile profile;
            profile.fov           = 20.f;
            profile.duration      = 1.f;
            profile.attack        = .25f;
            profile.decayExponent = 2.f;
            profile.innerRadius   = 2.f;
            profile.outerRadius   = 10.f;
            profile.channels      = 2;
            REQUIRE(camera.addSpatialShake(profile, distance, 2.f, 6.f, 7).ok());
            camera.setSmooth(1000.f);
            camera.update(age);
            return rig.camera->getFov();
        };
        REQUIRE(near(sample(0.f, 2, .25f), 80.f));
        REQUIRE(near(sample(6.f, 2, .25f), 70.f));
        REQUIRE(near(sample(10.f, 2, .25f), 60.f));
        REQUIRE(near(sample(0.f, 1, .25f), 60.f));
        REQUIRE(near(sample(0.f, 2, .625f), 65.f));
    };
}

TEST_CASE("camera.spec.zonesRailAndLiveEdits") {
    SUB_CASE("outputs arbitrate overlapping zones independently and hand back outside the exit margin") {
        CameraRig first;
        for (const auto& name : {"free", "hall", "overlook"})
            REQUIRE(first.controller.addRig(name, "follow", name == std::string("free") ? 10 : 0));
        REQUIRE(first.controller.setRigZone("hall-zone", "hall", 1, 1.f, -2.f, -2.f, 5.f, 2.f, 2.f).ok());
        REQUIRE(first.controller.setRigZone("overlap", "overlook", 3, 3.f, -1.f, -1.f, 4.f, 1.f, 1.f).ok());
        REQUIRE(first.controller.setZoneExitMargin(.5f).ok());
        CameraRig second;
        REQUIRE(second.controller.deserializeAsset(first.controller.serializeAsset()));
        REQUIRE(first.controller.setZoneAnchor(0.f, 0.f, 0.f).ok());
        first.controller.update(.3f);
        REQUIRE(first.controller.getActiveRig() == "free");
        REQUIRE(first.controller.setZoneAnchor(3.5f, 0.f, 0.f).ok());
        REQUIRE(second.controller.setZoneAnchor(2.f, 0.f, 0.f).ok());
        first.controller.update(.3f);
        second.controller.update(.3f);
        REQUIRE(first.controller.getActiveRig() == "overlook");
        REQUIRE(second.controller.getActiveRig() == "hall");
        REQUIRE(first.controller.setZoneAnchor(4.25f, 0.f, 0.f).ok());
        first.controller.update(.3f);
        REQUIRE(first.controller.getActiveZone() == "overlap");
        REQUIRE(first.controller.setZoneAnchor(4.6f, 0.f, 0.f).ok());
        first.controller.update(.3f);
        REQUIRE(first.controller.getActiveZone() == "hall-zone");
        REQUIRE(first.controller.setZoneAnchor(6.f, 0.f, 0.f).ok());
        first.controller.update(.3f);
        REQUIRE(first.controller.getActiveRig() == "free");
        REQUIRE(second.controller.getActiveRig() == "hall");
    };
    SUB_CASE("distance-based timing remaps uneven position keys and aims along the tangent") {
        CameraRig original;
        auto&     controller = original.controller;
        controller.setMode("cinematic");
        REQUIRE(controller.setTimelinePose(0.f, 0.f, 2.f, 10.f, 0.f, 0.f, 0.f).ok());
        REQUIRE(controller.setTimelinePose(1.f, 2.f, 2.f, 10.f, 0.f, 0.f, 0.f).ok());
        REQUIRE(controller.setTimelinePose(2.f, 12.f, 2.f, 10.f, 0.f, 0.f, 0.f).ok());
        REQUIRE(controller.setTimelineRail("tangent", true).ok());
        CameraRig loaded;
        loaded.controller.setMode("cinematic");
        REQUIRE(loaded.controller.deserializeAsset(controller.serializeAsset()));
        for (int sample = 0; sample <= 4; ++sample) {
            loaded.controller.seekTimeline(sample * .5f);
            loaded.controller.snap();
            REQUIRE(near(loaded.camera->getEyeX(), sample * 3.f, .03f));
            REQUIRE(loaded.camera->getTargetX() > loaded.camera->getEyeX());
            REQUIRE(near(loaded.camera->getTargetZ(), 10.f));
        }
        REQUIRE(loaded.controller.setTimelineRail("lookAt", false).ok());
        loaded.controller.seekTimeline(1.f);
        loaded.controller.snap();
        REQUIRE(near(loaded.camera->getEyeX(), 2.f));
        REQUIRE(near(loaded.camera->getTargetZ(), 0.f));
    };
    SUB_CASE("key and cut edits reevaluate the current playhead without replaying markers") {
        CameraRig rig;
        auto&     controller = rig.controller;
        REQUIRE(controller.addRig("free", "follow", 10));
        controller.setTarget(16.f, 0.f, 0.f);
        REQUIRE(controller.addRig("next", "follow", 0));
        REQUIRE(controller.addTimelineCutWithCurve(1.f, "next", 2.f, "easeIn").ok());
        REQUIRE(controller.addTimelineEvent(.5f, "once", ""));
        controller.playTimeline(true);
        controller.update(1.5f);
        REQUIRE(near(rig.camera->getEyeX(), 1.f));
        REQUIRE(controller.editTimelineCut(1.f, 1.f, "next", 2.f, "linear").ok());
        REQUIRE(near(rig.camera->getEyeX(), 4.f));
        REQUIRE(controller.setTimelineFloat(1.5f, "fov", 75.f).ok());
        REQUIRE(controller.setTimelineFloat(1.5f, "fov", 80.f).ok());
        REQUIRE(near(rig.camera->getFov(), 80.f));
        REQUIRE(near(controller.getTimelineTime(), 1.5f));
        REQUIRE(controller.isTimelinePlaying());
        REQUIRE(controller.getPendingTimelineEventCount() == 1);
    };
}

TEST_CASE("camera.spec.camera2dDragAndViewportBounds") {
    auto*              camera = eve::graphics::Camera2D::createCamera();
    CameraController2D controller;
    controller.setCamera(camera);
    REQUIRE(controller.setDamping(0.f).ok());
    REQUIRE(controller.setDragZone(.5f, .5f).ok());
    REQUIRE(controller.setTarget(20.f, 0.f).ok());
    REQUIRE(controller.update(0.f, 100, 80).ok());
    REQUIRE(near(camera->getX(), 0.f));
    REQUIRE(controller.setTarget(45.f, 0.f).ok());
    REQUIRE(controller.update(0.f, 100, 80).ok());
    REQUIRE(near(camera->getX(), 20.f));
    REQUIRE(controller.setBounds(0.f, 0.f, 200.f, 50.f).ok());
    REQUIRE(controller.setTarget(200.f, 0.f).ok());
    REQUIRE(controller.snap(100, 80).ok());
    REQUIRE(near(camera->getX(), 150.f));
    REQUIRE(near(camera->getY(), 25.f));
    camera->setZoom(2.f);
    REQUIRE(controller.snap(100, 80).ok());
    REQUIRE(near(camera->getX(), 175.f));
    REQUIRE(near(camera->getY(), 20.f));
    REQUIRE(!controller.snap(0, 80).ok());
}

TEST_CASE("camera.spec.camera2dRoomHandoff") {
    auto*              camera = eve::graphics::Camera2D::createCamera();
    CameraController2D controller;
    controller.setCamera(camera);
    REQUIRE(controller.setBounds(0.f, 0.f, 300.f, 100.f).ok());
    REQUIRE(controller.setRoom("hall", 0, 0.f, 0.f, 100.f, 100.f).ok());
    REQUIRE(controller.setRoom("door", 1, 90.f, 0.f, 140.f, 100.f).ok());
    REQUIRE(controller.setRoomExitMargin(5.f).ok());

    REQUIRE(controller.setTarget(60.f, 30.f).ok());
    REQUIRE(controller.snap(40, 40).ok());
    REQUIRE(controller.getActiveRoom() == "hall");
    REQUIRE(near(camera->getX(), 60.f));
    REQUIRE(controller.setTarget(95.f, 30.f).ok());
    REQUIRE(controller.snap(40, 40).ok());
    REQUIRE(controller.getActiveRoom() == "door");
    REQUIRE(near(camera->getX(), 110.f));
    REQUIRE(controller.setTarget(143.f, 30.f).ok());
    REQUIRE(controller.snap(40, 40).ok());
    REQUIRE(controller.getActiveRoom() == "door");
    REQUIRE(near(camera->getX(), 120.f));
    REQUIRE(controller.setTarget(147.f, 30.f).ok());
    REQUIRE(controller.snap(40, 40).ok());
    REQUIRE(controller.getActiveRoom().empty());
    REQUIRE(near(camera->getX(), 147.f));
}

TEST_CASE("camera.spec.rigsTimelineAndPlayback") {
    SUB_CASE("priority selects an enabled rig and rejects an invalid mode") {
        CameraRig rig;
        REQUIRE(rig.controller.addRig("gameplay", "follow", 10));
        REQUIRE(rig.controller.addRig("boss", "orbit", 20));
        REQUIRE(!rig.controller.addRig("bad", "unknown", 30));
        rig.controller.update(0.f);
        REQUIRE(rig.controller.getActiveRig() == "boss");
        REQUIRE(rig.controller.getMode() == "orbit");
        REQUIRE(rig.controller.setRigEnabled("boss", false));
        rig.controller.update(.3f);
        REQUIRE(rig.controller.getActiveRig() == "gameplay");
        REQUIRE(rig.controller.removeRig("boss"));
    };
    SUB_CASE("Rig blending tracks its live destination and restarts from the current pose") {
        CameraRig rig;
        rig.controller.setOffset(0.f, 0.f, 10.f);
        rig.controller.snap();
        REQUIRE(rig.controller.addRig("follow", "follow", 0));
        REQUIRE(rig.controller.addRig("ortho", "ortho", 0));
        REQUIRE(rig.controller.activateRig("follow", 1.f));
        rig.controller.setTarget(10.f, 0.f, 0.f);
        rig.controller.update(.5f);
        REQUIRE(near(rig.camera->data()->eyeX, 5.f));

        REQUIRE(rig.controller.activateRig("ortho", 1.f));
        rig.controller.update(0.f);
        REQUIRE(near(rig.camera->data()->eyeX, 5.f));
        rig.controller.update(1.f);
        REQUIRE(rig.camera->isOrthographic());

        REQUIRE(rig.controller.activateRig("follow", 1.f));
        rig.controller.setTarget(20.f, 0.f, 0.f);
        rig.controller.update(1.f);
        REQUIRE(!rig.camera->isOrthographic());
        REQUIRE(near(rig.camera->data()->eyeX, 20.f));
    };
    SUB_CASE("timeline cuts, queues markers, interpolates FOV, and serializes") {
        CameraRig rig;
        REQUIRE(rig.controller.addRig("wide", "follow", 0));
        REQUIRE(rig.controller.addRig("hero", "orbit", 0));
        REQUIRE(rig.controller.addTimelineCut(0.f, "wide", 0.f));
        REQUIRE(rig.controller.addTimelineCut(1.f, "hero", .25f));
        REQUIRE(rig.controller.addTimelineEvent(.1f, "one", "1"));
        REQUIRE(rig.controller.addTimelineEvent(.2f, "two", "2"));
        REQUIRE(rig.controller.addTimelineFloat(0.f, "fov", 40.f));
        REQUIRE(rig.controller.addTimelineFloat(1.f, "fov", 80.f));
        REQUIRE(!rig.controller.addTimelineFloat(0.f, "unknown", 1.f));
        rig.controller.playTimeline(false);
        rig.controller.update(.5f);
        REQUIRE(rig.controller.getActiveRig() == "wide");
        REQUIRE(rig.controller.getPendingTimelineEventCount() == 2);
        REQUIRE(rig.controller.consumeTimelineEvent() == "one");
        REQUIRE(rig.controller.getTimelineEventData() == "1");
        REQUIRE(rig.controller.consumeTimelineEvent() == "two");
        REQUIRE(rig.controller.getTimelineEventData() == "2");
        REQUIRE(near(rig.controller.getFov(), 60.f));
        rig.controller.update(.75f);
        REQUIRE(rig.controller.getActiveRig() == "hero");
        REQUIRE(!rig.controller.isTimelinePlaying());
        auto             serialized = rig.controller.serializeAsset();
        CameraController loaded;
        REQUIRE(loaded.deserializeAsset(serialized));
        REQUIRE(loaded.getRigCount() == 2);
        REQUIRE(near(loaded.getTimelineDuration(), 1.25f));
        REQUIRE(!loaded.deserializeAsset("{}"));
    };
    SUB_CASE("timeline cut, scrub, interrupted blend and wrap sample the same authored shot") {
        CameraRig live;
        CameraRig largeStep;
        for (auto* fixture : {&live, &largeStep}) {
            auto& controller = fixture->controller;
            controller.setOffset(0.f, 0.f, 10.f);
            REQUIRE(controller.addRig("A", "follow", 20));
            controller.setTarget(10.f, 0.f, 0.f);
            controller.setFov(80.f);
            REQUIRE(controller.addRig("B", "follow", 10));
            controller.setTarget(20.f, 0.f, 0.f);
            controller.setFov(100.f);
            REQUIRE(controller.addRig("C", "follow", 0));
            REQUIRE(controller.addTimelineCut(1.f, "B", 1.f));
            REQUIRE(controller.addTimelineCut(1.5f, "C", 1.f));
            REQUIRE(controller.addTimelineEvent(.125f, "start", ""));
            controller.playTimeline(true);
        }
        live.controller.update(1.f);
        REQUIRE(near(live.camera->getEyeX(), 0.f));
        REQUIRE(near(live.controller.captureDebugState().blendWeight, 0.f));
        live.controller.update(.25f);
        REQUIRE(near(live.camera->getEyeX(), 1.5625f));
        live.controller.update(.25f);
        REQUIRE(near(live.camera->getEyeX(), 5.f));
        live.controller.update(.5f);
        largeStep.controller.update(2.f);
        REQUIRE(near(live.camera->getEyeX(), 12.5f));
        REQUIRE(near(live.camera->getEyeX(), largeStep.camera->getEyeX()));
        REQUIRE(near(live.camera->getFov(), largeStep.camera->getFov()));

        live.controller.seekTimeline(2.f);
        live.controller.snap();
        REQUIRE(near(live.camera->getEyeX(), 12.5f));
        REQUIRE(live.controller.getActiveRig() == "C");
        REQUIRE(near(live.controller.captureDebugState().blendWeight, .5f));

        live.controller.update(.75f);
        REQUIRE(near(live.controller.getTimelineTime(), .25f));
        REQUIRE(live.controller.getActiveRig() == "A");
        REQUIRE(near(live.camera->getEyeX(), 0.f));
        REQUIRE(live.controller.getPendingTimelineEventCount() == 2);

        live.controller.seekTimeline(1.25f);
        live.controller.snap();
        REQUIRE(near(live.camera->getEyeX(), 1.5625f));
        live.controller.seekTimeline(0.f);
        live.controller.snap();
        REQUIRE(live.controller.getActiveRig() == "A");
        REQUIRE(near(live.camera->getEyeX(), 0.f));
    };
    SUB_CASE("authored gameplay transitions prefer an exact pair and persist their curve") {
        CameraRig source;
        auto&     controller = source.controller;
        REQUIRE(controller.addRig("A", "follow", 10));
        controller.setTarget(16.f, 0.f, 0.f);
        REQUIRE(controller.addRig("B", "follow", 0));
        REQUIRE(controller.setRigTransition("", "", 4.f, "linear").ok());
        REQUIRE(controller.setRigTransition("", "B", 1.f, "easeOut").ok());
        REQUIRE(controller.setRigTransition("A", "B", 2.f, "easeIn").ok());
        REQUIRE(!controller.setRigTransition("A", "B", 1.f, "unknown").ok());

        CameraRig loaded;
        REQUIRE(loaded.controller.deserializeAsset(controller.serializeAsset()));
        loaded.controller.update(0.f);
        REQUIRE(loaded.controller.setRigPriority("B", 20));
        loaded.controller.update(.5f);
        REQUIRE(near(loaded.controller.captureDebugState().blendWeight, .0625f));
        REQUIRE(near(loaded.camera->getEyeX(), 1.f));
        REQUIRE(loaded.controller.setRigTransition("B", "A", 0.f, "linear").ok());
        REQUIRE(loaded.controller.transitionToRig("A").ok());
        loaded.controller.setRigPriority("A", 30);
        loaded.controller.update(0.f);
        REQUIRE(near(loaded.camera->getEyeX(), 0.f));
    };
    SUB_CASE("cinematic switch blends between views and sequence stops without losing target") {
        CameraRig rig;
        rig.controller.setMode("cinematic");
        rig.controller.addView("a", 0.f, 1.f, 2.f, 3.f, 4.f, 5.f);
        rig.controller.addView("b", 6.f, 7.f, 8.f, 9.f, 10.f, 11.f);
        REQUIRE(!rig.controller.switchTo("absent", 1.f));
        REQUIRE(rig.controller.switchTo("a", 0.f));
        rig.controller.update(0.f);
        REQUIRE(near(rig.camera->data()->eyeX, 0.f));
        REQUIRE(rig.controller.switchTo("b", 2.f));
        rig.controller.update(1.f);
        REQUIRE(near(rig.camera->data()->eyeX, 3.f, .05f));
        rig.controller.update(1.f);
        REQUIRE(near(rig.camera->data()->eyeX, 6.f, .05f));
        rig.controller.playSequence(.5f);
        REQUIRE(rig.controller.isPlaying());
        rig.controller.stopSequence();
        REQUIRE(!rig.controller.isPlaying());
    };
    SUB_CASE("float-only playback survives a rejected late asset entry") {
        CameraRig rig;
        REQUIRE(rig.controller.addTimelineFloat(0.f, "fov", 40.f));
        REQUIRE(rig.controller.addTimelineFloat(1.f, "fov", 80.f));
        REQUIRE(!rig.controller.addTimelineFloat(std::numeric_limits<float>::quiet_NaN(), "fov", 50.f));
        rig.controller.playTimeline(false);
        REQUIRE(rig.controller.isTimelinePlaying());
        rig.controller.update(.5f);
        const auto before = rig.controller.serializeAsset();
        REQUIRE(!rig.controller.deserializeAsset(R"({"version":1,"events":[{"time":0,"name":"new"}],"floats":[{}]})"));
        CHECK_EQ(rig.controller.serializeAsset(), before);
        CHECK(rig.controller.isTimelinePlaying());
        CHECK(near(rig.controller.getTimelineTime(), .5f));
        CHECK(near(rig.controller.getFov(), 60.f));
    };
    SUB_CASE("registered combat cue produces a transient position and FOV impulse") {
        CameraRig rig;
        rig.controller.setTarget(0.f, 0.f, 0.f);
        rig.controller.setOffset(0.f, 0.f, 5.f);
        rig.controller.snap();
        REQUIRE(!rig.controller.getActionCuesEnabled());
        rig.controller.setActionCuesEnabled(true);
        auto registry = eve::action::ActionNotifyRegistry::withBuiltins();
        REQUIRE(registry.ok());
        eve::action::ActionTimelineEvent event{eve::action::ActionTimelineEventKind::Notify,
                                               *eve::LogicalId::parse("camera-track:main"),
                                               *eve::LogicalId::parse("camera-cue:impact"),
                                               *eve::LogicalId::parse("presentation:camera"),
                                               eve::Duration::zero(),
                                               {{"cue", "combat:impact"},
                                                {"positionAmplitude", 1.0},
                                                {"rotationAmplitude", 0.0},
                                                {"fovAmplitude", 5.0},
                                                {"durationSeconds", .2},
                                                {"seed", 9}}};
        eve::action::ActionNotifyContext context;
        context.executionId = eve::action::ActionExecutionId{303};
        REQUIRE(registry.value().dispatch(event, context).ok());
        rig.controller.update(.05f);
        REQUIRE(std::fabs(rig.camera->data()->eyeX) > 1e-3f);
        REQUIRE(rig.camera->data()->fovYDeg > rig.controller.getFov());
        rig.controller.setActionCuesEnabled(false);
        REQUIRE(!rig.controller.getActionCuesEnabled());
    };
    SUB_CASE("no-camera updates and snaps are safe no-ops") {
        CameraController controller;
        controller.setMode("orbit");
        controller.snap();
        controller.update(.1f);
        controller.playSequence(1.f);
        controller.update(1.f);
        controller.stopSequence();
        REQUIRE(!controller.isPlaying());
    };
}

TEST_CASE("camera.spec.cinemaDirectorOverviewStack") {
    SUB_CASE("setView upserts fov and framing restore returns gameplay pose") {
        CameraRig rig;
        rig.controller.setMode("follow");
        rig.controller.setTarget(1.f, 2.f, 3.f);
        rig.controller.setOffset(0.f, 2.f, 6.f);
        rig.controller.setFov(55.f);
        rig.controller.snap();
        auto snap = rig.controller.captureFraming();
        REQUIRE(snap.mode == "follow");
        REQUIRE(near(snap.targetX, 1.f));
        REQUIRE(rig.controller.setView("plaza", 10.f, 8.f, 10.f, 0.f, 1.f, 0.f, 40.f).ok());
        rig.controller.setMode("cinematic");
        REQUIRE(rig.controller.switchTo("plaza", 0.f));
        rig.controller.snap();
        REQUIRE(near(rig.camera->data()->eyeX, 10.f));
        REQUIRE(rig.controller.restoreFraming(snap, 0.f).ok());
        REQUIRE(rig.controller.getMode() == "follow");
        REQUIRE(near(rig.controller.getTargetX(), 1.f));
        REQUIRE(near(rig.camera->data()->eyeY, 4.f));
    };
    SUB_CASE("push overview pauses director, film moves advance, pop restores follow") {
        CameraRig rig;
        CinemaDirector director;
        REQUIRE(director.bind(&rig.controller).ok());
        rig.controller.setMode("follow");
        rig.controller.setTarget(0.f, 1.f, 0.f);
        rig.controller.setOffset(0.f, 2.f, 6.f);
        rig.controller.setFov(50.f);
        REQUIRE(rig.controller.addRig("gameplay", "follow", 10));
        rig.controller.snap();
        REQUIRE(rig.controller.getDirectorEnabled());
        REQUIRE(director.defineOverview("plaza", 12.f, 9.f, 12.f, 0.f, 1.f, 0.f, 42.f).ok());
        REQUIRE(director.pushOverview("plaza", 0.f).ok());
        REQUIRE(director.isActive());
        REQUIRE(director.depth() == 1);
        REQUIRE(director.getActiveOverview() == "plaza");
        REQUIRE(!rig.controller.getDirectorEnabled());
        REQUIRE(near(rig.camera->data()->eyeX, 12.f));
        const float beforeDolly =
            glm::length(glm::vec3(rig.camera->data()->eyeX, rig.camera->data()->eyeY, rig.camera->data()->eyeZ) -
                        glm::vec3(rig.camera->data()->targetX, rig.camera->data()->targetY, rig.camera->data()->targetZ));
        REQUIRE(director.dolly(3.f, 1.f).ok());
        REQUIRE(director.isMovePlaying());
        for (int i = 0; i < 70; ++i) {
            REQUIRE(director.update(1.f / 60.f).ok());
            rig.controller.update(1.f / 60.f);
        }
        REQUIRE(!director.isMovePlaying());
        const float afterDolly =
            glm::length(glm::vec3(rig.camera->data()->eyeX, rig.camera->data()->eyeY, rig.camera->data()->eyeZ) -
                        glm::vec3(rig.camera->data()->targetX, rig.camera->data()->targetY, rig.camera->data()->targetZ));
        REQUIRE(afterDolly < beforeDolly - 2.5f);
        REQUIRE(director.crane(2.f, .5f).ok());
        for (int i = 0; i < 40; ++i) {
            REQUIRE(director.update(1.f / 60.f).ok());
            rig.controller.update(1.f / 60.f);
        }
        REQUIRE(director.orbitReveal(45.f, .5f).ok());
        for (int i = 0; i < 40; ++i) {
            REQUIRE(director.update(1.f / 60.f).ok());
            rig.controller.update(1.f / 60.f);
        }
        REQUIRE(director.pop(0.f).ok());
        REQUIRE(!director.isActive());
        REQUIRE(rig.controller.getMode() == "follow");
        REQUIRE(rig.controller.getDirectorEnabled());
        REQUIRE(near(rig.camera->data()->eyeZ, 6.f, .05f));
    };
    SUB_CASE("rejects unbound moves and unknown overviews") {
        CinemaDirector director;
        REQUIRE(!director.pushOverview("missing", 0.f).ok());
        CameraRig rig;
        REQUIRE(director.bind(&rig.controller).ok());
        REQUIRE(!director.dolly(1.f, 1.f).ok());
        REQUIRE(!director.defineOverview("", 0.f, 1.f, 2.f, 0.f, 0.f, 0.f, 40.f).ok());
        REQUIRE(director.defineOverview("a", 0.f, 2.f, 5.f, 0.f, 1.f, 0.f, 40.f).ok());
        REQUIRE(!director.pushOverview("absent", 0.f).ok());
    };
}

TEST_CASE("graphics.camera3d.spec.renderParameters") {
    Camera3D* camera = Camera3D::createCamera();
    REQUIRE(camera->getLayerCullDistance(7) == 0.f);
    camera->setLayerCullDistance(7, 125.f);
    camera->setShadowLayerCullDistance(7, 80.f);
    REQUIRE(camera->getLayerCullDistance(7) == 125.f);
    REQUIRE(camera->getShadowLayerCullDistance(7) == 80.f);
    auto* renderable = eve::graphics::Renderable3D::create();
    renderable->setLayer(7);
    REQUIRE(renderable->getLayer() == 7);
    camera->setDepthOfField(20.f, 5.f, 12.f);
    REQUIRE(camera->data()->dofFocusDistance == 20.f);
    REQUIRE(camera->data()->dofMaxBlurPx == 5.f);
    camera->clearDepthOfField();
    REQUIRE(camera->data()->dofMaxBlurPx == 0.f);
}
