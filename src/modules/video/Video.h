#pragma once

#include "common/Module.h"

#include <memory>
#include <string_view>

namespace eve::filesystem {
class Filesystem;
}
namespace eve::video {
class VideoPlayer;

/** @brief Script factory for independently owned video players; no per-frame module state. */
class EVENGINE_API_BACKENDS Video : public Module {
public:
    Module_REG(Video);
    /**
     * @brief Read a VFS clip and admit an independently owned CPU player.
     * @param filesystem Borrowed for this synchronous read only; never retained.
     * @param path Nonempty UTF-8 VFS path, borrowed for the call only.
     * @return Unique player or structured read/decode failure; no partially published player.
     * @thread Filesystem/VM owner thread. No callbacks or reentry.
     * @cost Whole-file read and linear stream probe plus first-frame decoding; use at setup.
     */
    [[nodiscard]] Result<std::unique_ptr<VideoPlayer>> openFile(filesystem::Filesystem& filesystem,
                                                                std::string_view        path);
};
}  // namespace eve::video
