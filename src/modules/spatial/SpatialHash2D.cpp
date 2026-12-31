#include "spatial/SpatialHash2D.h"
#include "spatial/SpatialHash3D.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <optional>
#include <unordered_set>
#include "common/Exception.h"

namespace eve::spatial {
namespace {

// Bound the number of visited buckets per operation. This is also smaller than
// the 3D key's wrap interval, so one operation never visits the same key twice.
constexpr std::int64_t maxVisitedCells = 1 << 20;
using Buckets                          = std::unordered_map<uint64_t, std::vector<int>>;

template <std::size_t N>
struct CellRange {
    std::array<int, N> low, high;
    bool               operator==(const CellRange&) const = default;
};

std::optional<int> cell(float coordinate, float cellSize) {
    const double index = std::floor(static_cast<double>(coordinate) / cellSize);
    if (!(index >= (std::numeric_limits<int>::min)() && index <= (std::numeric_limits<int>::max)()))
        return std::nullopt;
    return static_cast<int>(index);
}

template <std::size_t N>
std::optional<CellRange<N>> cellRange(std::array<float, N> min, std::array<float, N> max, float cellSize) {
    CellRange<N> range;
    std::int64_t count = 1;
    for (std::size_t axis = 0; axis < N; ++axis) {
        const auto low  = cell(min[axis], cellSize);
        const auto high = cell(max[axis], cellSize);
        if (!low || !high || *high < *low) return std::nullopt;
        const std::int64_t extent = static_cast<std::int64_t>(*high) - *low + 1;
        if (extent > maxVisitedCells / count) return std::nullopt;
        count *= extent;
        range.low[axis]  = *low;
        range.high[axis] = *high;
    }
    return range;
}

std::optional<CellRange<2>> rangeFor(const AABB2& bounds, float cellSize) {
    return cellRange<2>({bounds.minX, bounds.minY}, {bounds.maxX, bounds.maxY}, cellSize);
}

std::optional<CellRange<3>> rangeFor(const AABB3& bounds, float cellSize) {
    return cellRange<3>({bounds.minX, bounds.minY, bounds.minZ}, {bounds.maxX, bounds.maxY, bounds.maxZ}, cellSize);
}

template <class Visit>
void visitCells(const CellRange<2>& range, Visit visit) {
    for (std::int64_t y = range.low[1]; y <= range.high[1]; ++y)
        for (std::int64_t x = range.low[0]; x <= range.high[0]; ++x) visit(static_cast<int>(x), static_cast<int>(y));
}

template <class Visit>
void visitCells(const CellRange<3>& range, Visit visit) {
    for (std::int64_t z = range.low[2]; z <= range.high[2]; ++z)
        for (std::int64_t y = range.low[1]; y <= range.high[1]; ++y)
            for (std::int64_t x = range.low[0]; x <= range.high[0]; ++x)
                visit(static_cast<int>(x), static_cast<int>(y), static_cast<int>(z));
}

uint64_t key(int x, int y) { return cellKey2(x, y); }
uint64_t key(int x, int y, int z) { return cellKey3(x, y, z); }

template <std::size_t N>
void eraseCells(Buckets& buckets, int id, const CellRange<N>& range) {
    visitCells(range, [&](auto... coordinates) {
        auto  bucket = buckets.find(key(coordinates...));
        auto& ids    = bucket->second;
        ids.erase(std::find(ids.begin(), ids.end(), id));
        if (ids.empty()) buckets.erase(bucket);
    });
}

template <class Bounds>
bool putItem(std::unordered_map<int, Bounds>& items, Buckets& buckets, float cellSize, int id, Bounds bounds) {
    const auto next = rangeFor(bounds, cellSize);
    if (!next) return false;
    auto [item, inserted] = items.try_emplace(id, bounds);
    const auto previous   = inserted ? decltype(next){} : rangeFor(item->second, cellSize);
    if (previous == next) {
        // Preserve the legacy update-to-end order without rebuilding occupied buckets.
        visitCells(*next, [&](auto... coordinates) {
            auto&      ids      = buckets.at(key(coordinates...));
            const auto position = std::find(ids.begin(), ids.end(), id);
            std::rotate(position, position + 1, ids.end());
        });
    } else {
        try {
            visitCells(*next, [&](auto... coordinates) {
                auto& ids = buckets[key(coordinates...)];
                if (ids.size() == ids.capacity()) ids.reserve(ids.size() * 2 + 1);
            });
        } catch (...) {
            visitCells(*next, [&](auto... coordinates) {
                const auto bucket = buckets.find(key(coordinates...));
                if (bucket != buckets.end() && bucket->second.empty()) buckets.erase(bucket);
            });
            if (inserted) items.erase(item);
            throw;
        }
        visitCells(*next, [&](auto... coordinates) { buckets.at(key(coordinates...)).push_back(id); });
        if (previous) eraseCells(buckets, id, *previous);
    }
    item->second = bounds;
    return true;
}

template <class Bounds>
void rebuildBuckets(Buckets& buckets, const std::unordered_map<int, Bounds>& items, float cellSize) {
    Buckets candidate;
    for (const auto& [id, bounds] : items) {
        const auto range = rangeFor(bounds, cellSize);
        if (!range) throw Exception("Spatial hash: stored bounds do not fit the requested grid");
        visitCells(*range, [&](auto... coordinates) { candidate[key(coordinates...)].push_back(id); });
    }
    buckets.swap(candidate);
}

}  // namespace

SpatialHash2D::SpatialHash2D(float cellSize) { setCellSize(cellSize); }

void SpatialHash2D::setCellSize(float cellSize) {
    if (!std::isfinite(cellSize) || cellSize <= 0.f)
        throw Exception("Spatial hash: cell size must be finite and positive");
    if (cellSize == cellSize_) return;
    rebuildBuckets(cells_, items_, cellSize);
    cellSize_ = cellSize;
    results_.clear();
}

void SpatialHash2D::clear() {
    items_.clear();
    cells_.clear();
    results_.clear();
}

bool SpatialHash2D::contains(int id) const { return items_.contains(id); }

bool SpatialHash2D::insert(int id, float minX, float minY, float maxX, float maxY) {
    return putItem(items_, cells_, cellSize_, id, makeAABB2(minX, minY, maxX, maxY));
}

bool SpatialHash2D::remove(int id) {
    const auto item = items_.find(id);
    if (item == items_.end()) return false;
    eraseCells(cells_, id, *rangeFor(item->second, cellSize_));
    items_.erase(item);
    return true;
}

bool SpatialHash2D::update(int id, float minX, float minY, float maxX, float maxY) {
    return contains(id) && insert(id, minX, minY, maxX, maxY);
}

void SpatialHash2D::queryCells(int minCX, int minCY, int maxCX, int maxCY, const AABB2* rect, float cx, float cy,
                               float radius, bool useCircle) {
    results_.clear();
    visitCells(CellRange<2>{{minCX, minCY}, {maxCX, maxCY}}, [&](int x, int y) {
        const auto bucket = cells_.find(key(x, y));
        if (bucket == cells_.end()) return;
        for (int id : bucket->second) {
            const auto& bounds = items_.at(id);
            // Visit an item only in its first bucket intersecting this query.
            const int firstX = std::max(minCX, *cell(bounds.minX, cellSize_));
            const int firstY = std::max(minCY, *cell(bounds.minY, cellSize_));
            if (x != firstX || y != firstY) continue;
            const bool hit = rect        ? bounds.intersectsAABB(*rect)
                             : useCircle ? bounds.intersectsCircle(cx, cy, radius)
                                         : bounds.containsPoint(cx, cy);
            if (hit) results_.addUnchecked(id);
        }
    });
}

int SpatialHash2D::queryPoint(float x, float y) {
    const auto range = rangeFor(AABB2{x, y, x, y}, cellSize_);
    if (!range) throw Exception("Spatial hash: point does not fit the grid");
    queryCells(range->low[0], range->low[1], range->high[0], range->high[1], nullptr, x, y, 0.f, false);
    return results_.getCount();
}

int SpatialHash2D::queryRect(float minX, float minY, float maxX, float maxY) {
    const auto rect  = makeAABB2(minX, minY, maxX, maxY);
    const auto range = rangeFor(rect, cellSize_);
    if (!range) throw Exception("Spatial hash: query bounds do not fit the grid");
    queryCells(range->low[0], range->low[1], range->high[0], range->high[1], &rect, 0.f, 0.f, 0.f, false);
    return results_.getCount();
}

int SpatialHash2D::queryCircle(float cx, float cy, float radius) {
    if (!std::isfinite(radius)) throw Exception("Spatial hash: query radius must be finite");
    radius           = std::max(radius, 0.f);
    const auto range = rangeFor(makeAABB2(cx - radius, cy - radius, cx + radius, cy + radius), cellSize_);
    if (!range) throw Exception("Spatial hash: query bounds do not fit the grid");
    queryCells(range->low[0], range->low[1], range->high[0], range->high[1], nullptr, cx, cy, radius, true);
    return results_.getCount();
}

SpatialHash3D::SpatialHash3D(float cellSize) { setCellSize(cellSize); }

void SpatialHash3D::setCellSize(float cellSize) {
    if (!std::isfinite(cellSize) || cellSize <= 0.f)
        throw Exception("Spatial hash: cell size must be finite and positive");
    if (cellSize == cellSize_) return;
    rebuildBuckets(cells_, items_, cellSize);
    cellSize_ = cellSize;
    results_.clear();
}

void SpatialHash3D::clear() {
    items_.clear();
    cells_.clear();
    results_.clear();
}

bool SpatialHash3D::contains(int id) const { return items_.contains(id); }

bool SpatialHash3D::insert(int id, float minX, float minY, float minZ, float maxX, float maxY, float maxZ) {
    return putItem(items_, cells_, cellSize_, id, makeAABB3(minX, minY, minZ, maxX, maxY, maxZ));
}

bool SpatialHash3D::remove(int id) {
    const auto item = items_.find(id);
    if (item == items_.end()) return false;
    eraseCells(cells_, id, *rangeFor(item->second, cellSize_));
    items_.erase(item);
    return true;
}

bool SpatialHash3D::update(int id, float minX, float minY, float minZ, float maxX, float maxY, float maxZ) {
    return contains(id) && insert(id, minX, minY, minZ, maxX, maxY, maxZ);
}

void SpatialHash3D::queryCells(int minCX, int minCY, int minCZ, int maxCX, int maxCY, int maxCZ, const AABB3* box,
                               float cx, float cy, float cz, float radius, bool useSphere) {
    results_.clear();
    std::unordered_set<int> seen;
    visitCells(CellRange<3>{{minCX, minCY, minCZ}, {maxCX, maxCY, maxCZ}}, [&](int x, int y, int z) {
        const auto bucket = cells_.find(key(x, y, z));
        if (bucket == cells_.end()) return;
        for (int id : bucket->second) {
            const auto& bounds = items_.at(id);
            if (!seen.insert(id).second) continue;
            const bool hit = box         ? bounds.intersectsAABB(*box)
                             : useSphere ? bounds.intersectsSphere(cx, cy, cz, radius)
                                         : bounds.containsPoint(cx, cy, cz);
            if (hit) results_.addUnchecked(id);
        }
    });
}

int SpatialHash3D::queryPoint(float x, float y, float z) {
    const auto range = rangeFor(AABB3{x, y, z, x, y, z}, cellSize_);
    if (!range) throw Exception("Spatial hash: point does not fit the grid");
    queryCells(range->low[0], range->low[1], range->low[2], range->high[0], range->high[1], range->high[2], nullptr, x,
               y, z, 0.f, false);
    return results_.getCount();
}

int SpatialHash3D::queryAABB(float minX, float minY, float minZ, float maxX, float maxY, float maxZ) {
    const auto box   = makeAABB3(minX, minY, minZ, maxX, maxY, maxZ);
    const auto range = rangeFor(box, cellSize_);
    if (!range) throw Exception("Spatial hash: query bounds do not fit the grid");
    queryCells(range->low[0], range->low[1], range->low[2], range->high[0], range->high[1], range->high[2], &box, 0.f,
               0.f, 0.f, 0.f, false);
    return results_.getCount();
}

int SpatialHash3D::querySphere(float cx, float cy, float cz, float radius) {
    if (!std::isfinite(radius)) throw Exception("Spatial hash: query radius must be finite");
    radius = std::max(radius, 0.f);
    const auto range =
        rangeFor(makeAABB3(cx - radius, cy - radius, cz - radius, cx + radius, cy + radius, cz + radius), cellSize_);
    if (!range) throw Exception("Spatial hash: query bounds do not fit the grid");
    queryCells(range->low[0], range->low[1], range->low[2], range->high[0], range->high[1], range->high[2], nullptr, cx,
               cy, cz, radius, true);
    return results_.getCount();
}

}  // namespace eve::spatial
