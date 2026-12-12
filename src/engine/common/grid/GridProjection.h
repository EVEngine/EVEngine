#pragma once
#include "common/Export.h"

/**
 * @file GridProjection.h
 * @brief Pure cell/world projection helpers for GridConfig.
 */

#include "common/grid/GridConfig.h"

namespace eve::grid {

/** @brief Point in the configured XY or XZ plane. */
struct PlanarPoint {
    float x;
    float y;
};

/** @brief Integer coordinates on the grid. */
struct CellCoord {
    int x;
    int y;
};

/**
 * @brief Maps a cell to planar coordinates (px, py).
 * On XY plane these are world (x, y); on XZ plane they are world (x, z).
 */
[[nodiscard]] EVENGINE_API_FOUNDATION PlanarPoint cellToWorld(const GridConfig &cfg, int cx, int cy);

/**
 * @brief 2D sort key (cell foot Y), matching map::tileToDepthY semantics.
 * Unused on the XZ plane.
 */
[[nodiscard]] EVENGINE_API_FOUNDATION float cellToDepthY(const GridConfig &cfg, int cx, int cy);

/**
 * @brief Maps planar coordinates to the nearest cell.
 * Staggered/hex layouts use a bounded nearest-neighbor search; mapW/mapH
 * bound the search range (Tiled-compatible pick semantics).
 * @cost Linear in map area for staggered and hex layouts, constant otherwise.
 */
[[nodiscard]] EVENGINE_API_FOUNDATION CellCoord worldToCell(const GridConfig &cfg, float px, float py, int mapW = 1,
                                                            int mapH = 1);

}  // namespace eve::grid
