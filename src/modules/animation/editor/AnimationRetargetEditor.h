#pragma once

#include "common/Export.h"
#include "common/Result.h"

#include <memory>
#include <vector>

namespace eve::animation {
class AnimClip;
class AnimPose;
class AnimRetargetProfile;
class AnimSkeleton;
struct AnimRetargetChainReport;
}  // namespace eve::animation

namespace eve::animation_editor {

/** @brief Synchronous comparison workspace for the source animation and a retargeted candidate.
 * @ownership Owns independent snapshots. Call arguments are borrowed only for the duration of each call.
 * @thread Owner thread only. No callbacks.
 */
class EVENGINE_API_EDITORS AnimationRetargetEditor {
public:
    AnimationRetargetEditor();
    ~AnimationRetargetEditor();
    AnimationRetargetEditor(const AnimationRetargetEditor&)            = delete;
    AnimationRetargetEditor& operator=(const AnimationRetargetEditor&) = delete;

    /** @brief Copy the inputs and prepare the first candidate. Failure preserves the previous comparison.
     * @cost Copies the clip and both skeletons, then bakes the target clip.
     */
    [[nodiscard]] Result<void> prepare(const animation::AnimSkeleton& source, const animation::AnimSkeleton& target,
                                       const animation::AnimClip& clip, const animation::AnimRetargetProfile& profile);
    /** @brief Rebuild the preview using the retained input snapshots and a new profile.
     * @cost Bakes a new target clip; intended for explicit configuration edits.
     */
    [[nodiscard]] Result<void> setProfile(const animation::AnimRetargetProfile& profile);
    /** @brief Sample both poses at the same timeline time. Output poses must be distinct. */
    [[nodiscard]] Result<void> sampleComparison(double seconds, animation::AnimPose& source,
                                                animation::AnimPose& target) const;
    /** @brief Copy the last successful candidate into an independently editable clip.
     * @cost Copies all candidate tracks before publishing.
     */
    [[nodiscard]] Result<void> bakeInto(animation::AnimClip& output) const;
    /** @brief Return owned, per-chain contact statistics for the current candidate.
     * @cost Proportional to the number of reported chains and their name lengths.
     */
    [[nodiscard]] Result<std::vector<animation::AnimRetargetChainReport>> reports() const;

private:
    struct State;
    std::unique_ptr<State> state_;
};

}  // namespace eve::animation_editor
