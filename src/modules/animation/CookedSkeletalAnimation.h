#pragma once

#include <optional>

#include "animation/AnimClip.h"
#include "animation/AnimSkeleton.h"
#include "animation/AnimSkin.h"
#include "asset/CanonicalMesh.h"
#include "asset/EvpackResourceReader.h"

namespace eve::animation {

/** @brief Owning runtime objects decoded from one canonical animation and its dependencies. */
struct CookedSkeletalAnimation {
    std::unique_ptr<AnimSkeleton>           skeleton;
    std::unique_ptr<AnimClip>               clip;
    std::unique_ptr<AnimSkin>               skin;
    std::optional<asset::CanonicalMeshData> mesh;
};

/**
 * @brief Resolve and decode an eve.animation-clip/1 and, when requested, a matching eve.skin/1.
 * @param reader Borrowed immutable package reader for the duration of this call.
 * @param clip Clip identity in the package.
 * @param skin Optional skin identity. The skin must declare the same skeleton as the clip.
 * @param capabilities Variant selection for the runtime.
 * @return Fully owned playback data or a diagnostic. No graphics objects are allocated.
 * @details Skin uses the engine's four strongest influences per vertex and renormalizes them.
 * @thread Animation owner thread, outside sampling or asset reload. No callbacks.
 * @cost Decodes and validates the complete skeleton, clip and optional mesh once per load.
 */
[[nodiscard]] EVENGINE_API_WORLD Result<CookedSkeletalAnimation> loadCookedSkeletalAnimation(
    const asset::EvpackResourceReader& reader, const AssetRef& clip, const std::optional<AssetRef>& skin,
    const asset::EvpackCapabilities& capabilities);

}  // namespace eve::animation
