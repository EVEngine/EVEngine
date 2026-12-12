#include "map/level/editing/Brush.h"

#include "common/Exception.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <queue>
#include <utility>

namespace eve::level_editing {
namespace {

using Wide = std::int64_t;
using Step = std::uint64_t;

TileBuffer& requireBuffer(TileBuffer* buffer) {
    if (!buffer) throw Exception("Brush: null TileBuffer");
    return *buffer;
}

template <class Coordinate>
Step firstStepAtLeast(Step steps, Coordinate coordinate, Wide threshold) {
    Step lo = 0;
    Step hi = steps + 1;
    while (lo < hi) {
        const Step middle = lo + (hi - lo) / 2;
        if (coordinate(middle) < threshold)
            lo = middle + 1;
        else
            hi = middle;
    }
    return lo;
}

}  // namespace

Brush::Brush() = default;

void Brush::setTool(const std::string &tool) {
    if (tool != "paint" && tool != "erase" && tool != "fill" && tool != "line" && tool != "rect" &&
        tool != "stamp") {
        throw Exception("Brush::setTool: expected paint|erase|fill|line|rect|stamp");
    }
    tool_ = tool;
}

void Brush::setSize(int size) {
    if (size < 1) throw Exception("Brush::setSize: size must be >= 1");
    size_ = size;
}

void Brush::setShape(const std::string &shape) {
    if (shape != "square" && shape != "circle") {
        throw Exception("Brush::setShape: expected square|circle");
    }
    shape_ = shape;
}

void Brush::setTile(int gid) { tile_ = gid; }

void Brush::setEraseTile(int gid) { eraseTile_ = gid; }

void Brush::setStampSize(int width, int height) {
    if (width < 0 || height < 0) throw Exception("Brush::setStampSize: size must be >= 0");
    const auto columns  = static_cast<std::size_t>(width);
    const auto rows     = static_cast<std::size_t>(height);
    const auto capacity = std::min(stamp_.max_size(), static_cast<std::size_t>(std::numeric_limits<int>::max()));
    if (columns != 0 && rows > capacity / columns)
        throw Exception("Brush::setStampSize: cell count exceeds the supported index range");
    std::vector<int> next(columns * rows, 0);
    stamp_.swap(next);
    stampW_ = width;
    stampH_ = height;
}

void Brush::setStampTile(int lx, int ly, int gid) {
    if (lx < 0 || ly < 0 || lx >= stampW_ || ly >= stampH_) {
        throw Exception("Brush::setStampTile: out of stamp bounds");
    }
    stamp_[static_cast<size_t>(ly * stampW_ + lx)] = gid;
}

int Brush::getStampTile(int lx, int ly) const {
    if (lx < 0 || ly < 0 || lx >= stampW_ || ly >= stampH_) {
        throw Exception("Brush::getStampTile: out of stamp bounds");
    }
    return stamp_[static_cast<size_t>(ly * stampW_ + lx)];
}

void Brush::clearStamp() {
    stampW_ = 0;
    stampH_ = 0;
    stamp_.clear();
}

void Brush::clearChanges() { changes_.clear(); }

void Brush::clearPreview() { preview_.clear(); }

void Brush::appendBrushCells(const TileBuffer& buffer, Wide tx, Wide ty, Coordinates& out) const {
    const Wide r      = size_ / 2;
    const Wide firstX = std::max(Wide{0}, tx - r);
    const Wide lastX  = std::min<Wide>(buffer.getWidth(), tx + r + 1);
    const Wide firstY = std::max(Wide{0}, ty - r);
    const Wide lastY  = std::min<Wide>(buffer.getHeight(), ty + r + 1);
    if (firstX >= lastX || firstY >= lastY) return;
    const bool circle   = shape_ == "circle";
    const auto capacity = std::min(out.max_size(), static_cast<std::size_t>(std::numeric_limits<int>::max()));
    for (Wide y = firstY; y < lastY; ++y) {
        for (Wide x = firstX; x < lastX; ++x) {
            if (circle) {
                const Wide  dx = x - tx, dy = y - ty;
                const float distance = std::sqrt(static_cast<float>(dx * dx + dy * dy));
                if (distance > static_cast<float>(r) + 0.01f) continue;
            }
            if (out.size() == capacity) throw Exception("Brush: projected cell count exceeds the supported range");
            out.emplace_back(static_cast<int>(x), static_cast<int>(y));
        }
    }
}

void Brush::collectLineCells(const TileBuffer& buffer, int x0, int y0, int x1, int y1, Coordinates& out) const {
    const Wide deltaX = static_cast<Wide>(x1) - x0;
    const Wide deltaY = static_cast<Wide>(y1) - y0;
    const Step dx     = static_cast<Step>(std::abs(deltaX));
    const Step dy     = static_cast<Step>(std::abs(deltaY));
    const Step steps  = std::max(dx, dy);
    const Wide signX  = deltaX < 0 ? -1 : 1;
    const Wide signY  = deltaY < 0 ? -1 : 1;
    const Wide r      = size_ / 2;

    // Recover the original Bresenham point at an arbitrary step. Clipping
    // endpoints and restarting the rasterizer would change half-step ties.
    auto xAt      = [&](Step k) { return x0 + signX * static_cast<Wide>(dx >= dy ? k : (k * dx + dy / 2) / dy); };
    auto yAt      = [&](Step k) { return y0 + signY * static_cast<Wide>(dy >= dx ? k : (k * dy + dx / 2) / dx); };
    auto clipAxis = [&](auto coordinate, Wide sign, Wide extent) {
        auto       ascending = [&](Step k) { return sign * coordinate(k); };
        const Wide first     = sign > 0 ? -r : 1 - extent - r;
        const Wide last      = sign > 0 ? extent + r : r + 1;
        return std::pair{firstStepAtLeast(steps, ascending, first), firstStepAtLeast(steps, ascending, last)};
    };
    const auto [firstX, lastX] = clipAxis(xAt, signX, buffer.getWidth());
    const auto [firstY, lastY] = clipAxis(yAt, signY, buffer.getHeight());
    const Step last            = std::min(lastX, lastY);
    for (Step k = std::max(firstX, firstY); k < last; ++k) appendBrushCells(buffer, xAt(k), yAt(k), out);
}

void Brush::collectRectCells(const TileBuffer& buffer, int x0, int y0, int x1, int y1, bool filled,
                             Coordinates& out) const {
    const Wide minX = std::min(x0, x1), maxX = std::max(x0, x1);
    const Wide minY = std::min(y0, y1), maxY = std::max(y0, y1);
    const Wide firstX = std::max(Wide{0}, minX);
    const Wide lastX  = std::min<Wide>(buffer.getWidth(), maxX + 1);
    const Wide firstY = std::max(Wide{0}, minY);
    const Wide lastY  = std::min<Wide>(buffer.getHeight(), maxY + 1);
    if (firstX >= lastX || firstY >= lastY) return;
    for (Wide y = firstY; y < lastY; ++y) {
        if (filled || y == minY || y == maxY) {
            for (Wide x = firstX; x < lastX; ++x) out.emplace_back(static_cast<int>(x), static_cast<int>(y));
        } else {
            if (minX >= firstX && minX < lastX) out.emplace_back(static_cast<int>(minX), static_cast<int>(y));
            if (maxX != minX && maxX >= firstX && maxX < lastX)
                out.emplace_back(static_cast<int>(maxX), static_cast<int>(y));
        }
    }
}

int Brush::applyCells(TileBuffer& buffer, const Coordinates& cells, int gid) {
    clearChanges();
    // The previous write already has this gid when the brush revisits a cell.
    for (const auto& [x, y] : cells) {
        const int old = buffer.getGid(x, y);
        if (old == gid) continue;
        buffer.setGid(x, y, gid);
        changes_.push_back(Cell{x, y, gid, old});
    }
    return static_cast<int>(changes_.size());
}

void Brush::collectStamp(const TileBuffer& buffer, int tx, int ty, std::vector<Cell>& out) const {
    out.clear();
    const Wide originX = static_cast<Wide>(tx) - stampW_ / 2;
    const Wide originY = static_cast<Wide>(ty) - stampH_ / 2;
    const Wide firstX  = std::max(Wide{0}, originX);
    const Wide lastX   = std::min<Wide>(buffer.getWidth(), originX + stampW_);
    const Wide firstY  = std::max(Wide{0}, originY);
    const Wide lastY   = std::min<Wide>(buffer.getHeight(), originY + stampH_);
    if (firstX >= lastX || firstY >= lastY) return;
    for (Wide y = firstY; y < lastY; ++y) {
        for (Wide x = firstX; x < lastX; ++x) {
            const int u     = static_cast<int>(x - originX);
            const int v     = static_cast<int>(y - originY);
            const int gid   = stamp_[static_cast<std::size_t>(v * stampW_ + u)];
            const int cellX = static_cast<int>(x);
            const int cellY = static_cast<int>(y);
            out.push_back(Cell{cellX, cellY, gid, buffer.getGid(cellX, cellY)});
        }
    }
}

int Brush::applyStamp(TileBuffer& buffer, int tx, int ty) {
    collectStamp(buffer, tx, ty, changes_);
    std::erase_if(changes_, [](const Cell& cell) { return cell.oldGid == cell.gid; });
    for (const auto& cell : changes_) buffer.setGid(cell.x, cell.y, cell.gid);
    return static_cast<int>(changes_.size());
}

int Brush::previewCells(const TileBuffer& buffer, const Coordinates& cells, int gid) {
    clearPreview();
    for (const auto& [x, y] : cells) preview_.push_back(Cell{x, y, gid, buffer.getGid(x, y)});
    return static_cast<int>(preview_.size());
}

int Brush::paintAt(TileBuffer *buffer, int tx, int ty) {
    if (tool_ == "stamp") return applyStamp(requireBuffer(buffer), tx, ty);
    if (tool_ == "erase") return eraseAt(buffer, tx, ty);
    if (tool_ == "fill") return floodFill(buffer, tx, ty);
    auto&       target = requireBuffer(buffer);
    Coordinates cells;
    appendBrushCells(target, tx, ty, cells);
    return applyCells(target, cells, tile_);
}

int Brush::eraseAt(TileBuffer *buffer, int tx, int ty) {
    auto&       target = requireBuffer(buffer);
    Coordinates cells;
    appendBrushCells(target, tx, ty, cells);
    return applyCells(target, cells, eraseTile_);
}

int Brush::floodFill(TileBuffer *buffer, int tx, int ty) {
    if (!buffer) throw Exception("Brush: null TileBuffer");
    clearChanges();
    if (!buffer->containsCell(tx, ty)) return 0;
    int target = buffer->getGid(tx, ty);
    if (target == tile_) return 0;
    std::vector<char> seen(static_cast<size_t>(buffer->getWidth() * buffer->getHeight()), 0);
    std::queue<std::pair<int, int>> q;
    q.push({tx, ty});
    auto idx = [&](int x, int y) { return y * buffer->getWidth() + x; };
    seen[static_cast<size_t>(idx(tx, ty))] = 1;
    const int dirs[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    while (!q.empty()) {
        auto [x, y] = q.front();
        q.pop();
        int old = buffer->getGid(x, y);
        buffer->setGid(x, y, tile_);
        Cell ch;
        ch.x = x;
        ch.y = y;
        ch.oldGid = old;
        ch.gid = tile_;
        changes_.push_back(ch);
        for (auto &d : dirs) {
            int nx = x + d[0], ny = y + d[1];
            if (!buffer->containsCell(nx, ny)) continue;
            size_t i = static_cast<size_t>(idx(nx, ny));
            if (seen[i]) continue;
            if (buffer->getGid(nx, ny) != target) continue;
            seen[i] = 1;
            q.push({nx, ny});
        }
    }
    return static_cast<int>(changes_.size());
}

int Brush::paintLine(TileBuffer *buffer, int x0, int y0, int x1, int y1) {
    auto&       target = requireBuffer(buffer);
    Coordinates cells;
    collectLineCells(target, x0, y0, x1, y1, cells);
    return applyCells(target, cells, tool_ == "erase" ? eraseTile_ : tile_);
}

int Brush::paintRect(TileBuffer *buffer, int x0, int y0, int x1, int y1, bool filled) {
    auto&       target = requireBuffer(buffer);
    Coordinates cells;
    collectRectCells(target, x0, y0, x1, y1, filled, cells);
    return applyCells(target, cells, tool_ == "erase" ? eraseTile_ : tile_);
}

int Brush::previewAt(TileBuffer *buffer, int tx, int ty) {
    if (tool_ == "stamp") {
        if (buffer)
            collectStamp(*buffer, tx, ty, preview_);
        else
            clearPreview();
        return static_cast<int>(preview_.size());
    }
    const auto& target = requireBuffer(buffer);
    Coordinates cells;
    appendBrushCells(target, tx, ty, cells);
    return previewCells(target, cells, tool_ == "erase" ? eraseTile_ : tile_);
}

int Brush::previewLine(TileBuffer *buffer, int x0, int y0, int x1, int y1) {
    const auto& target = requireBuffer(buffer);
    Coordinates cells;
    collectLineCells(target, x0, y0, x1, y1, cells);
    return previewCells(target, cells, tool_ == "erase" ? eraseTile_ : tile_);
}

int Brush::previewRect(TileBuffer *buffer, int x0, int y0, int x1, int y1, bool filled) {
    const auto& target = requireBuffer(buffer);
    Coordinates cells;
    collectRectCells(target, x0, y0, x1, y1, filled, cells);
    return previewCells(target, cells, tool_ == "erase" ? eraseTile_ : tile_);
}

bool Brush::validChange(int index) const {
    return index >= 0 && index < static_cast<int>(changes_.size());
}
bool Brush::validPreview(int index) const {
    return index >= 0 && index < static_cast<int>(preview_.size());
}

int Brush::getPreviewX(int index) const {
    if (!validPreview(index)) throw Exception("Brush::getPreviewX: bad index");
    return preview_[index].x;
}
int Brush::getPreviewY(int index) const {
    if (!validPreview(index)) throw Exception("Brush::getPreviewY: bad index");
    return preview_[index].y;
}
int Brush::getPreviewGid(int index) const {
    if (!validPreview(index)) throw Exception("Brush::getPreviewGid: bad index");
    return preview_[index].gid;
}
int Brush::getChangeX(int index) const {
    if (!validChange(index)) throw Exception("Brush::getChangeX: bad index");
    return changes_[index].x;
}
int Brush::getChangeY(int index) const {
    if (!validChange(index)) throw Exception("Brush::getChangeY: bad index");
    return changes_[index].y;
}
int Brush::getChangeOldGid(int index) const {
    if (!validChange(index)) throw Exception("Brush::getChangeOldGid: bad index");
    return changes_[index].oldGid;
}
int Brush::getChangeNewGid(int index) const {
    if (!validChange(index)) throw Exception("Brush::getChangeNewGid: bad index");
    return changes_[index].gid;
}

}  // namespace eve::level_editing
