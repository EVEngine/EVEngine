#include "pixelworld/graphics/PixelWorldGraphics.h"

#include "common/Exception.h"
#include "common/SquirrelOwnership.h"
#include "common/Subscription.h"
#include "graphics/Graphics.h"
#include "graphics/Texture.h"
#include "graphics/TextureSampler.h"
#include "pixelworld/PixelWorld.h"
#include "pixelworld/PixelWorldControl.h"

#include <simplesquirrel/simplesquirrel.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <functional>
#include <limits>
#include <utility>
#include <vector>

namespace eve::pixelworld_graphics {

namespace {

using Rgba = std::array<std::uint8_t, 4>;

Rgba color(const pixelworld::PixelWorld& world, pixelworld::MaterialId material) noexcept {
    const std::uint32_t rgba = world.materialDisplayRgba(material);
    return {std::uint8_t(rgba >> 24U), std::uint8_t(rgba >> 16U),
            std::uint8_t(rgba >> 8U), std::uint8_t(rgba)};
}

int chunkCoordinate(std::int64_t coordinate) noexcept {
    constexpr int chunkSize = pixelworld::kPixelChunkSize;
    const auto    quotient  = coordinate / chunkSize;
    return static_cast<int>(quotient - (coordinate % chunkSize < 0 ? 1 : 0));
}

}  // namespace

struct PixelWorldAtlasRenderer::Impl {
    int originX = 0;
    int originY = 0;
    int width = 0;
    int height = 0;
    std::vector<std::uint8_t> rgba;
    graphics::Graphics*        textureOwner = nullptr;
    graphics::Texture* texture = nullptr;
    eve::Subscription          textureRetirement;
    pixelworld::PixelWorldLink renderedWorld;
    std::uint64_t renderedRevision = 0;
    std::uint64_t totalUploadedChunks = 0;
    std::uint64_t uploadCount = 0;
    bool initialized = false;
    bool                       cpuAtlasNeedsRebuild = false;

    ~Impl() { releaseTexture(); }

    void releaseTexture() noexcept {
        textureRetirement.dispose();
        auto* owner  = std::exchange(textureOwner, nullptr);
        auto* handle = std::exchange(texture, nullptr);
        if (!owner || !handle) return;
        try {
            if (owner->releaseTexture(handle)) delete handle;
        } catch (...) {
            std::fputs("PixelWorld atlas texture release failed\n", stderr);
        }
    }
};

PixelWorldAtlasRenderer::PixelWorldAtlasRenderer(int originX, int originY, int width, int height)
    : impl_(std::make_unique<Impl>()) {
    if (width <= 0 || height <= 0 || width > 8192 || height > 8192)
        throw eve::Exception("PixelWorld atlas size must be within 1..8192");
    impl_->originX = originX;
    impl_->originY = originY;
    impl_->width = width;
    impl_->height = height;
    impl_->rgba.resize(std::size_t(width) * std::size_t(height) * 4U, 0);
}

PixelWorldAtlasRenderer::~PixelWorldAtlasRenderer() = default;
PixelWorldAtlasRenderer::PixelWorldAtlasRenderer(PixelWorldAtlasRenderer&&) noexcept = default;
PixelWorldAtlasRenderer& PixelWorldAtlasRenderer::operator=(PixelWorldAtlasRenderer&&) noexcept = default;

int PixelWorldAtlasRenderer::sync(pixelworld::PixelWorld* world, graphics::Graphics* graphics) {
    if (!world || !graphics) throw eve::Exception("PixelWorldAtlasRenderer::sync requires world and graphics");

    const bool        creatingTexture = graphics != impl_->textureOwner;
    eve::Subscription nextRetirement;
    if (creatingTexture) {
        auto observed = graphics->onResourcesRetiring([storage = impl_.get(), graphics] {
            if (storage->textureOwner != graphics) return;
            storage->textureOwner = nullptr;
            storage->texture      = nullptr;
            storage->textureRetirement.dispose();
        });
        if (!observed.ok())
            throw eve::Exception("PixelWorld atlas requires live Graphics resources: %s",
                                 observed.status().describe().c_str());
        nextRetirement = std::move(observed).takeValue();
    }
    const auto          worldLink     = world->worldLink();
    const std::uint64_t worldRevision = world->revision();
    const bool          needsReset =
        impl_->cpuAtlasNeedsRebuild ||
        (impl_->initialized && (worldLink != impl_->renderedWorld || worldRevision < impl_->renderedRevision));
    if (needsReset) {
        impl_->cpuAtlasNeedsRebuild = true;
        std::fill(impl_->rgba.begin(), impl_->rgba.end(), std::uint8_t(0));
    }

    auto chunks = world->snapshotChangedChunks(impl_->initialized && !needsReset ? impl_->renderedRevision : 0);
    if (impl_->initialized && !needsReset && !creatingTexture && chunks.empty()) {
        impl_->renderedRevision = worldRevision;
        return 0;
    }

    struct DirtyRect {
        int x;
        int y;
        int width;
        int height;
    };
    std::vector<DirtyRect> dirtyRects;
    dirtyRects.reserve(chunks.size());
    for (const auto& chunk : chunks) {
        const auto chunkOriginX = std::int64_t(chunk.x) * pixelworld::kPixelChunkSize;
        const auto chunkOriginY = std::int64_t(chunk.y) * pixelworld::kPixelChunkSize;
        const auto minX         = std::max(chunkOriginX, std::int64_t(impl_->originX));
        const auto minY         = std::max(chunkOriginY, std::int64_t(impl_->originY));
        const auto maxX =
            std::min(chunkOriginX + pixelworld::kPixelChunkSize, std::int64_t(impl_->originX) + impl_->width);
        const auto maxY =
            std::min(chunkOriginY + pixelworld::kPixelChunkSize, std::int64_t(impl_->originY) + impl_->height);
        if (minX >= maxX || minY >= maxY) continue;
        impl_->cpuAtlasNeedsRebuild = true;
        for (auto worldY = minY; worldY < maxY; ++worldY) {
            for (auto worldX = minX; worldX < maxX; ++worldX) {
                const auto        chunkX = worldX - chunkOriginX;
                const auto        chunkY = worldY - chunkOriginY;
                const Rgba pixel = chunk.removed
                                       ? Rgba{0, 0, 0, 0}
                                       : color(*world, chunk.cells[std::size_t(chunkY) *
                                                                      pixelworld::kPixelChunkSize +
                                                                  std::size_t(chunkX)]
                                                           .material);
                const std::size_t atlasOffset =
                    (std::size_t(worldY - impl_->originY) * std::size_t(impl_->width) +
                     std::size_t(worldX - impl_->originX)) * 4U;
                std::copy(pixel.begin(), pixel.end(), impl_->rgba.begin() + std::ptrdiff_t(atlasOffset));
            }
        }
        dirtyRects.push_back({static_cast<int>(minX - impl_->originX), static_cast<int>(minY - impl_->originY),
                              static_cast<int>(maxX - minX), static_cast<int>(maxY - minY)});
    }

    if (creatingTexture) {
        const graphics::TextureCreateInfo info{graphics::TextureSampler::nearest()};
        auto* texture = graphics->newTexture(impl_->width, impl_->height, impl_->rgba.data(), info);
        if (!texture) throw eve::Exception("PixelWorld atlas texture creation failed");
        impl_->releaseTexture();
        impl_->textureOwner      = graphics;
        impl_->texture           = texture;
        impl_->textureRetirement = std::move(nextRetirement);
    } else if (needsReset) {
        auto uploaded = graphics->updateTextureRegion(impl_->texture, 0, 0, impl_->width, impl_->height, impl_->rgba);
        if (!uploaded.ok())
            throw eve::Exception("PixelWorld atlas reset upload failed: %s", uploaded.status().describe().c_str());
    } else if (!dirtyRects.empty()) {
        const std::size_t atlasStride = std::size_t(impl_->width) * 4U;
        std::vector<graphics::TextureRegionUpload> uploads;
        uploads.reserve(dirtyRects.size());
        for (const DirtyRect rect : dirtyRects) {
            const std::size_t offset =
                std::size_t(rect.y) * atlasStride + std::size_t(rect.x) * 4U;
            uploads.push_back({rect.x, rect.y, rect.width, rect.height,
                               std::span<const std::uint8_t>(impl_->rgba).subspan(offset),
                               atlasStride});
        }
        auto uploaded = graphics->updateTextureRegions(impl_->texture, uploads);
        if (!uploaded.ok())
            throw eve::Exception("PixelWorld dirty chunk upload failed: %s", uploaded.status().describe().c_str());
    }
    impl_->cpuAtlasNeedsRebuild = false;
    impl_->initialized = true;
    impl_->renderedWorld        = worldLink;
    impl_->renderedRevision = worldRevision;
    impl_->totalUploadedChunks += dirtyRects.size();
    if (creatingTexture || needsReset || !dirtyRects.empty()) ++impl_->uploadCount;
    return int(dirtyRects.size());
}

int PixelWorldAtlasRenderer::drawDiagnostics(pixelworld::PixelWorld* world,
                                             graphics::Graphics* graphics, float scale) {
    const auto maxSpan = float(std::max(impl_->width, impl_->height) + pixelworld::kPixelChunkSize);
    if (!world || !graphics || !std::isfinite(scale) || scale <= 0.0F ||
        scale > (std::numeric_limits<float>::max)() / maxSpan)
        throw eve::Exception(
            "PixelWorldAtlasRenderer::drawDiagnostics requires world, graphics and a finite scaled region");
    const int  minChunkX   = chunkCoordinate(impl_->originX);
    const int  minChunkY   = chunkCoordinate(impl_->originY);
    const int  maxChunkX   = chunkCoordinate(std::int64_t(impl_->originX) + impl_->width - 1);
    const int  maxChunkY   = chunkCoordinate(std::int64_t(impl_->originY) + impl_->height - 1);
    const auto diagnostics = world->chunkDiagnostics({minChunkX, minChunkY, maxChunkX, maxChunkY})
                                 .expect("PixelWorld diagnostic overlay region is bounded");
    for (const auto& chunk : diagnostics) {
        const float x     = float(std::int64_t(chunk.x) * pixelworld::kPixelChunkSize - impl_->originX) * scale;
        const float y     = float(std::int64_t(chunk.y) * pixelworld::kPixelChunkSize - impl_->originY) * scale;
        const float size = float(pixelworld::kPixelChunkSize) * scale;
        const float heat = std::clamp((float(chunk.maximumTemperature) - 20.0F) / 1000.0F,
                                      0.0F, 1.0F);
        const float red = heat;
        const float green = chunk.active ? 0.95F : 0.25F;
        const float blue = chunk.active ? 0.25F : 0.95F;
        graphics->drawSolidRectRGBA(x, y, size, 1.0F, red, green, blue, 0.9F);
        graphics->drawSolidRectRGBA(x, y + size - 1.0F, size, 1.0F, red, green, blue, 0.9F);
        graphics->drawSolidRectRGBA(x, y, 1.0F, size, red, green, blue, 0.9F);
        graphics->drawSolidRectRGBA(x + size - 1.0F, y, 1.0F, size, red, green, blue, 0.9F);
    }

    const auto samples = pixelworld::pixelWorldControlService()
                             .performanceSamples(world->worldLink().world, 60)
                             .expect("live PixelWorld has performance samples");
    constexpr float graphWidth = 124.0F;
    constexpr float graphHeight = 42.0F;
    const float graphX = float(impl_->width) * scale - graphWidth - 8.0F;
    const float graphY = 8.0F;
    graphics->drawSolidRectRGBA(graphX, graphY, graphWidth, graphHeight,
                                0.015F, 0.02F, 0.035F, 0.82F);
    std::uint64_t maximum = 1;
    for (const auto& sample : samples) maximum = std::max(maximum, sample.elapsedMicroseconds);
    const float barWidth = 2.0F;
    const std::size_t visible = std::min<std::size_t>(samples.size(), 60);
    for (std::size_t index = 0; index < visible; ++index) {
        const auto& sample = samples[samples.size() - visible + index];
        const float height = std::max(1.0F, float(sample.elapsedMicroseconds) / float(maximum) *
                                               (graphHeight - 6.0F));
        graphics->drawSolidRectRGBA(graphX + 2.0F + float(index) * barWidth,
                                    graphY + graphHeight - 2.0F - height,
                                    1.0F, height, 0.25F, 0.9F, 1.0F, 0.95F);
    }
    return int(diagnostics.size());
}

graphics::Texture* PixelWorldAtlasRenderer::texture() const noexcept { return impl_->texture; }
int PixelWorldAtlasRenderer::originX() const noexcept { return impl_->originX; }
int PixelWorldAtlasRenderer::originY() const noexcept { return impl_->originY; }
int PixelWorldAtlasRenderer::width() const noexcept { return impl_->width; }
int PixelWorldAtlasRenderer::height() const noexcept { return impl_->height; }
std::uint64_t PixelWorldAtlasRenderer::renderedRevision() const noexcept { return impl_->renderedRevision; }
std::uint64_t PixelWorldAtlasRenderer::totalUploadedChunks() const noexcept { return impl_->totalUploadedChunks; }
std::uint64_t PixelWorldAtlasRenderer::uploadCount() const noexcept { return impl_->uploadCount; }

Module_IMPL(PixelWorldGraphics, new PixelWorldGraphics());

PixelWorldAtlasRenderer* PixelWorldGraphics::newRenderer(int originX, int originY, int width, int height) {
    return new PixelWorldAtlasRenderer(originX, originY, width, height);
}

void PixelWorldGraphics::expose(ssq::Table& table) {
    auto module   = table.addClass(name, PixelWorldGraphics::create, false);
    auto renderer = table.addClass<PixelWorldAtlasRenderer>(
        "PixelWorldAtlasRenderer",
        std::function<PixelWorldAtlasRenderer*()>([]() -> PixelWorldAtlasRenderer* { return nullptr; }),
        true);
    renderer.addFunc("sync", &PixelWorldAtlasRenderer::sync);
    renderer.addFunc("drawDiagnostics", &PixelWorldAtlasRenderer::drawDiagnostics);
    renderer.addFunc("getTexture", [](PixelWorldAtlasRenderer* self) { return self->texture(); });
    renderer.addFunc("getOriginX", [](PixelWorldAtlasRenderer* self) { return self->originX(); });
    renderer.addFunc("getOriginY", [](PixelWorldAtlasRenderer* self) { return self->originY(); });
    renderer.addFunc("getWidth", [](PixelWorldAtlasRenderer* self) { return self->width(); });
    renderer.addFunc("getHeight", [](PixelWorldAtlasRenderer* self) { return self->height(); });
    renderer.addFunc("getRenderedRevision", [](PixelWorldAtlasRenderer* self) {
        return std::int64_t(self->renderedRevision());
    });
    renderer.addFunc("getTotalUploadedChunks", [](PixelWorldAtlasRenderer* self) {
        return std::int64_t(self->totalUploadedChunks());
    });
    renderer.addFunc("getUploadCount", [](PixelWorldAtlasRenderer* self) {
        return std::int64_t(self->uploadCount());
    });
    expose(module);
}

void PixelWorldGraphics::expose(ssq::Class& cls) {
    cls.addFunc("newRenderer", [vm = cls.getHandle()](PixelWorldGraphics* self, int x, int y, int width, int height) {
        if (!self) throw eve::Exception("PixelWorld graphics module is unavailable");
        auto instance = eve::script::makeOwnedSquirrelInstance<PixelWorldAtlasRenderer>(
            vm, std::unique_ptr<PixelWorldAtlasRenderer>(self->newRenderer(x, y, width, height)));
        if (!instance.ok())
            throw eve::Exception("PixelWorld atlas renderer creation failed: %s", instance.status().describe().c_str());
        return std::move(instance).takeValue();
    });
}

}  // namespace eve::pixelworld_graphics
