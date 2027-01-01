#pragma once

#include <cmath>
#include <glm/glm.hpp>

namespace eve::graphics::detail {

/** @brief Return a unit light direction, using +Y for a degenerate direction. */
[[nodiscard]] inline glm::vec3 normalizedDirectionalLight(const glm::vec3& direction) {
    const float lengthSquared = glm::dot(direction, direction);
    if (lengthSquared < 1e-12f) return {0.f, 1.f, 0.f};
    return direction / std::sqrt(lengthSquared);
}

}  // namespace eve::graphics::detail
