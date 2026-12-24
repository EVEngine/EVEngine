#pragma once
#include "common/Export.h"


#include "common/Resource.h"

#include <cstdint>
#include <string>
#include <vector>

struct FT_FaceRec_;
typedef struct FT_FaceRec_ *FT_Face;

namespace eve {
namespace image {
class ImageData;
}

namespace font {

/**
 * @brief CPU-side decoded font face (FreeType FT_Face + owned font bytes).
 * Does not upload to GPU — rasterize glyphs to ImageData for graphics::Texture.
 */
class EVENGINE_API_BACKENDS FontData : public Resource {
public:
    /** @brief 从字体字节创建指定像素尺寸的字体面。 */
    FontData(std::vector<uint8_t> bytes, int pixelSize, std::string uri = "");
    /** @brief Font data. */
    ~FontData() override;

    /** @brief 字号 / 度量信息。 */
    int getSize() const;
    /** @brief Returns the ascent. */
    float getAscent() const;
    /** @brief Returns the descent. */
    float getDescent() const;
    /** @brief Returns the line height. */
    float getLineHeight() const;
    /** @brief Returns the baseline. */
    float getBaseline() const;

    /** @brief 字体元信息。 */
    std::string getFamilyName() const;
    /** @brief Returns the style name. */
    std::string getStyleName() const;
    /** @brief Returns the glyph count. */
    int getGlyphCount() const;

    /** @brief 字形 / 文本测量。 */
    bool hasGlyph(int codepoint) const;
    /** @brief True when glyphs. */
    bool hasGlyphs(std::string text) const;
    /** @brief Returns the width. */
    float getWidth(std::string text) const;
    /** @brief Returns the kerning. */
    float getKerning(int leftCodepoint, int rightCodepoint) const;

    /**
     * @brief Swap decoded face payloads during cache reload.
     * @param replacement Decoded FontData replacement.
     * @throws eve::Exception Replacement has a different resource type.
     */
    void adopt(eve::Resource &replacement) override;

    /** @brief 单字形度量（像素）。 */
    int getGlyphWidth(int codepoint) const;
    /** @brief Returns the glyph height. */
    int getGlyphHeight(int codepoint) const;
    /** @brief Returns the glyph bearing x. */
    int getGlyphBearingX(int codepoint) const;
    /** @brief Returns the glyph bearing y. */
    int getGlyphBearingY(int codepoint) const;
    /** @brief Returns the glyph advance. */
    int getGlyphAdvance(int codepoint) const;

    /**
     * @brief Rasterize one glyph to RGBA8 ImageData (RGB white, A from FreeType gray).
     * @param codepoint Unicode codepoint to rasterize.
     * @return Caller-owned image, which may be empty when FreeType has no bitmap.
     */
    image::ImageData *newGlyphImageData(int codepoint);

private:
    struct GlyphCache {
        int width = 0;
        int height = 0;
        int bearingX = 0;
        int bearingY = 0;
        int advance = 0;
        bool loaded = false;
        bool empty = true;
    };

    const GlyphCache &ensureGlyph(int codepoint) const;
    unsigned int glyphIndex(int codepoint) const;

    std::vector<uint8_t> bytes;
    FT_Face face = nullptr;
    int pixelSize = 16;
    mutable std::vector<GlyphCache> glyphCache;  // indexed by glyph index
};

}  // namespace font
}  // namespace eve
