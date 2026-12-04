/* eve-test-policy:
{"schema":"evengine.test-policy","version":1,"default":"render-window","module":"graphics","modules":["graphics","window","filesystem"]}
*/
#include <cstdio>
#include <simplesquirrel/simplesquirrel.hpp>
#include <thread>
#include "Fixtures.h"
#include "common/Capability.h"
#include "common/GpuInfo.h"
#include "filesystem/Filesystem.h"
#include "graphics/Canvas.h"
#include "graphics/Material.h"
#include "graphics/Texture.h"
#include "image/ImageData.h"
#include "zeroerr/unittest.h"

TEST_CASE("graphics.texturePagePackage.materialClearAndFailedReplacement") {
    GfxFixture fixture;
    if (auto* info = eve::cap::query<eve::caps::IGpuInfo>())
        std::printf("Disk stream GPU: %s (%s)\n", info->gpuName().c_str(), info->gpuDeviceType().c_str());
    auto*      fs     = eve::filesystem::Filesystem::create();
    const auto source = std::filesystem::path(EVENGINE_SOURCE_DIR) / "test/assets/texture-pages";
    REQUIRE(fs->mountRealDirectory(source.string(), "disk-lifetime", false));
    struct Unmount {
        eve::filesystem::Filesystem* fs;
        std::string                  source;
        ~Unmount() { fs->unmountRealDirectory(source); }
    } unmount{fs, source.string()};
    eve::graphics::VirtualTextureStreamingConfig config;
    config.blend.diskPackage          = "disk-lifetime/colors.evtp";
    config.blend.residentPageCapacity = 1;
    config.maxDecodesPerUpdate        = 1;
    config.diskReadBudgetBytes        = 144;
    {
        eve::graphics::Material scriptMaterial;
        ssq::VM                 vm(1024);
        auto                    table = vm.addTable("eve");
        fixture.gfx->expose(table);
        vm.addFunc("testMaterial", [&]() { return &scriptMaterial; });
        vm.run(vm.compileSource(R"(
            local material = testMaterial();
            assert(!material.enableDiskVirtualTexture("", 1, 1, 1, 1).ok);
            assert(material.enableDiskVirtualTexture("disk-lifetime/colors.evtp", 1, 1, 1, 1).ok);
            assert(material.requestVirtualTexturePage(0, 0).ok);
            assert(!material.requestVirtualTexturePage(9, 0).ok);
            assert(material.prepareDiskVirtualTexture().ok);
            material.clearVirtualTexture();
        )"));
    }
    eve::graphics::Material material;
    auto                    readTexture = [&](eve::graphics::Texture* texture) {
        auto* canvas = fixture.gfx->newCanvas(texture->getWidth(), texture->getHeight());
        REQUIRE(canvas != nullptr);
        fixture.gfx->setCanvas(canvas);
        fixture.gfx->clear(eve::graphics::Color(0.f), std::nullopt, std::nullopt);
        fixture.gfx->drawTexturedRect(texture, 0.f, 0.f, float(texture->getWidth()), float(texture->getHeight()),
                                      eve::graphics::Color(1.f));
        fixture.gfx->setCanvas(nullptr);
        std::unique_ptr<eve::image::ImageData> result(canvas->newImageData());
        delete canvas;
        return result;
    };
    for (int iteration = 0; iteration < 8; ++iteration) {
        REQUIRE(material.enableVirtualTexture(config).ok());
        REQUIRE(material.prepareDiskVirtualTexture(*fixture.gfx).ok());
        auto* published = material.pbrSurface().textures[0].texture;
        REQUIRE(published != nullptr);
        auto rejected               = config;
        rejected.diskGpuBudgetBytes = 1;
        CHECK(!material.enableVirtualTexture(rejected).ok());
        CHECK(material.pbrSurface().textures[0].texture == published);
        for (int requested = 0; requested < 2; ++requested) {
            auto* oldTable = material.getHeightTexture();
            REQUIRE(material.requestVirtualTexturePage(requested, 0).ok());
            const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
            while (material.getHeightTexture() == oldTable && std::chrono::steady_clock::now() < deadline) {
                REQUIRE(material.prepareDiskVirtualTexture(*fixture.gfx).ok());
                std::this_thread::yield();
            }
            REQUIRE(material.getHeightTexture() != oldTable);
            auto table = readTexture(material.getHeightTexture());
            REQUIRE(table != nullptr);
            const auto* entries = static_cast<const unsigned char*>(table->getData());
            CHECK_EQ(entries[requested * 4 + 2], 255);
            CHECK_EQ(entries[(1 - requested) * 4 + 2], 0);
            auto atlas = readTexture(material.pbrSurface().textures[0].texture);
            REQUIRE(atlas != nullptr);
            const int   px     = int(float(entries[requested * 4]) / 255.f * float(atlas->getWidth()));
            const int   py     = int(float(entries[requested * 4 + 1]) / 255.f * float(atlas->getHeight()));
            const auto* pixels = static_cast<const unsigned char*>(atlas->getData());
            CHECK(pixels[(py * atlas->getWidth() + px) * 4 + requested] > 240);
            CHECK(pixels[(py * atlas->getWidth() + px) * 4 + 1 - requested] < 15);
        }
        material.clearVirtualTexture();
        CHECK(material.pbrSurface().textures[0].texture == nullptr);
        CHECK(material.pbrSurface().textures[2].texture == nullptr);
        CHECK(material.getHeightTexture() == nullptr);
        CHECK(material.virtualTextureMode() == eve::graphics::MaterialVirtualTextureMode::Conventional);
        fixture.gfx->present();
        REQUIRE(material.bind(*fixture.gfx).ok());
    }
}
