#pragma once
#include "common/Export.h"


#include "common/Module.h"
#include "font/FontData.h"

#include <string>

namespace eve {
class Data;

namespace font {

/**
 * @brief Resource module for decoding TrueType / OpenType fonts via FreeType.
 * Produces FontData (CPU metrics + glyph raster); GPU upload/draw is graphics'.
 */
class EVENGINE_API_BACKENDS Font : public Module {
public:
    Module_REG(Font);

    /** @brief Font. */
    Font();
    /** @brief Font. */
    ~Font() override;

    /**
     * @brief Decode a font from in-memory bytes at the given pixel size.
     * @param data Encoded font bytes (e.g. FileData / ByteData).
     * @param size Pixel height (default 16).
     * @return Caller-owned face with its own copy of the input bytes.
     * @throws eve::Exception Invalid bytes or pixel size.
     */
    FontData *newFontData(Data *data, int size = 16);

    /**
     * @brief Borrow a font from the VFS resource cache at the given pixel size.
     * @param path VFS font file path.
     * @param size Pixel height (default 16).
     * @return Cache-owned face for this path and size, refreshed in place on reload.
     * @throws eve::Exception Missing or invalid font file or pixel size.
     */
    FontData *newFontDataFromFile(std::string path, int size = 16);
};

}  // namespace font
}  // namespace eve
