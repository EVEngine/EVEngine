#pragma once

#include "common/Export.h"

#include <cstdint>
#include <functional>
#include <vector>

namespace eve::building::placement_detail {

/**
 * @brief Enumerates local cells of a rotated footprint.
 * @param mask Row-major w*h occupancy (empty = solid rectangle).
 * @param steps Cardinal: 90° steps (0..3); hexMode: 60° steps (0..5).
 * Callback receives normalized local coords (bbox min corner at origin, anchor at origin cell).
 */
EVENGINE_API_WORLD void foreachRotatedFootprint(int w, int h, const std::vector<uint8_t> &mask, int steps, bool hexMode,
                                                const std::function<void(int lx, int ly)> &fn);

/** @brief Axis-aligned size of a footprint after rotation. */
EVENGINE_API_WORLD void rotatedFootprintSize(int w, int h, const std::vector<uint8_t> &mask, int steps, bool hexMode,
                                             int &outW, int &outH);

}  // namespace eve::building::placement_detail
