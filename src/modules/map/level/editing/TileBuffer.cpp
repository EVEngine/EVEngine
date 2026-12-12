#include "map/level/editing/TileBuffer.h"

#include "common/Exception.h"

#include <algorithm>
#include <cstddef>
#include <limits>

namespace eve::level_editing {

TileBuffer::TileBuffer(int width, int height) : width_(width), height_(height) {
    if (width <= 0 || height <= 0) throw Exception("TileBuffer: width/height must be > 0");
    const auto columns  = static_cast<std::size_t>(width);
    const auto rows     = static_cast<std::size_t>(height);
    const auto maxCells = std::min(gids_.max_size(), static_cast<std::size_t>(std::numeric_limits<int>::max()));
    if (rows > maxCells / columns) throw Exception("TileBuffer: cell count exceeds the supported index range");
    gids_.resize(columns * rows);
}

void TileBuffer::resize(int width, int height) {
    if (width == width_ && height == height_) return;
    *this = resizedCopy(width, height);
}

TileBuffer TileBuffer::resizedCopy(int width, int height) const {
    TileBuffer next(width, height);
    const int  copyW = std::min(width, width_);
    const int  copyH = std::min(height, height_);
    for (int y = 0; y < copyH; ++y)
        std::copy_n(gids_.begin() + index(0, y), copyW, next.gids_.begin() + next.index(0, y));
    return next;
}

void TileBuffer::clear() { std::fill(gids_.begin(), gids_.end(), 0); }

void TileBuffer::fill(int gid) { std::fill(gids_.begin(), gids_.end(), gid); }

bool TileBuffer::containsCell(int x, int y) const { return x >= 0 && y >= 0 && x < width_ && y < height_; }

void TileBuffer::setGid(int x, int y, int gid) {
    if (!containsCell(x, y)) throw Exception("TileBuffer::setGid: out of bounds");
    gids_[static_cast<size_t>(index(x, y))] = gid;
}

int TileBuffer::getGid(int x, int y) const {
    if (!containsCell(x, y)) throw Exception("TileBuffer::getGid: out of bounds");
    return gids_[static_cast<size_t>(index(x, y))];
}

}  // namespace eve::level_editing
