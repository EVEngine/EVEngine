#pragma once
#include <cstdint>
#include <glm/vec3.hpp>
#include <map>
#include <string>
#include "common/Export.h"
#include "common/Result.h"
namespace eve::graphics {
class VegetationRuntime;
struct VegetationMask;
}  // namespace eve::graphics
namespace eve::asset_graphics {
struct LoadedVegetationScene;
/** @brief Project an imported TVE manager into a configured scene interaction runtime.
 * Scene/masks are borrowed only during this synchronous graphics-thread call; no links or callbacks survive.
 * All nine native layers are built before atomic field replacement; failure keeps the old field and responses.
 * Geometry must equal runtime.configure. Call after manager or live-Element edits, not every simulation frame.
 * Use the runtime field/surface for subsequent CPU/GPU deformation, without applying the old manager a second time.
 * @return Validation/composition/allocation failure or success.
 * @cost Bake four channels times nine layers at the configured resolution; amortize over manager revisions.
 */
[[nodiscard]] EVENGINE_API_WORLD Result<void> syncVegetationInteractions(
    graphics::VegetationRuntime& runtime, const LoadedVegetationScene& scene,
    const std::map<std::string, graphics::VegetationMask>& masks, glm::vec3 center, glm::vec3 extent, uint32_t width,
    uint32_t height);
}  // namespace eve::asset_graphics
