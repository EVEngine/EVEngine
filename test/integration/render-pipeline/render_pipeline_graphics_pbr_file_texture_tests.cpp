// clang-format off
/* eve-test-policy:
{
  "schema": "evengine.test-policy",
  "version": 1,
  "default": "render-window",
  "module": "graphics"
}
*/
// clang-format on

#include <cstring>
#include <memory>
#include "filesystem/FileData.h"
#include "filesystem/Filesystem.h"
#include "graphics/Graphics.h"
#include "graphics/PbrSurface.h"
#include "graphics/Texture.h"
#include "image/Image.h"
#include "image/ImageData.h"
#include "window/Window.h"
#include "zeroerr/assert.h"
#include "zeroerr/unittest.h"

TEST_CASE("graphics.pbr.fileTextureBecomesResidentBeforeFirstFrame") {
    auto*                       window = eve::window::Window::create();
    auto*                       gfx    = eve::graphics::Graphics::create();
    eve::window::WindowSettings settings;
    settings.width  = 160;
    settings.height = 120;
    REQUIRE(window->setWindowSettings(settings));
    auto* fs = eve::filesystem::Filesystem::create();
    REQUIRE(fs->setIdentity("evengine_pbr_file_texture_first_frame", true));
    REQUIRE(fs->setupWriteDirectory());
    REQUIRE(eve::image::Image::create() != nullptr);
    eve::image::ImageData pixels(2, 2, "RGBA8");
    std::memset(pixels.getData(), 255, 16);
    const char*                                filename = "pbr_first_frame.png";
    std::unique_ptr<eve::filesystem::FileData> encoded(
        pixels.encode(medialoader::FormatHandler::ENCODED_PNG, filename, true));
    REQUIRE(encoded != nullptr);
    auto requested = gfx->requestFileTexture(filename);
    REQUIRE(requested.ok());
    auto* texture = &requested.value().get();
    REQUIRE(texture->hasDeferredFilePixels());
    REQUIRE(texture->gpuHandle == nullptr);

    eve::graphics::PbrSurface surface;
    surface.textures[std::size_t(eve::graphics::PbrTextureSlot::BaseColor)].texture = texture;
    // RenderSystem3D binds material surfaces before opening its first 3D pass.
    REQUIRE(gfx->setMesh3DPbrSurface(&surface).ok());
    REQUIRE(!texture->hasDeferredFilePixels());
    REQUIRE(texture->gpuHandle != nullptr);
    REQUIRE(gfx->setMesh3DPbrSurface(nullptr).ok());

    eve::graphics::Texture invalid;
    surface.textures[std::size_t(eve::graphics::PbrTextureSlot::BaseColor)].texture = &invalid;
    REQUIRE(!gfx->setMesh3DPbrSurface(&surface).ok());
    gfx->begin3DFrame();
    gfx->present();
}
