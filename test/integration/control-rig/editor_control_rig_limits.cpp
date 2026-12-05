// clang-format off
/* eve-test-policy:
{
  "schema": "evengine.test-policy",
  "version": 1,
  "cases": {
    "module-composition": [
      "editor.controlRig.limits.sharedHistoryAndAtomicRejection",
      "editor.animationRetarget.previewRebuildAndBakeAreAtomic",
      "editor.controlRig.fullBodyRoundTripsUndoAndBake"
    ]
  },
  "module": "animation"
}
*/
// clang-format on

#include <cmath>
#include "animation/AnimClip.h"
#include "animation/AnimPose.h"
#include "animation/AnimSkeleton.h"
#include "animation/ControlRig.h"
#include "animation/editor/AnimationEditorModule.h"
#include "animation/editor/AnimationRetargetEditor.h"
#include "animation/editor/ControlRigEditor.h"
#include "common/Capability.h"
#include "common/EditorAutomation.h"
#include "common/Value.h"
#include "editor/Editor.h"
#include "zeroerr/assert.h"
#include "zeroerr/unittest.h"
TEST_CASE("editor.controlRig.limits.sharedHistoryAndAtomicRejection") {
    eve::editor::Editor                          host;
    eve::animation_editor::AnimationEditorModule module;
    eve::animation::AnimSkeleton                 skeleton;
    skeleton.addBone("root");
    eve::animation_editor::ControlRigEditor rig("rig");
    REQUIRE(rig.initialize(skeleton).ok());
    REQUIRE(rig.moveControl(0, 3, 0, 0, false).ok());
    REQUIRE(rig.enableAutomation().ok());
    auto snapshot = rig.snapshot();
    REQUIRE(snapshot.ok());
    auto d = eve::animation::decodeControlRig(snapshot.value());
    REQUIRE(d.ok());
    d.value().controls[0].limits.translation[0] = {eve::animation::RigAxisMode::Limited, -1, 1};
    auto encoded                                = eve::animation::encodeControlRig(d.value());
    REQUIRE(encoded.ok());
    auto json = encoded.value().toJson();
    REQUIRE(json.ok());
    auto* api = eve::cap::query<eve::IEditorAutomation>();
    REQUIRE(api != nullptr);
    auto result = api->invoke(
        "execute", "{\"target\":\"rig\",\"command\":\"animation.rig.replace.v1\",\"payload\":" + json.value() + "}");
    CHECK(result.find("applied") != std::string::npos);
    auto local = rig.controlLocal(0);
    REQUIRE(local.ok());
    CHECK(local.value().px == 1);
    REQUIRE(rig.undo().ok());
    local = rig.controlLocal(0);
    REQUIRE(local.ok());
    CHECK(local.value().px == 3);
    CHECK(api->invoke("redo", R"({"target":"rig"})").find("applied") != std::string::npos);
    REQUIRE(rig.moveControl(0, -9, 0, 0, true).ok());
    local = rig.controlLocal(0);
    REQUIRE(local.ok());
    CHECK(local.value().px == -1);
    const auto revision = rig.revision();
    auto       invalid  = rig.snapshot();
    REQUIRE(invalid.ok());
    invalid.value().find("controls")->at(0).find("limits")->find("translation")->at(0).set("min", 2);
    CHECK(!rig.restore(invalid.value()).ok());
    CHECK(rig.revision() == revision);
    CHECK(api->invoke("undo", R"({"target":"rig"})").find("applied") != std::string::npos);
    local = rig.controlLocal(0);
    REQUIRE(local.ok());
    CHECK(local.value().px == 1);
}

TEST_CASE("editor.animationRetarget.previewRebuildAndBakeAreAtomic") {
    using namespace eve::animation;
    eve::animation_editor::AnimationRetargetEditor editor;
    AnimRetargetProfile                            profile;
    AnimRetargetChain                              chain{"srcRoot", "srcTip", "dstRoot", "dstTip"};
    chain.fkWeight = 0.f;
    REQUIRE(profile.addRetargetChain(chain).ok());
    {
        AnimSkeleton source, target;
        const int    root  = source.addBone("srcRoot");
        const int    joint = source.addBone("srcJoint", root);
        const int    tip   = source.addBone("srcTip", joint);
        source.setBindPosition(joint, 0.f, -1.f, 0.f);
        source.setBindPosition(tip, 0.f, -1.f, 0.f);
        const int targetRoot = target.addBone("dstRoot");
        const int targetMid  = target.addBone("dstJoint", targetRoot);
        const int targetTip  = target.addBone("dstTip", targetMid);
        target.setBindPosition(targetMid, 0.f, -.95f, 0.f);
        target.setBindPosition(targetTip, 0.f, -1.35f, 0.f);
        AnimClip clip("source");
        clip.setDuration(1.f);
        clip.setLoop(true);
        clip.addRotationKey(joint, 0.f, 0.f, 0.f, 0.f, 1.f);
        clip.addRotationKey(joint, 1.f, .70710678f, 0.f, 0.f, .70710678f);
        REQUIRE(editor.prepare(source, target, clip, profile).ok());
        AnimPose initialSource, initialTarget;
        REQUIRE(editor.sampleComparison(0., initialSource, initialTarget).ok());
        CHECK(initialSource.matchesSkeleton(source));
        CHECK(initialTarget.matchesSkeleton(target));
    }
    AnimPose sourcePose, targetPose;
    REQUIRE(editor.sampleComparison(1., sourcePose, targetPose).ok());
    CHECK(std::abs(sourcePose.world(2).pz + 1.f) < .002f);
    CHECK(std::abs(targetPose.world(2).pz + 1.15f) < .01f);

    chain.strideScale = .5f;
    REQUIRE(profile.addRetargetChain(chain).ok());
    REQUIRE(editor.setProfile(profile).ok());
    auto reports = editor.reports();
    REQUIRE(reports.ok());
    REQUIRE_EQ(reports.value().size(), 1u);
    CHECK(reports.value()[0].rmsAfter < reports.value()[0].rmsBefore * .1);
    REQUIRE(editor.sampleComparison(1., sourcePose, targetPose).ok());
    const float before = targetPose.world(2).pz;
    CHECK(std::abs(before + .575f) < .01f);

    auto invalid    = profile;
    chain.sourceTip = "missing";
    REQUIRE(invalid.addRetargetChain(chain).ok());
    CHECK(!editor.setProfile(invalid).ok());
    REQUIRE(editor.sampleComparison(1., sourcePose, targetPose).ok());
    CHECK_EQ(targetPose.world(2).pz, before);
    CHECK(!editor.sampleComparison(0., sourcePose, sourcePose).ok());
    AnimClip baked("old");
    REQUIRE(editor.bakeInto(baked).ok());
    CHECK_EQ(baked.getName(), "source_retargeted");
    CHECK(baked.getRotationKeyCount(2) > 0);
}

TEST_CASE("editor.controlRig.fullBodyRoundTripsUndoAndBake") {
    using namespace eve::animation;
    AnimSkeleton skeleton;
    const int    root = skeleton.addBone("root");
    const int    mid  = skeleton.addBone("mid", root);
    const int    tip  = skeleton.addBone("tip", mid);
    skeleton.setBindPosition(tip, 1.f, 0.f, 0.f);
    eve::animation_editor::ControlRigEditor editor("full-body");
    REQUIRE(editor.initialize(skeleton).ok());

    RigDefinition definition;
    RigControl    goal;
    goal.id         = "hand";
    goal.initial.py = 1.f;
    definition.controls.push_back(goal);
    RigNode node;
    node.id        = "reach";
    node.operation = RigOperation::FullBodyIK;
    node.bone      = "root";
    node.contacts.push_back({"tip", "hand", 1.f});
    auto& fullBody      = node.fullBody.emplace();
    fullBody.iterations = 40;
    RigFullBodyJoint joint;
    joint.bone           = "mid";
    joint.limits[0].mode = RigAxisMode::Locked;
    fullBody.joints.push_back(joint);
    definition.nodes.push_back(node);
    REQUIRE(editor.replace(definition).ok());

    AnimPose solved;
    REQUIRE(editor.copyPose(solved).ok());
    solved.computeWorld(&skeleton);
    CHECK(solved.world(tip).py > .99f);
    auto saved = editor.snapshot();
    REQUIRE(saved.ok());
    REQUIRE(editor.undo().ok());
    REQUIRE(editor.copyPose(solved).ok());
    solved.computeWorld(&skeleton);
    CHECK(std::abs(solved.world(tip).px - 1.f) < .001f);

    REQUIRE(editor.restore(saved.value()).ok());
    auto report = editor.solveDiagnostics();
    REQUIRE(report.ok());
    REQUIRE_EQ(report.value().arraySize(), 1u);
    AnimClip baked("old");
    REQUIRE(editor.bakeInto(baked, 30.).ok());
    baked.sampleTimeline(1.f, solved, skeleton);
    solved.computeWorld(&skeleton);
    CHECK(solved.world(tip).py > .99f);
}
