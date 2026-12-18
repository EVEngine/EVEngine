#pragma once

#include <cstddef>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include "animation/AnimSkeleton.h"
#include "common/Export.h"
#include "common/Result.h"

namespace eve::animation {
class AnimClip;
/** @brief Atomically replace a clip from EVAC v1 tracks or EVANIM v1 cooked clip bytes.
 * @param destination Borrowed existing clip; unchanged on rejection, owns decoded tracks on success.
 * @param bytes Borrowed complete encoded bytes, valid for this synchronous call only; never retained.
 * @param skeleton Borrowed bone-name mapping, valid for this call; never retained.
 * @return Applied or a diagnostic for invalid version, bounds, names, times, or values.
 * @thread Owner animation thread, outside sampling; no callbacks or reentrancy.
 * @details Unknown versions/flags/trailing bytes are rejected. No implicit migration. Float32 tracks
 * retain source sampling precision; the offline encoder only removes exactly constant keys.
 */
[[nodiscard]] EVENGINE_API_WORLD eve::Result<void> loadAnimationTracks(AnimClip&                  destination,
                                                                       std::span<const std::byte> bytes,
                                                                       const AnimSkeleton&        skeleton);

/**
 * @brief Decode an owning skeleton from an admitted eve.skeleton/1 bulk payload.
 * @param bytes Borrowed immutable EVSKEL v1 bytes for this synchronous call.
 * @thread Reentrant. No references to the input are retained.
 * @cost Linear in encoded bone data plus name validation.
 */
[[nodiscard]] EVENGINE_API_WORLD Result<std::unique_ptr<AnimSkeleton>> decodeCookedSkeleton(
    std::span<const std::byte> bytes);

/**
 * @brief Atomically load an eve.animation-clip/1 EVANIM bulk payload.
 * @param destination Borrowed clip, updated only on complete success.
 * @param bytes Borrowed bytes for this synchronous call.
 * @param skeleton Borrowed skeleton resolved from the clip's declared dependency. Track IDs are bone indices.
 * @param name Owning clip name from the asset definition.
 * @thread Owner animation thread, outside sampling.
 * @cost Linear in decoded track and marker data.
 */
[[nodiscard]] EVENGINE_API_WORLD Result<void> loadCookedAnimationClip(AnimClip&                  destination,
                                                                      std::span<const std::byte> bytes,
                                                                      const AnimSkeleton& skeleton, std::string name);

/** @brief One synchronous borrowed batch input; destination and bytes must outlive the call. */
struct AnimationTrackInput {
    std::reference_wrapper<AnimClip> destination;
    std::span<const std::byte>       bytes;
};
/** @brief Decode independent clips in parallel, then publish all or none in input order.
 * @param inputs Borrowed unique destinations and immutable bytes, at most 64 clips and 256 MiB total.
 * @param skeleton Borrowed immutable skeleton, used only until all workers join.
 * @param workerCount Zero selects up to eight hardware threads; 1 forces serial; valid range 0..8.
 * @return Applied with actual worker count, or diagnostic leaving every destination unchanged.
 * @thread Synchronous owner-thread entry, outside sampling/mutation. Workers touch only private
 * candidates and immutable inputs. No VM, filesystem, callbacks, retained jobs, or reentrancy.
 * @details Uses the same version-1 codec and exact sampling as loadAnimationTracks.
 */
[[nodiscard]] EVENGINE_API_WORLD eve::Result<int> loadAnimationTrackBatch(std::span<const AnimationTrackInput> inputs,
                                                                          const AnimSkeleton&                  skeleton,
                                                                          int workerCount = 0);
}  // namespace eve::animation
