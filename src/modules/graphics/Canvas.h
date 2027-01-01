#pragma once

#include "graphics/Color.h"
#include "graphics/Drawable.h"

#include <optional>

namespace eve::image {
class ImageData;
}

namespace eve::graphics {

class Texture;

/** @brief Canvas public API. */
class Canvas : public Drawable {
public:
    // Canvas adds a canvas-to-canvas composite overload; keep the base
    // Drawable::draw(Graphics*, mat4) visible (it is overridden by the
    // concrete canvas implementations).
    using Drawable::draw;

    /** @brief Constructs a Canvas. */
    Canvas() {}
    /** @brief Releases Canvas resources. */
    ~Canvas() override {}

    /** @brief Returns the width. */
    virtual int getWidth() const = 0;
    /** @brief Returns the height. */
    virtual int getHeight() const = 0;

    /**
     * @brief Sampleable color buffer; screen Canvas returns nullptr.
     * @return Borrowed texture owned by this canvas, or nullptr for the screen canvas.
     * @ownership Borrowed; the canvas retains ownership and may invalidate the pointer when
     *            the canvas is destroyed or its backing store is recreated.
     * @lifetime Valid until the owning canvas is destroyed or replaces its color buffer.
     */
    virtual Texture* getTexture() = 0;

    /** @brief Clears . */
    virtual void clear(std::optional<Color> color, std::optional<int> stencil, std::optional<double> depth) = 0;

    /**
     * @brief Reads a pixel from an RGBA8 Canvas after its pending drawing and clear.
     * @throws Exception If the Canvas format is HDR or its backend cannot submit the readback yet.
     * @cost Synchronous GPU readback. Take one image snapshot to sample many pixels.
     */
    virtual Color getPixel(int x, int y) = 0;

    /**
     * @brief Copies the full RGBA8 Canvas after its pending drawing and clear.
     * @ownership Caller owns the image data.
     * @cost Synchronous GPU readback, with copy size proportional to Canvas area.
     */
    virtual image::ImageData* newImageData() = 0;

    /**
     * @brief Copy an HDR Canvas as linear RGBA16F without tone mapping.
     * @return Caller-owned ImageData, or nullptr when this Canvas is not HDR.
     * @ownership The caller owns the returned image data.
     * @cost Synchronous GPU readback, with copy size proportional to Canvas area.
     */
    virtual image::ImageData* newHDRImageData() { return nullptr; }

    /** @brief Draws this canvas into another canvas with a transform. */
    virtual void draw(Canvas* C, const glm::mat4& matrix) const = 0;
};

}  // namespace eve::graphics
