#pragma once
#include "common/Export.h"
#include "common/LifetimeWitness.h"


#include "procgen/Grid2D.h"
#include "procgen/heightmap/TerrainSampler.h"

#include <cstdint>
#include <memory>
#include <vector>

namespace eve::procgen {

/**
 * @brief In-memory terrain heightmap: a dense float grid (row-major,
 * index = y * width + x) materialized from a TerrainSampler or filled by hand.
 *
 * Use `generate()` to sample a TerrainSampler per-pixel, `height(x, y)` /
 * `sampleBilinear(x, y)` to read values back, and `toGrid()` to classify the
 * heights into a semantic Grid2D ready for tilemap generation.
 */
class EVENGINE_API_DOMAINS Heightmap {
public:
    /** @brief Heightmap. */
    Heightmap() = default;
    /** @brief Heightmap. */
    Heightmap(int width, int height);
    /** @brief Copy terrain data into a new instance with independent observation identity. */
    Heightmap(const Heightmap& other);
    /** @brief Move terrain data into a new instance and leave the source as an empty map. */
    Heightmap(Heightmap&& other) noexcept;
    /** @brief Replace terrain data without transferring either instance's observation identity. */
    Heightmap& operator=(const Heightmap& other);
    /** @brief Replace terrain data, leaving the source empty and keeping both observation identities. */
    Heightmap& operator=(Heightmap&& other) noexcept;

    /**
     * @brief Observe the address-stable identity of this instance.
     * @return A non-owning witness that becomes stale on destruction.
     * @thread Create and query witnesses on the owner thread.
     * @remarks Resizing or assigning terrain data preserves a witness. A witness never follows moved data.
     */
    [[nodiscard]] LifetimeWitness lifetimeWitness() const;

    /** @brief Resize. */
    void resize(int width, int height);
    /** @brief Returns the width. */
    int  getWidth() const;
    /** @brief Returns the height. */
    int  getHeight() const;
    /** @brief In bounds. */
    bool inBounds(int x, int y) const;

    /** @brief Sets the height. */
    void  setHeight(int x, int y, float h);
    /** @brief Height. */
    float height(int x, int y) const;

    /** @brief Bilinear height at continuous coordinate within [0, w) x [0, h). */
    float sampleBilinear(float x, float y) const;
    /** @brief Bilinear height with wrap-around (seamless tiling). */
    float sampleBilinearSeamless(float x, float y) const;

    /** @brief Data. */
    const std::vector<float> &data() const { return data_; }
    /** @brief Mutable row-major samples for terrain processing and asset import. */
    std::vector<float> &data() { return data_; }

    /** @brief Materialize a Heightmap by sampling `sampler` at every pixel center. */
    static Heightmap generate(const TerrainSampler &sampler, int width, int height);

    /** @brief Classify heights into a semantic Grid2D (source for tilemap generation). */
    bool toGrid(Grid2D &out, const TerrainBands &bands) const;

private:
    int               width_  = 0;
    int               height_ = 0;
    std::vector<float> data_;
    mutable std::unique_ptr<LifetimeOwner> lifetime_;
};

}  // namespace eve::procgen
