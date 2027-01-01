#pragma once
#include "common/Export.h"


#include "spatial/Bounds.h"
#include "spatial/QueryIds.h"

#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace eve::spatial {

/** @brief Uniform-grid spatial hash for 3D AABB / sphere queries.
 * Each operation visits at most 1,048,576 cells. Queries outside the grid or
 * above this budget throw eve::Exception and preserve the last query results.
 */
class EVENGINE_API_FOUNDATION SpatialHash3D {
public:
    /** @brief Creates a 3D spatial hash with the given cell size. */
    explicit SpatialHash3D(float cellSize = 64.f);
    /** @brief Releases hash buckets. */
    ~SpatialHash3D() = default;

    SpatialHash3D(const SpatialHash3D &)            = delete;
    SpatialHash3D &operator=(const SpatialHash3D &) = delete;

    /** @brief Removes all stored entries. */
    void  clear();
    /** @brief Rebuilds existing entries at a positive finite cell size.
     * @throws eve::Exception If an existing item cannot fit the new grid; preserves the old index and query results. */
    void  setCellSize(float cellSize);
    /** @brief Current uniform cell size. */
    float getCellSize() const { return cellSize_; }

    /** @brief Inserts or replaces an item AABB; false if the bounds do not fit the grid. */
    bool insert(int id, float minX, float minY, float minZ, float maxX, float maxY, float maxZ);
    /** @brief Removes an item by id; false if unknown. */
    bool remove(int id);
    /** @brief Moves an existing item to a new AABB; false if unknown or out of bounds. */
    bool update(int id, float minX, float minY, float minZ, float maxX, float maxY, float maxZ);
    /** @brief True if the id is currently stored. */
    bool contains(int id) const;
    /** @brief Number of stored ids. */
    int  getCount() const { return static_cast<int>(items_.size()); }

    /** @brief Finds items overlapping a point; fills the result buffer. @return Hit count. */
    int queryPoint(float x, float y, float z);
    /** @brief Finds items overlapping an AABB; fills the result buffer. @return Hit count. */
    int queryAABB(float minX, float minY, float minZ, float maxX, float maxY, float maxZ);
    /** @brief Finds items overlapping a sphere; fills the result buffer. @return Hit count. */
    int querySphere(float cx, float cy, float cz, float radius);

    /** @brief Number of hits from the last query*. */
    int getResultCount() const { return results_.getCount(); }
    /** @brief Hit id at dense index from the last query*, or -1. */
    int getResultId(int index) const { return results_.getId(index); }

private:
    void queryCells(int minCX, int minCY, int minCZ, int maxCX, int maxCY, int maxCZ, const AABB3 *box, float cx,
                    float cy, float cz, float radius, bool useSphere);

    float                                          cellSize_ = 64.f;
    std::unordered_map<int, AABB3>                 items_;
    std::unordered_map<uint64_t, std::vector<int>> cells_;
    QueryIds                                       results_;
};

}  // namespace eve::spatial
