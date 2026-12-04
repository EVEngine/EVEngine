#pragma once
#include "common/Export.h"

#include "common/Result.h"
#include "graphics/fog/BeerLightCache.h"
#include "graphics/fog/FogDensityField.h"
#include "graphics/fog/FogProfile.h"
#include "graphics/fog/FogTypes.h"

// Incomplete glm types are enough for const-reference parameters.
#include <glm/fwd.hpp>
#include <vector>

namespace eve::graphics {
class AtmosphereVolume;
}

namespace eve::graphics::fog {

/**
 * @brief Maps world-space density into a camera froxel volume and integrates it.
 *
 * Occupancy skipping follows the active FogQualityBudget.
 */
class EVENGINE_API_WORLD FogFroxelBridge {
public:
    /**
     * @brief Inject density-field media into an AtmosphereVolume froxel grid.
     * @param invViewProj Inverse view-projection used to reconstruct froxel centers.
     * @param occupancySkip Skip empty froxels when the quality budget allows it.
     * @return Number of froxels that received non-zero media.
     */
    [[nodiscard]] Result<int> inject(AtmosphereVolume& volume, const FogDensityField& field,
                                     const FogProfile& profile, const glm::mat4& invViewProj,
                                     bool occupancySkip);

private:
    friend class FogSystem;

    struct Column {
        glm::vec3 nearPoint;
        glm::vec3 farPoint;
    };
    using Projection = std::vector<Column>;

    static bool validDepthRange(float nearDistance, float farDistance) noexcept;

    /** @brief Prepare finite ray endpoints before writing any froxel.
     * @cost One allocation and two unprojections per screen-space column.
     */
    [[nodiscard]] static Result<Projection> prepareProjection(int width, int height, const glm::mat4& invViewProj);
    static int populate(AtmosphereVolume& volume, const FogDensityField& field, const FogProfile& profile,
                        const Projection& projection, bool occupancySkip, const BeerLightCache* beerCache);
};

}  // namespace eve::graphics::fog
