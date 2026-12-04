/* eve-test-policy:
{"schema":"evengine.test-policy","version":1,"default":"asset-files","module":"graphics"}
*/
#include <chrono>
#include <filesystem>
#include <fstream>
#include <future>
#include <thread>
#include "filesystem/Filesystem.h"
#include "graphics/TexturePagePackage.h"
#include "graphics/VirtualTextureStreaming.h"
#include "zeroerr/assert.h"
#include "zeroerr/unittest.h"
namespace test_texture_page_package {
TEST_CASE("graphics.texturePagePackage.validatesCookedPagesAndCorruption") {
    auto* fs = eve::filesystem::Filesystem::create();
    REQUIRE(fs != nullptr);
    const auto    source = std::filesystem::path(EVENGINE_SOURCE_DIR) / "test/assets/texture-pages/linear.evtp";
    std::ifstream input(source, std::ios::binary);
    REQUIRE(input.good());
    const std::string original((std::istreambuf_iterator<char>(input)), {});
    REQUIRE(original.size() > 20);
    const auto directory =
        std::filesystem::temp_directory_path() /
        ("eve-texture-pages-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directories(directory);
    struct Cleanup {
        eve::filesystem::Filesystem* fs;
        std::filesystem::path        path;
        ~Cleanup() {
            fs->unmountRealDirectory(path.string());
            std::error_code error;
            std::filesystem::remove_all(path, error);
        }
    } cleanup{fs, directory};
    auto write = [&](const char* name, const std::string& data) {
        std::ofstream output(directory / name, std::ios::binary);
        output.write(data.data(), static_cast<std::streamsize>(data.size()));
        return output.good();
    };
    REQUIRE(write("valid.evtp", original));
    auto broken = original;
    broken.back() ^= 1;
    REQUIRE(write("payload.evtp", broken));
    broken    = original;
    broken[0] = 'X';
    REQUIRE(write("header.evtp", broken));
    broken             = original;
    const auto feature = broken.find("\"requiredFeatures\":[]");
    REQUIRE(feature != std::string::npos);
    broken.replace(feature, 21, "\"requiredFeatures\":[\"x\"]");
    // The replacement adds three bytes to the JSON index, leaving payload-relative offsets intact.
    std::uint64_t indexBytes = 0;
    for (int i = 0; i < 8; ++i) indexBytes |= std::uint64_t(static_cast<unsigned char>(original[12 + i])) << (8 * i);
    indexBytes += 3;
    for (int i = 0; i < 8; ++i) broken[12 + i] = static_cast<char>((indexBytes >> (8 * i)) & 255);
    REQUIRE(write("feature.evtp", broken));
    REQUIRE(fs->mountRealDirectory(directory.string(), "texture-page-test", false));
    {
        auto package = eve::graphics::TexturePagePackage::open("texture-page-test/valid.evtp");
        REQUIRE(package.ok());
        CHECK_EQ(package.value()->width(), 8);
        CHECK_EQ(package.value()->height(), 8);
        auto page = package.value()->readPage(0, 1, 1);
        REQUIRE(page.ok());
        REQUIRE_EQ(page.value().size(), 144);
        CHECK_EQ(page.value()[0], 32);
        CHECK_EQ(page.value()[1], 64);
        CHECK_EQ(page.value()[2], 128);
        CHECK(!package.value()->readPage(0, 2, 0).ok());
        auto* reader         = package.value().get();
        auto  readRepeatedly = [reader]() {
            for (int i = 0; i < 128; ++i) {
                auto concurrent = reader->readPage(i % 4, 0, 0);
                if (!concurrent.ok() || concurrent.value()[0] != 32) return false;
            }
            return true;
        };
        auto worker = std::async(std::launch::async, readRepeatedly);
        CHECK(readRepeatedly());
        CHECK(worker.get());
    }
    {
        auto package = eve::graphics::TexturePagePackage::open("texture-page-test/payload.evtp");
        REQUIRE(package.ok());
        CHECK(!package.value()->readPage(3, 0, 0).ok());
    }
    {
        eve::graphics::VirtualTextureStreamingConfig config;
        config.blend.diskPackage          = "texture-page-test/valid.evtp";
        config.blend.residentPageCapacity = 2;
        config.maxDecodesPerUpdate        = 2;
        config.diskReadBudgetBytes        = 144;
        auto created                      = eve::graphics::VirtualTextureStreaming::create(config);
        REQUIRE(created.ok());
        auto stream = std::move(created).takeValue();
        REQUIRE(stream->initializePhysicalCache().ok());
        REQUIRE(stream->recordFeedback(0, 0, 0).ok());
        REQUIRE(stream->recordFeedback(1, 0, 0).ok());
        auto update = stream->update();
        REQUIRE(update.ok());
        CHECK(update.value().hostStagedDisk);
        CHECK(update.value().diskPayloadBytes <= 144);
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        while (stream->stats().pendingUploads == 0 && std::chrono::steady_clock::now() < deadline) {
            std::this_thread::yield();
            auto next = stream->update();
            REQUIRE(next.ok());
        }
        CHECK_EQ(stream->stats().pendingUploads, 1);
        CHECK_EQ(stream->stats().diskPayloadBytes, 144);
        CHECK_EQ(stream->stats().residentPages, 0);
        CHECK_EQ(stream->stats().pendingFeedback, 1);
    }
    {
        eve::graphics::VirtualTextureStreamingConfig config;
        config.blend.diskPackage   = "texture-page-test/valid.evtp";
        config.diskReadBudgetBytes = 143;
        auto created               = eve::graphics::VirtualTextureStreaming::create(config);
        REQUIRE(created.ok());
        CHECK(!created.value()->initializePhysicalCache().ok());
    }
    CHECK(!eve::graphics::TexturePagePackage::open("texture-page-test/header.evtp").ok());
    CHECK(!eve::graphics::TexturePagePackage::open("texture-page-test/feature.evtp").ok());
}
}  // namespace test_texture_page_package
