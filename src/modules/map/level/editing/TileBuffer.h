#pragma once
#include "common/Export.h"


#include <cstdint>
#include <vector>

namespace eve::level_editing {

/** @brief Independent GID grid for map brushes (no hard dependency on map.TileLayer). */
class EVENGINE_API_DOMAINS TileBuffer {
public:
    /**
     * @brief Allocate an empty GID grid.
     * @param width Positive number of columns.
     * @param height Positive number of rows.
     * @throws eve::Exception for invalid dimensions or a cell count outside the supported index range.
     * @cost Allocates and initializes one value per cell.
     */
    TileBuffer(int width, int height);

    /** @brief Returns the width. */
    int getWidth() const { return width_; }
    /** @brief Returns the height. */
    int getHeight() const { return height_; }

    /**
     * @brief Resize the grid, retaining the intersection with its previous dimensions.
     * @param width Positive number of columns.
     * @param height Positive number of rows.
     * @throws eve::Exception for invalid dimensions or a cell count outside the supported index range.
     * @cost Allocates a replacement grid and copies the overlap when dimensions change.
     */
    void resize(int width, int height);
    /** @brief Clears . */
    void clear();
    /** @brief Fill. */
    void fill(int gid);

    /** @brief Sets the gid. */
    void setGid(int x, int y, int gid);
    /** @brief Returns the gid. */
    int  getGid(int x, int y) const;

    /** @brief Return whether a cell belongs to this buffer. */
    bool containsCell(int x, int y) const;

private:
    friend class LevelDocument;
    [[nodiscard]] TileBuffer resizedCopy(int width, int height) const;
    int index(int x, int y) const { return y * width_ + x; }

    int              width_  = 0;
    int              height_ = 0;
    std::vector<int> gids_;
};

}  // namespace eve::level_editing
