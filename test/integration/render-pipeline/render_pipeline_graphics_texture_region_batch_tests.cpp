// eve-test-policy: {"schema":"evengine.test-policy","version":1,"module":"graphics","default":"render-offscreen"}
#include "GraphicsParitySupport.h"
#include "zeroerr/unittest.h"

#include "graphics/Canvas.h"
#include "graphics/Graphics.h"
#include "graphics/Texture.h"
#include "image/ImageData.h"

#include <array>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <memory>
#include <vector>
#include "common/Value.h"

using namespace eve::graphics;
using namespace eve::graphics::parity_test;

TEST_CASE("graphics.textureRegionBatch.strideOverlapAndReadback") {
    Graphics* gfx = headlessGraphics();
    REQUIRE(gfx != nullptr);

    std::array<std::uint8_t, 4 * 4 * 4> blue{};
    for (std::size_t index = 0; index < blue.size(); index += 4) {
        blue[index + 2] = 255;
        blue[index + 3] = 255;
    }
    Texture* texture = gfx->newTexture(4, 4, blue.data());
    REQUIRE(texture != nullptr);

    // The first upload has a 16-byte source stride for 12 bytes of pixels.
    const std::array<std::uint8_t, 28> red = {
        255, 0, 0, 255, 255, 0, 0, 255, 255, 0, 0, 255, 19, 19, 19, 19, 255, 0, 0, 255, 255, 0, 0, 255, 255, 0, 0, 255,
    };
    const std::array<std::uint8_t, 16> green = {
        0, 255, 0, 255, 0, 255, 0, 255, 0, 255, 0, 255, 0, 255, 0, 255,
    };
    const TextureRegionUpload batch[] = {
        {0, 0, 3, 2, red, 16},
        {1, 1, 2, 2, green, 0},
    };
    REQUIRE(gfx->updateTextureRegions(texture, batch).ok());

    Canvas* canvas = gfx->newCanvas(64, 64);
    REQUIRE(canvas != nullptr);
    gfx->setCanvas(canvas);
    gfx->drawTexturedRect(texture, 0.f, 0.f, 64.f, 64.f, Color(1.f));
    gfx->setCanvas();
    std::unique_ptr<eve::image::ImageData> image(canvas->newImageData());
    REQUIRE(image != nullptr);
    const auto* redPixel = pixel(*image, 8, 8);
    CHECK(redPixel[0] > 247);
    CHECK(redPixel[1] < 8);
    CHECK(redPixel[2] < 8);
    const auto* greenPixel = pixel(*image, 24, 24);
    CHECK(greenPixel[0] < 8);
    CHECK(greenPixel[1] > 247);
    CHECK(greenPixel[2] < 8);
    const auto* bluePixel = pixel(*image, 56, 56);
    CHECK(bluePixel[0] < 8);
    CHECK(bluePixel[1] < 8);
    CHECK(bluePixel[2] > 247);
}

TEST_CASE("graphics.textureRegionBatch.boundedStagingAndOverflow") {
    Graphics* gfx = headlessGraphics();
    REQUIRE(gfx != nullptr);
    constexpr int             width  = 1024;
    constexpr int             height = 1025;
    std::vector<std::uint8_t> source(std::size_t(width) * height * 4, 255);
    const auto                before  = gfx->getMemoryStats();
    Texture*                  texture = gfx->newTexture(width, height, source.data());
    REQUIRE(texture != nullptr);
    const auto created = gfx->getMemoryStats();
    if (created.uploadCountersAvailable) {
        CHECK(created.uploadStagingPeakBytes <= 4u * 1024u * 1024u);
        CHECK(created.uploadBatches >= before.uploadBatches + 2);
    }
    for (std::size_t index = 0; index < source.size(); index += 4) {
        source[index]     = 0;
        source[index + 1] = 0;
    }
    const TextureRegionUpload upload{0, 0, width, height, source, 0};
    REQUIRE(gfx->updateTextureRegions(texture, std::span(&upload, 1)).ok());
    const auto updated = gfx->getMemoryStats();
    if (updated.uploadCountersAvailable) {
        CHECK(updated.uploadBytes == created.uploadBytes + source.size());
        CHECK(updated.uploadBatches == created.uploadBatches + 2);
        CHECK(updated.uploadStagingPeakBytes <= 4u * 1024u * 1024u);
    }
    const TextureRegionUpload overflow{0, 0, 1, 3, source, std::numeric_limits<std::size_t>::max()};
    CHECK(!gfx->updateTextureRegions(texture, std::span(&overflow, 1)).ok());
    CHECK(gfx->getMemoryStats().uploadBatches == updated.uploadBatches);
    Canvas* canvas = gfx->newCanvas(64, 64);
    REQUIRE(canvas != nullptr);
    gfx->setCanvas(canvas);
    gfx->drawTexturedRect(texture, 0.f, 0.f, 64.f, 64.f, Color(1.f));
    gfx->setCanvas();
    std::unique_ptr<eve::image::ImageData> image(canvas->newImageData());
    REQUIRE(image != nullptr);
    for (int y : {0, 32, 63}) {
        const auto* color = pixel(*image, 32, y);
        CHECK(color[0] < 8);
        CHECK(color[1] < 8);
        CHECK(color[2] > 247);
    }
    auto json = gfx->getMemoryStatsJson();
    REQUIRE(json.ok());
    std::printf("graphics.memory.snapshot=%s\n", json.value().c_str());
    auto snapshot = eve::Value::fromJson(json.value());
    REQUIRE(snapshot.ok());
    REQUIRE(snapshot.value().find("schema") != nullptr);
    CHECK(snapshot.value().find("schema")->asString() == "eve.memory-snapshot");
    CHECK(snapshot.value().find("version")->asInt() == 1);
}

TEST_CASE("graphics.memory.ordinaryGBufferDoesNotAllocateVisibility") {
    Graphics* gfx = headlessGraphics();
    REQUIRE(gfx != nullptr);
    for (int size : {32, 64, 32}) {
        gfx->beginGBufferPass(size, size);
        gfx->endGBufferPass();
        std::unique_ptr<eve::image::ImageData> image(gfx->readGBufferToImageData("normal"));
        REQUIRE(image != nullptr);
        const auto stats = gfx->getMemoryStats();
        if (stats.gbufferCountersAvailable) {
            CHECK(stats.gbufferBytes == std::uint64_t(size) * size * 28u * 2u);
            CHECK(stats.visibilityBytes == 0);
        }
    }
}

TEST_CASE("graphics.textureRegionBatch.disjointRegionsShareSubmission") {
    auto* gfx = headlessGraphics();
    REQUIRE(gfx != nullptr);
    std::array<std::uint8_t, 64 * 4> initial{};
    auto*                            texture = gfx->newTexture(8, 8, initial.data());
    REQUIRE(texture != nullptr);
    const std::array<std::uint8_t, 4> red{255, 0, 0, 255};
    std::vector<TextureRegionUpload>  regions;
    for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 8; ++x) regions.push_back({x, y, 1, 1, red, 0});
    const auto before = gfx->getMemoryStats();
    REQUIRE(gfx->updateTextureRegions(texture, regions).ok());
    const auto after = gfx->getMemoryStats();
    if (after.uploadCountersAvailable) {
        CHECK(after.uploadBatches == before.uploadBatches + 1);
        CHECK(after.uploadBytes == before.uploadBytes + 256);
    }
    REQUIRE(gfx->releaseTexture(texture));
    delete texture;
}
