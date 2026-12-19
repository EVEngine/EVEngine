#pragma once

#include <cmath>

namespace eve::sensing::detail {

// Callers pass differences of finite float coordinates, formed in double before subtraction.
inline bool isWithinRadius(double dx, double dy, double dz, double radius) noexcept {
    return dx * dx + dy * dy + dz * dz <= radius * radius;
}

// Direction and cone limits have already been validated at the public boundary.
inline bool isInsideCone2D(double dx, double dy, double dirX, double dirY, double halfAngle, double range) noexcept {
    if (!isWithinRadius(dx, dy, 0.0, range)) return false;
    if (dx == 0.0 && dy == 0.0) return true;
    const double dot   = dx * dirX + dy * dirY;
    const double cross = dx * dirY - dy * dirX;
    return std::atan2(std::abs(cross), dot) <= halfAngle;
}

}  // namespace eve::sensing::detail
