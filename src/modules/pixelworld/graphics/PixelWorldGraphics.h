#pragma once

#include "common/Module.h"

#include <cstdint>
#include <memory>

namespace eve::graphics {
class Graphics;
class Texture;
}  // namespace eve::graphics

namespace eve::pixelworld {
class PixelWorld;
}  // namespace eve::pixelworld

namespace eve::pixelworld_graphics {

/**
 * @brief Render-thread-affine RGBA atlas projection of a rectangular PixelWorld region.
 * @ownership The renderer owns its CPU atlas and an observation of the backend texture.
 * Graphics owns that texture. The renderer releases it when switching or shutting down
 * while the backend remains live.
 * @lifetime Either object may be destroyed first on the render thread. Graphics retirement
 * clears the observation before the texture is destroyed.
 *
 * The renderer observes the Graphics used for the last successful upload and never
 * retains the PixelWorld supplied to sync(). Switching Graphics uploads the atlas once.
 * The CPU atlas is authoritative only for presentation and is rebuilt after world
 * identity or epoch changes (for example clear/restore), or after revision rollback.
 * Gameplay continues to read PixelWorld itself.
 */
class EVENGINE_API_WORLD PixelWorldAtlasRenderer {
public:
    /** @brief Create a transparent atlas for `[origin, origin + size)`. Throws on invalid size. */
    PixelWorldAtlasRenderer(int originX, int originY, int width, int height);
    /** @brief Pixel world atlas renderer. */
    ~PixelWorldAtlasRenderer();
    /** @brief Pixel world atlas renderer. */
    PixelWorldAtlasRenderer(PixelWorldAtlasRenderer&&) noexcept;
    /** @brief Operator =. */
    PixelWorldAtlasRenderer& operator=(PixelWorldAtlasRenderer&&) noexcept;
    PixelWorldAtlasRenderer(const PixelWorldAtlasRenderer&) = delete;
    PixelWorldAtlasRenderer& operator=(const PixelWorldAtlasRenderer&) = delete;

    /**
     * @brief Patch changed CPU chunks and upload the atlas when its world revision advances.
     * @return Number of changed chunks patched. Initial or reset uploads can patch zero chunks.
     * @remarks Must run on the render thread. The arguments are borrowed for this call only.
     * @ownership The caller owns @p world and @p graphics. Only the Graphics retirement
     * subscription and its guarded texture borrow survive this call.
     * @lifetime Both arguments must be valid for the duration of this call.
     * @throws eve::Exception on invalid arguments, a retiring backend, or upload failure.
     */
    int sync(pixelworld::PixelWorld* world, graphics::Graphics* graphics);

    /**
     * @brief Draw Chunk activity/temperature outlines and a bounded step-time graph.
     * @param world Borrowed authoritative world for this call only.
     * @param graphics Borrowed render-thread graphics service for this call only.
     * @param scale Screen pixels per simulated cell; must be finite and positive.
     * @return Number of allocated Chunk diagnostics drawn.
     */
    int drawDiagnostics(pixelworld::PixelWorld* world, graphics::Graphics* graphics,
                        float scale);

    /**
     * @brief Borrow the current backend-owned atlas texture, or null when unavailable.
     * @ownership Graphics owns the returned pointer. The renderer controls its release.
     * @lifetime Valid until the renderer changes Graphics or is destroyed, or Graphics retires.
     */
    graphics::Texture* texture() const noexcept;
    /** @brief Origin x. */
    int originX() const noexcept;
    /** @brief Origin y. */
    int originY() const noexcept;
    /** @brief Width. */
    int width() const noexcept;
    /** @brief Height. */
    int height() const noexcept;
    /** @brief Rendered revision. */
    std::uint64_t renderedRevision() const noexcept;
    /** @brief Total uploaded chunks. */
    std::uint64_t totalUploadedChunks() const noexcept;
    /** @brief Uploads count. */
    std::uint64_t uploadCount() const noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

/** @brief Optional rendering satellite for the backend-neutral PixelWorld module. */
class PixelWorldGraphics : public Module {
public:
    Module_REG(PixelWorldGraphics);

    /**
     * @brief Create a caller-owned atlas renderer for one world-space rectangle.
     * @return Newly allocated non-null renderer owned by the caller.
     * @ownership The caller must delete the returned renderer.
     * @lifetime The renderer may outlive the Graphics backend and bind a new one.
     */
    [[nodiscard("retain and delete the returned PixelWorldAtlasRenderer")]]
    PixelWorldAtlasRenderer* newRenderer(int originX, int originY, int width, int height);
};

}  // namespace eve::pixelworld_graphics
