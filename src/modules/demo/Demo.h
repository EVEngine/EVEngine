#pragma once

#include "common/Module.h"

#include <string>

namespace eve::graphics {
class Graphics;
class Texture;
}

namespace eve::sound {
class SoundData;
}

namespace eve::demo {

/**
 * @brief Optional demo-only helpers (procedural SFX / planet albedo).
 * Built only when EVENGINE_BUILD_DEMO=ON; other games need not link or compile this.
 */
class Demo : public Module {
public:
    Module_REG(Demo);

    /** @brief Constructs a Demo. */
    Demo();
    /** @brief Releases Demo resources. */
    ~Demo() override;

    /**
     * @brief Generate procedural PCM for one demo cue.
     * @param kind One of music, shoot, explode or hit.
     * @return Newly allocated decoded PCM, owned by the native caller or the script VM.
     * @throws eve::Exception for an unknown cue name.
     * @cost Synthesizes every PCM sample. Prepare once for repeated playback.
     */
    [[nodiscard]] sound::SoundData *newSound(const std::string &kind);

    /**
     * @brief Generate and upload an equirectangular planet albedo.
     * @param gfx Graphics owner borrowed during the upload.
     * @return Texture borrowed from Graphics until its release or Graphics teardown.
     * @ownership Graphics owns the texture and the caller must not delete it.
     * @thread Call on the Graphics owner thread.
     * @cost Generates and uploads the whole image. Reuse the texture for repeated draws.
     */
    [[nodiscard]] graphics::Texture *newPlanetTexture(graphics::Graphics *gfx);
};

}  // namespace eve::demo
