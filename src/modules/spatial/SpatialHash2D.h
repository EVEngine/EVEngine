#pragma once
#include "common/Export.h"


#include "spatial/Bounds.h"
#include "spatial/QueryIds.h"

#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace eve::spatial {

/**
 * @brief Uniform-grid spatial hash for 2D AABB queries (map / particle / entity culling).
 * Items are registered in every overlapped cell.
 * Each operation visits at most 1,048,576 cells. Queries outside the grid or
 * above this budget throw eve::Exception and preserve the last query results.
 */
class EVENGINE_API_FOUNDATION SpatialHash2D {
public:
    /** @brief Creates a 2D spatial hash with the given cell size. */
    explicit SpatialHash2D(float cellSize = 64.f);
    /** @brief Releases hash buckets. */
    ~SpatialHash2D() = default;

    SpatialHash2D(const SpatialHash2D &)            = delete;
    SpatialHash2D &operator=(const SpatialHash2D &) = delete;

    /** @brief Removes all stored entries. */
    void  clear();
    /** @brief Rebuilds existing entries at a positive finite cell size.
     * @throws eve::Exception If an existing item cannot fit the new grid; preserves the old index and query results. */
    void  setCellSize(float cellSize);
    /** @brief Current uniform cell size. */
    float getCellSize() const { return cellSize_; }

    /** @brief Inserts or replaces an item AABB; false if the bounds do not fit the grid. */
    bool insert(int id, float minX, float minY, float maxX, float maxY);
    /** @brief Removes an item by id; false if unknown. */
    bool remove(int id);
    /** @brief Moves an existing item to a new AABB; false if unknown or out of bounds. */
    bool update(int id, float minX, float minY, float maxX, float maxY);
    /** @brief True if the id is currently stored. */
    bool contains(int id) const;
    /** @brief Number of stored ids. */
    int  getCount() const { return static_cast<int>(items_.size()); }

    /** @brief Finds items overlapping a point; fills the result buffer. @return Hit count. */
    int queryPoint(float x, float y);
    /** @brief Finds items overlapping an AABB; fills the result buffer. @return Hit count. */
    int queryRect(float minX, float minY, float maxX, float maxY);
    /** @brief Finds items overlapping a circle; fills the result buffer. @return Hit count. */
    int queryCircle(float cx, float cy, float radius);

    /** @brief Number of hits from the last query*. */
    int getResultCount() const { return results_.getCount(); }
    /** @brief Hit id at dense index from the last query*, or -1. */
    int getResultId(int index) const { return results_.getId(index); }

private:
    void queryCells(int minCX, int minCY, int maxCX, int maxCY, const AABB2 *rect, float cx, float cy, float radius,
                    bool useCircle);

    float                                    cellSize_ = 64.f;
    std::unordered_map<int, AABB2>           items_;
    std::unordered_map<uint64_t, std::vector<int>> cells_;
    QueryIds                                 results_;
};

}  // namespace eve::spatial
