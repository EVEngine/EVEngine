#if defined(EVE_ANIMATION_EDITOR_RUNTIME)
#include "animation/editor/AnimationRetargetEditor.h"

#include "animation/AnimClip.h"
#include "animation/AnimPose.h"
#include "animation/AnimSkeleton.h"

#include <algorithm>
#include <cmath>
#include <exception>

namespace eve::animation_editor {
namespace {
template <class T>
Result<T> invalid(std::string message) {
    return Result<T>::failure(
        Diagnostic::error(DiagnosticCode::InvalidArgument, std::move(message), "animation.retargetEditor"));
}
}  // namespace

struct AnimationRetargetEditor::State {
    std::unique_ptr<animation::AnimSkeleton>        source, target;
    std::unique_ptr<animation::AnimClip>            clip, baked;
    std::vector<animation::AnimRetargetChainReport> reports;

    Result<void> rebuild(const animation::AnimRetargetProfile& profile) {
        try {
            auto                                 settings = profile;
            std::unique_ptr<animation::AnimClip> candidate(
                clip->retargetWithProfile(source.get(), target.get(), &settings));
            auto diagnostics = settings.getRetargetChainReports();
            baked            = std::move(candidate);
            reports          = std::move(diagnostics);
            return Result<void>::success();
        } catch (const std::exception& e) {
            return invalid<void>(e.what());
        }
    }
};

AnimationRetargetEditor::AnimationRetargetEditor()  = default;
AnimationRetargetEditor::~AnimationRetargetEditor() = default;

Result<void> AnimationRetargetEditor::prepare(const animation::AnimSkeleton& source,
                                              const animation::AnimSkeleton& target, const animation::AnimClip& clip,
                                              const animation::AnimRetargetProfile& profile) {
    if (source.getBoneCount() == 0 || target.getBoneCount() == 0)
        return invalid<void>("retarget preview requires two nonempty skeletons");
    auto state    = std::make_unique<State>();
    state->source = source.clone();
    state->target = target.clone();
    state->clip   = clip.clone();
    auto prepared = state->rebuild(profile);
    if (!prepared.ok()) return prepared;
    state_ = std::move(state);
    return Result<void>::success();
}

Result<void> AnimationRetargetEditor::setProfile(const animation::AnimRetargetProfile& profile) {
    if (!state_) return invalid<void>("prepare the retarget preview first");
    return state_->rebuild(profile);
}

Result<void> AnimationRetargetEditor::sampleComparison(double seconds, animation::AnimPose& source,
                                                       animation::AnimPose& target) const {
    if (!state_ || !std::isfinite(seconds) || &source == &target)
        return invalid<void>("invalid retarget preview time or output poses");
    const float time = float(std::clamp(seconds, 0., double(state_->clip->getDuration())));
    try {
        animation::AnimPose sourceCandidate, targetCandidate;
        state_->clip->sampleTimeline(time, sourceCandidate, *state_->source);
        state_->baked->sampleTimeline(time, targetCandidate, *state_->target);
        sourceCandidate.computeWorld(state_->source.get());
        targetCandidate.computeWorld(state_->target.get());
        source = std::move(sourceCandidate);
        target = std::move(targetCandidate);
        return Result<void>::success();
    } catch (const std::exception& e) {
        return invalid<void>(e.what());
    }
}

Result<void> AnimationRetargetEditor::bakeInto(animation::AnimClip& output) const {
    if (!state_) return invalid<void>("prepare the retarget preview first");
    auto copy = state_->baked->clone();
    output.adopt(*copy);
    return Result<void>::success();
}

Result<std::vector<animation::AnimRetargetChainReport>> AnimationRetargetEditor::reports() const {
    if (!state_) return invalid<std::vector<animation::AnimRetargetChainReport>>("prepare the retarget preview first");
    return Result<std::vector<animation::AnimRetargetChainReport>>::success(state_->reports);
}

}  // namespace eve::animation_editor
#endif
