#pragma once

#include "common/Export.h"
#include "common/Result.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <variant>

namespace eve::image {
class ImageData;
}

namespace eve::procgen {
struct PbrTextureSet;

/** @brief Stable local node identity, independent of definition storage order; zero is invalid. */
struct PbrCompositionNodeId {
    std::uint32_t value                                         = 0;
    bool          operator==(const PbrCompositionNodeId&) const = default;
};

/** @brief Encoding of source albedo RGB; alpha and all other maps are always linear. */
enum class PbrAlbedoEncoding { Srgb, Linear };

/** @brief Synchronously borrowed recipe output; compile copies pixels and retains no references.
 * Missing maps use white RGBA, +Z normal, roughness .5, metallic 0, height .5 and AO 1.
 * All supplied maps must share the requested raster dimensions. Only opaque dielectric/metallic
 * sources with transmission 0 and IOR 1.5 are supported; optical blending is not approximated.
 * @ownership Caller owns the borrowed map set and every image.
 * @lifetime Keep all inputs alive and immutable until compile returns; the plan retains no borrows.
 */
struct PbrCompositionSource {
    std::reference_wrapper<const PbrTextureSet> maps;
    PbrAlbedoEncoding                           albedoEncoding = PbrAlbedoEncoding::Srgb;
};

/** @brief Ordered surface coverage: base*(1-w) + top*w, w=clamp(mask.red*opacity,0,1).
 * Mask is an optional synchronous borrow copied at compile; absence means one.
 * RGB blends in linear light; tangent normals use normalized vector interpolation with
 * the base normal selected on exact cancellation. This is coverage, not detail-normal RNM.
 * Missing channels on either source use source defaults, rather than inheriting the other source.
 */
struct PbrCompositionBlend {
    PbrCompositionNodeId                                          base;
    PbrCompositionNodeId                                          top;
    std::optional<std::reference_wrapper<const image::ImageData>> mask;
    float                                                         opacity = 1.f;
};

/** @brief Source or reusable coverage expression; references may point forward in the definition. */
struct PbrCompositionNode {
    PbrCompositionNodeId                                    id;
    std::variant<PbrCompositionSource, PbrCompositionBlend> expression;
};

/** @brief Per-bake override addressed by stable blend identity, never by array position. */
struct PbrCompositionOverride {
    PbrCompositionNodeId blend;
    float                opacity = 1.f;
};

/** @brief Immutable, CPU-only compiled raster composition; sources/masks are owned snapshots.
 * Compile resolves a DAG once; bake reuses it with isolated instance overrides and no callbacks,
 * resource lookups or intermediate RGBA8 quantization. No shader compiler or GPU backend is implied.
 * @thread Independent compile calls and concurrent const bake calls are safe if borrowed inputs
 * are not mutated during compile. Destroying the source maps after compile is safe.
 */
class EVENGINE_API_DOMAINS PbrComposition {
public:
    /** @brief Fixed admission budgets: at most 64 nodes, 1M output pixels, 192 MiB of source/mask snapshots. */
    static constexpr std::size_t maxNodes         = 64;
    static constexpr std::size_t maxPixels        = 1024 * 1024;
    static constexpr std::size_t maxSnapshotBytes = 192 * 1024 * 1024;

    /** @brief Release owned CPU snapshots; no publication or callbacks. */
    ~PbrComposition();
    PbrComposition(const PbrComposition&)            = delete;
    PbrComposition& operator=(const PbrComposition&) = delete;

    /** @brief Validate every node, resolve references/cycles, and snapshot all source pixels.
     * @param nodes Definition borrowed only for this synchronous call; IDs must be unique/nonzero.
     * @param output Existing node selected as output; subexpressions may be shared.
     * @param width Positive common raster width.
     * @param height Positive common raster height.
     * @return Owned immutable plan, or structured error with node/channel path and stable rule detail.
     * @cost O(nodes * width * height) validation/copy; amortize once across instance bakes.
     * No observable state is modified on failure. Does not retain borrows or invoke callbacks.
     */
    [[nodiscard]] static Result<std::unique_ptr<PbrComposition>> compile(std::span<const PbrCompositionNode> nodes,
                                                                         PbrCompositionNodeId output, int width,
                                                                         int height);

    /** @brief Bake six aligned, independently owned RGBA8 maps using the shared compiled DAG.
     * Albedo RGB output is sRGB; alpha, roughness/metallic/height/AO and encoded normals are linear.
     * Overrides replace opacity; unknown/source IDs, duplicates and nonfinite values are rejected.
     * @param overrides Optional synchronous borrow; never retained or written.
     * @return Existing PbrTextureSet format, or failure without modifying the plan/other instances.
     * @cost O(reachable nodes * pixels) evaluation plus six output images; bake on authoring/worker
     * threads and upload using existing material bindings, rather than baking per draw.
     */
    [[nodiscard]] Result<std::unique_ptr<PbrTextureSet>> bake(
        std::span<const PbrCompositionOverride> overrides = {}) const;

private:
    struct Impl;
    explicit PbrComposition(std::unique_ptr<Impl> impl);
    std::unique_ptr<Impl> impl_;
};
}  // namespace eve::procgen
