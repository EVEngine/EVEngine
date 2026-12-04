#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
#include "common/Export.h"
#include "common/Result.h"

namespace eve::graphics {
/** @brief Validated immutable disk package; reads one bounded RGBA8 page at a time.
 * @ownership Owns its file handle; no source pixels retained.
 * @thread Concurrent page reads serialize internally; immutable metadata is safe to read.
 * @reentrancy Does not invoke callbacks.
 */
class EVENGINE_API_BACKENDS TexturePagePackage {
public:
    /** @brief Validate index and retain the file without loading page payloads.
     * @param path Mounted VFS path, copied by the file implementation.
     * @return Owned package, or structured open/format/unsupported diagnostic.
     * @thread Filesystem owner thread during stream preparation; no callbacks.
     * @cost Bounded by the index byte limit, amortized per stream preparation.
     */
    [[nodiscard]] static Result<std::unique_ptr<TexturePagePackage>> open(const std::string& path);
    /** @brief Release the retained file. */
    ~TexturePagePackage();
    /** @brief Packages have unique file-position ownership and cannot be copied. */
    TexturePagePackage(const TexturePagePackage&) = delete;
    /** @brief Packages cannot share mutable file-position state by assignment. */
    TexturePagePackage& operator=(const TexturePagePackage&) = delete;
    /** @brief Read and checksum one page; returned bytes own their storage.
     * @param mip Zero-based mip level. @param x Page column. @param y Page row.
     * @return Owned RGBA8 page including border, or read/range/checksum diagnostic.
     * @thread Concurrent reads may block on the internal file lock; owner keeps the mounted filesystem alive.
     * @cost One bounded disk read and checksum, amortized per requested page.
     */
    [[nodiscard]] Result<std::vector<std::uint8_t>> readPage(int mip, int x, int y);
    /** @brief Original width. */
    int width() const;
    /** @brief Original height. */
    int height() const;
    /** @brief Interior page extent. */
    int tileSize() const;
    /** @brief Border extent. */
    int borderSize() const;

private:
    struct Impl;
    explicit TexturePagePackage(std::unique_ptr<Impl> impl);
    std::unique_ptr<Impl> impl_;
};
}  // namespace eve::graphics
