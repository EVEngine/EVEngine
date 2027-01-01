#pragma once

#include <cmath>
#include <limits>

namespace eve::math::detail {

// Inputs come from float components or differences of float components.
// Their squares fit in double even when the corresponding float squares do not.
inline double vectorMagnitude(double x, double y, double z = 0.0) { return std::sqrt(x * x + y * y + z * z); }

inline float magnitudeAsFloat(double magnitude) {
    if (magnitude > std::numeric_limits<float>::max()) return std::numeric_limits<float>::infinity();
    return static_cast<float>(magnitude);
}

}  // namespace eve::math::detail
