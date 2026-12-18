#include <cstdint>
#include <functional>
#include <simplesquirrel/simplesquirrel.hpp>
#include <string>

#include "animation/AnimClip.h"
#include "animation/AnimGraph.h"
#include "animation/AnimLayerMixer.h"
#include "animation/AnimPlayer.h"
#include "animation/AnimStateMachine.h"
#include "animation/AnimationBindings.h"
#include "animation/MotionMatcher.h"
#include "animation/RootMotionPolicy.h"
#include "common/SquirrelBinding.h"
#include "common/SquirrelOwnership.h"

namespace eve::animation {
namespace {

template <typename Source, typename... Others>
IAnimPoseSource* scriptPoseSource(const ssq::Object& object) {
    if (object.getType() != ssq::Type::INSTANCE) return nullptr;
    if (object.getTypeTag() == script::detail::squirrelTypeHash<Source*>()) return object.to<Source*>();
    if constexpr (sizeof...(Others) != 0) return scriptPoseSource<Others...>(object);
    return nullptr;
}

std::string formatLockAxes(RootMotionLockAxes mask) {
    const auto bits = static_cast<std::uint8_t>(mask);
    if (bits == 0) return "none";
    if (bits == static_cast<std::uint8_t>(RootMotionLockAxes::All)) return "xyz";
    if (bits == static_cast<std::uint8_t>(RootMotionLockAxes::HorizontalXZ)) return "xz";
    if (bits == static_cast<std::uint8_t>(RootMotionLockAxes::VerticalY)) return "y";
    if (bits == static_cast<std::uint8_t>(RootMotionLockAxes::X)) return "x";
    if (bits == static_cast<std::uint8_t>(RootMotionLockAxes::Z)) return "z";
    if (bits == static_cast<std::uint8_t>(RootMotionLockAxes::X | RootMotionLockAxes::Y)) return "xy";
    if (bits == static_cast<std::uint8_t>(RootMotionLockAxes::Y | RootMotionLockAxes::Z)) return "yz";
    return "xyz";
}

std::string formatApplySpace(RootMotionApplySpace space) {
    return space == RootMotionApplySpace::CharacterFacing ? "characterFacing" : "boneLocal";
}

ssq::Table applyPolicy(HSQUIRRELVM vm, AnimPlayer* self, const RootMotionPolicy& policy) {
    return script::projectResult(vm, self->setRootMotionPolicy(policy));
}

}  // namespace

void exposeAnimPlayerBindings(ssq::Table& table) {
    auto player = table.addClass<AnimPlayer>(
        "AnimPlayer", std::function<AnimPlayer*()>([]() -> AnimPlayer* { return nullptr; }), true);
    player.addFunc("play", &AnimPlayer::play);
    player.addFunc("crossFade", &AnimPlayer::crossFade);
    player.addFunc("stop", &AnimPlayer::stop);
    player.addFunc("pause", &AnimPlayer::pause);
    player.addFunc("resume", &AnimPlayer::resume);
    player.addFunc("setSpeed", &AnimPlayer::setSpeed);
    // The Squirrel adapter accepts potentially-throwing member pointer types.
    // This standard conversion preserves the native noexcept contract.
    player.addFunc("getSpeed", static_cast<float (AnimPlayer::*)() const>(&AnimPlayer::getSpeed));
    player.addFunc("setTime", &AnimPlayer::setTime);
    player.addFunc("getTime", static_cast<float (AnimPlayer::*)() const>(&AnimPlayer::getTime));
    player.addFunc("setLoop", static_cast<void (AnimPlayer::*)(bool)>(&AnimPlayer::setLoop));
    player.addFunc("getLoop", &AnimPlayer::getLoop);
    player.addFunc("isPlaying", static_cast<bool (AnimPlayer::*)() const>(&AnimPlayer::isPlaying));
    player.addFunc("isPaused", static_cast<bool (AnimPlayer::*)() const>(&AnimPlayer::isPaused));
    player.addFunc("getPose", &AnimPlayer::getPose);
    player.addFunc("getClip", &AnimPlayer::getClip);
    player.addFunc("setRootMotionBone", &AnimPlayer::setRootMotionBone);
    player.addFunc("getRootMotionBone", &AnimPlayer::getRootMotionBone);
    player.addFunc("setRootMotionLockAxes", [vm = table.getHandle()](AnimPlayer* self, const std::string& axes) {
        auto parsed = parseRootMotionLockAxes(axes);
        if (!parsed) return script::projectStatusResult(vm, parsed.status());
        RootMotionPolicy policy = self->getRootMotionPolicy();
        policy.lockAxes         = parsed.value();
        return applyPolicy(vm, self, policy);
    });
    player.addFunc("setRootMotionApplySpace", [vm = table.getHandle()](AnimPlayer* self, const std::string& space) {
        auto parsed = parseRootMotionApplySpace(space);
        if (!parsed) return script::projectStatusResult(vm, parsed.status());
        RootMotionPolicy policy = self->getRootMotionPolicy();
        policy.applySpace       = parsed.value();
        return applyPolicy(vm, self, policy);
    });
    player.addFunc("setBakeRootTranslationIntoPose", [vm = table.getHandle()](AnimPlayer* self, bool enabled) {
        RootMotionPolicy policy        = self->getRootMotionPolicy();
        policy.bakeTranslationIntoPose = enabled;
        return applyPolicy(vm, self, policy);
    });
    player.addFunc("setBakeRootRotationIntoPose", [vm = table.getHandle()](AnimPlayer* self, bool enabled) {
        RootMotionPolicy policy     = self->getRootMotionPolicy();
        policy.bakeRotationIntoPose = enabled;
        return applyPolicy(vm, self, policy);
    });
    player.addFunc("setRootMotionLockRotation", [vm = table.getHandle()](AnimPlayer* self, bool enabled) {
        RootMotionPolicy policy = self->getRootMotionPolicy();
        policy.lockRotation     = enabled;
        return applyPolicy(vm, self, policy);
    });
    player.addFunc("getRootMotionPolicy", [vm = table.getHandle()](AnimPlayer* self) {
        const RootMotionPolicy policy = self->getRootMotionPolicy();
        ssq::Table             tableOut(vm);
        tableOut.set("lockAxes", formatLockAxes(policy.lockAxes));
        tableOut.set("applySpace", formatApplySpace(policy.applySpace));
        tableOut.set("bakeTranslationIntoPose", policy.bakeTranslationIntoPose);
        tableOut.set("bakeRotationIntoPose", policy.bakeRotationIntoPose);
        tableOut.set("lockRotation", policy.lockRotation);
        tableOut.set("characterYaw", policy.characterYaw);
        return tableOut;
    });
    player.addFunc("setRootMotionCharacterYaw", [vm = table.getHandle()](AnimPlayer* self, float yaw) {
        return script::projectResult(vm, self->setRootMotionCharacterYaw(yaw));
    });
    player.addFunc("getRootMotionX", &AnimPlayer::getRootMotionX);
    player.addFunc("getRootMotionY", &AnimPlayer::getRootMotionY);
    player.addFunc("getRootMotionZ", &AnimPlayer::getRootMotionZ);
    player.addFunc("getRootMotionRotationX", &AnimPlayer::getRootMotionRotationX);
    player.addFunc("getRootMotionRotationY", &AnimPlayer::getRootMotionRotationY);
    player.addFunc("getRootMotionRotationZ", &AnimPlayer::getRootMotionRotationZ);
    player.addFunc("getRootMotionRotationW", &AnimPlayer::getRootMotionRotationW);
    player.addFunc("consumeEvent", &AnimPlayer::consumeEvent);
    player.addFunc("setUpdateRate", &AnimPlayer::setUpdateRate);
    player.addFunc("getUpdateRate", &AnimPlayer::getUpdateRate);
    player.addFunc("update", &AnimPlayer::update);

    player.addFunc("getEventCount", &AnimPlayer::getEventCount);
    player.addFunc("getEventName", &AnimPlayer::getEventName);
    player.addFunc("getEventPayload", &AnimPlayer::getEventPayload);
    player.addFunc("clearEvents", &AnimPlayer::clearEvents);
}

void exposeAnimLayerMixerBindings(ssq::Table& table) {
    auto mask = table.addClass<AnimBoneMask>(
        "AnimBoneMask", std::function<AnimBoneMask*()>([]() -> AnimBoneMask* { return nullptr; }), true);
    mask.addFunc("setAll", &AnimBoneMask::setAll);
    mask.addFunc("setBoneWeight", &AnimBoneMask::setBoneWeight);
    mask.addFunc("setBoneWeightByName", &AnimBoneMask::setBoneWeightByName);
    mask.addFunc("setBoneAndChildren", &AnimBoneMask::setBoneAndChildren);
    mask.addFunc("getBoneWeight", &AnimBoneMask::getBoneWeight);
    mask.addFunc("getBoneCount", &AnimBoneMask::getBoneCount);

    auto mixer = table.addClass<AnimLayerMixer>(
        "AnimLayerMixer", std::function<AnimLayerMixer*()>([]() -> AnimLayerMixer* { return nullptr; }), true);
    const auto mixerVm = table.getHandle();
    mixer.addFunc("setBaseSource", [mixerVm](AnimLayerMixer* self, const ssq::Object& source) {
        auto* poseSource =
            scriptPoseSource<AnimPlayer, AnimGraph, AnimStateMachine, MotionMatcher, AnimLayerMixer>(source);
        if (!poseSource && !source.isNull())
            return script::projectResult(
                mixerVm, Result<void>::failure(
                             Diagnostic::error(DiagnosticCode::InvalidArgument, "expected an animation pose source")));
        return script::projectResult(mixerVm, self->setBaseSource(poseSource));
    });
    mixer.addFunc("addPoseLayer", [mixerVm](AnimLayerMixer* self, const std::string& name, const ssq::Object& source,
                                            const ssq::Object& maskObject, const std::string& mode) {
        AnimBoneMask* mask = nullptr;
        if (!maskObject.isNull()) {
            if (maskObject.getType() != ssq::Type::INSTANCE ||
                maskObject.getTypeTag() != script::detail::squirrelTypeHash<AnimBoneMask*>())
                return script::projectResult(
                    mixerVm, Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                                     "expected an animation bone mask")));
            mask = maskObject.to<AnimBoneMask*>();
        }
        auto* poseSource =
            scriptPoseSource<AnimPlayer, AnimGraph, AnimStateMachine, MotionMatcher, AnimLayerMixer>(source);
        return script::projectResult(mixerVm, self->addPoseLayer(name, poseSource, mask, mode),
                                     [](int index) { return Value(index); });
    });
    mixer.addFunc("getRootMotionDelta", [mixerVm](AnimLayerMixer* self) {
        const auto delta = self->getRootMotionDelta();
        ssq::Table result(mixerVm);
        result.set("px", delta.px);
        result.set("py", delta.py);
        result.set("pz", delta.pz);
        result.set("qx", delta.qx);
        result.set("qy", delta.qy);
        result.set("qz", delta.qz);
        result.set("qw", delta.qw);
        return result;
    });
    mixer.addFunc("setBasePlayer", &AnimLayerMixer::setBasePlayer);
    mixer.addFunc("setBaseGraph", &AnimLayerMixer::setBaseGraph);
    mixer.addFunc("setBaseStateMachine", &AnimLayerMixer::setBaseStateMachine);
    mixer.addFunc("getBasePlayer", &AnimLayerMixer::getBasePlayer);
    mixer.addFunc("addLayer", &AnimLayerMixer::addLayer);
    mixer.addFunc("addGraphLayer", &AnimLayerMixer::addGraphLayer);
    mixer.addFunc("addStateMachineLayer", &AnimLayerMixer::addStateMachineLayer);
    mixer.addFunc("removeLayer", &AnimLayerMixer::removeLayer);
    mixer.addFunc("setLayerWeight", &AnimLayerMixer::setLayerWeight);
    mixer.addFunc("setLayerEnabled", &AnimLayerMixer::setLayerEnabled);
    mixer.addFunc("setLayerAdditiveReference", &AnimLayerMixer::setLayerAdditiveReferenceCompat);
    mixer.addFunc("getLayerCount", &AnimLayerMixer::getLayerCount);
    mixer.addFunc("getLayerName", &AnimLayerMixer::getLayerName);
    mixer.addFunc("getLayerWeight", &AnimLayerMixer::getLayerWeight);
    mixer.addFunc("getLayerEnabled", &AnimLayerMixer::getLayerEnabled);
    mixer.addFunc("getLayerMode", &AnimLayerMixer::getLayerMode);
    mixer.addFunc("getLayerAdditiveReference", &AnimLayerMixer::getLayerAdditiveReference);
    mixer.addFunc("advance", [mixerVm](AnimLayerMixer* self, SQInteger tick, float seconds) {
        if (tick < 0)
            return script::projectResult(
                mixerVm, Result<void>::failure(
                             Diagnostic::error(DiagnosticCode::InvalidArgument, "animation tick must be nonnegative")));
        auto delta = Duration::fromSeconds(seconds);
        if (!delta) return script::projectResult(mixerVm, Result<void>::failure(delta.status()));
        return script::projectResult(
            mixerVm, self->advance({SimulationTick(static_cast<std::uint64_t>(tick)), std::move(delta).takeValue()}));
    });
    mixer.addFunc("update", &AnimLayerMixer::update);
    mixer.addFunc("getPose", &AnimLayerMixer::getPose);
    mixer.addFunc("getEventCount", &AnimLayerMixer::getEventCount);
    mixer.addFunc("getEventLayer", &AnimLayerMixer::getEventLayer);
    mixer.addFunc("getEventName", &AnimLayerMixer::getEventName);
    mixer.addFunc("getEventPayload", &AnimLayerMixer::getEventPayload);
    mixer.addFunc("clearEvents", &AnimLayerMixer::clearEvents);
}
}  // namespace eve::animation
