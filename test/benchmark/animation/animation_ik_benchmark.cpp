// clang-format off
/* eve-test-policy:
{
  "schema": "evengine.test-policy",
  "version": 1,
  "role": "tests",
  "default": "performance",
  "module": "animation"
}
*/
// clang-format on

#include "animation/AnimPose.h"
#include "animation/AnimSkeleton.h"
#include "animation/ControlRig.h"
#include "zeroerr/unittest.h"

#include <chrono>
#include <iostream>

using namespace eve::animation;

TEST_CASE("animation.rig.benchSingleAndCrowdIK") {
    AnimSkeleton  skeleton;
    const int     pelvis = skeleton.addBone("pelvis");
    RigDefinition rig;
    RigNode       mover;
    mover.id        = "balance";
    mover.bone      = "pelvis";
    mover.operation = RigOperation::BodyMover;
    rig.nodes.push_back(mover);
    for (int i = 0; i < 3; ++i) {
        const std::string suffix = std::to_string(i);
        const std::string root = "root" + suffix, middle = "middle" + suffix, tip = "tip" + suffix;
        const int         rootIndex   = skeleton.addBone(root, pelvis);
        const int         middleIndex = skeleton.addBone(middle, rootIndex);
        int               parent      = middleIndex;
        skeleton.setBindPosition(rootIndex, float(i) - 1.f, 0.f, 0.f);
        skeleton.setBindPosition(middleIndex, 0.f, -1.f, 0.f);
        if (i == 2) {
            parent = skeleton.addBone("handLink", middleIndex);
            skeleton.setBindPosition(parent, 0.f, -1.f, 0.f);
        }
        skeleton.setBindPosition(skeleton.addBone(tip, parent), 0.f, -1.f, 0.f);
        RigControl target;
        target.id         = "target" + suffix;
        target.initial.px = float(i) - 1.f;
        target.initial.py = -2.1f + .2f * float(i);
        target.initial.pz = .2f * float(i);
        rig.controls.push_back(target);
        if (i < 2) rig.nodes.front().contacts.push_back({tip, target.id, 1.f});
        RigNode limb;
        limb.id        = "limb" + suffix;
        limb.control   = target.id;
        limb.bone      = root;
        limb.middle    = middle;
        limb.tip       = tip;
        limb.operation = i < 2 ? RigOperation::TwoBoneIK : RigOperation::Fabrik;
        limb.after     = {mover.id};
        rig.nodes.push_back(limb);
    }
    AnimPose input;
    skeleton.applyBindPose(&input);
    constexpr int warmupFrames = 60, frames = 300;
    for (int count : {1, 64}) {
        std::vector<std::unique_ptr<ControlRig>> rigs;
        std::vector<AnimPose>                    outputs(static_cast<size_t>(count));
        for (int index = 0; index < count; ++index) {
            auto compiled = ControlRig::compile(rig, skeleton);
            REQUIRE(compiled.ok());
            rigs.push_back(std::move(compiled).takeValue());
        }
        const auto frame = [&](int tick) {
            for (int actor = 0; actor < count; ++actor) {
                auto result = rigs[actor]->evaluate(tick / 60., input, outputs[actor]);
                REQUIRE(result.ok());
            }
        };
        for (int tick = 0; tick < warmupFrames; ++tick) frame(tick);
        const auto start = std::chrono::steady_clock::now();
        for (int tick = 0; tick < frames; ++tick) frame(tick);
        const double elapsed =
            std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count();
        std::cout << "[ik-bench] actors=" << count << " frames=" << frames << " per_frame_us=" << elapsed / frames
                  << " per_actor_us=" << elapsed / frames / count << '\n';
    }
}
