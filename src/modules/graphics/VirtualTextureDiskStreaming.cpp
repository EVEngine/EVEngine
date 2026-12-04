// eve-hot-path
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <future>
#include <map>
#include <set>
#include <stdexcept>
#include "graphics/Graphics.h"
#include "graphics/Material.h"
#include "graphics/Texture.h"
#include "graphics/TexturePagePackage.h"
#include "graphics/VirtualTextureStreaming.h"

namespace eve::graphics {
namespace {
Diagnostic diskFailure(const char* message, DiagnosticCode code = DiagnosticCode::Failed) {
    return Diagnostic::error(code, message, "graphics.disk-stream");
}
}  // namespace
struct VirtualTextureStreaming::DiskState {
    using Key = std::pair<int, int>;
    struct Page {
        Key                       key;
        std::vector<std::uint8_t> pixels;
    };
    struct Entry {
        int           slot;
        std::uint64_t used;
    };
    std::shared_ptr<TexturePagePackage>    package;
    std::shared_ptr<std::atomic_bool>      cancelled = std::make_shared<std::atomic_bool>(false);
    std::future<Result<std::vector<Page>>> reading;
    std::vector<Page>                      ready;
    std::map<Key, Entry>                   resident;
    std::vector<std::uint8_t>              fallback;
    std::vector<std::uint8_t>              table;
    std::uint64_t                          readGeneration = 0;
    std::uint64_t                          clock          = 0;
    std::size_t                            batchLimit     = 0;
    std::size_t                            poolBytes      = 0;
    std::size_t                            pageBytes      = 0;
    std::size_t                            slotCount      = 0;
    Graphics* provider = nullptr;  // Identity only; dereferenced only under the render-thread lifetime contract.
    std::weak_ptr<const void>   providerLifetime;
    std::shared_ptr<const void> gpuLease;
    Texture*                    albedo = nullptr;
    Texture*                    normal = nullptr;
    Texture*                    tables[2]{};
    int                         activeTable = 0;
    ~DiskState() {
        cancelled->store(true);
        if (reading.valid()) {
            try {
                auto result = reading.get();
                result.ignore("cancelled owner drains bounded disk task");
            } catch (...) {
            }  // No callback or object publication is possible after cancellation.
        }
    }
};

VirtualTextureStreaming::~VirtualTextureStreaming() = default;

Result<void> VirtualTextureStreaming::initializeDisk() {
    if (initialized_) return Result<void>::success();
    const auto&       c         = config_.blend;
    const std::size_t extent    = std::size_t(c.tileSize + 2 * c.borderSize);
    const std::size_t pageBytes = extent * extent * 4u;
    if (c.residentPageCapacity > 4096 || config_.diskReadBudgetBytes < pageBytes || pageCountX() > 4096 ||
        pageCountY() > 4096)
        return Result<void>::failure(
            diskFailure("Disk page geometry or read budget is unsupported", DiagnosticCode::InvalidArgument));
    auto state = std::make_shared<DiskState>();
    state->batchLimit =
        std::min({config_.maxDecodesPerUpdate, config_.diskReadBudgetBytes / pageBytes, c.residentPageCapacity});
    const auto        slots      = c.residentPageCapacity + state->batchLimit + 1;
    const int         sx         = int(std::ceil(std::sqrt(double(slots))));
    const int         sy         = int((slots + std::size_t(sx) - 1) / std::size_t(sx));
    const std::size_t tableBytes = std::size_t(pageCountX()) * std::size_t(pageCountY()) * 4u;
    state->slotCount             = std::size_t(sx) * std::size_t(sy);
    state->poolBytes             = state->slotCount * pageBytes * 2u + tableBytes * 2u;
    if (state->poolBytes > config_.diskGpuBudgetBytes)
        return Result<void>::failure(
            diskFailure("Disk physical pool exceeds byte budget", DiagnosticCode::InvalidArgument));
    state->package = producer_->diskPackage_;
    int mip        = 0;
    for (int w = c.width, h = c.height; w > 1 || h > 1; ++mip) {
        w = std::max(1, w / 2);
        h = std::max(1, h / 2);
    }
    auto coarse = state->package->readPage(mip, 0, 0);
    if (!coarse.ok()) return Result<void>::failure(coarse.status());
    state->fallback = std::move(coarse).takeValue();
    state->table.resize(tableBytes);
    for (std::size_t i = 0; i < tableBytes; i += 4) {
        state->table[i]     = std::uint8_t(std::lround(127.5 / sx));
        state->table[i + 1] = std::uint8_t(std::lround(127.5 / sy));
        state->table[i + 3] = 255;
    }
    state->pageBytes = pageBytes;
    atlasSlotsX_     = sx;
    atlasSlotsY_     = sy;
    pageExtent_      = int(extent);
    borderFraction_  = float(c.borderSize) / float(extent);
    disk_            = std::move(state);
    initialized_     = true;
    return Result<void>::success();
}

VirtualTextureStreamingStats VirtualTextureStreaming::diskStats() const {
    auto out             = lifetime_;
    out.generation       = generation_;
    out.hostStagedDisk   = true;
    out.residentPages    = disk_->resident.size();
    out.pendingFeedback  = feedback_.size();
    out.pendingUploads   = disk_->ready.size();
    out.diskPayloadBytes = disk_->ready.size() * disk_->pageBytes;
    // An in-flight read reserves its maximum output, even before bytes arrive.
    if (disk_->reading.valid()) out.diskPayloadBytes += disk_->batchLimit * disk_->pageBytes;
    out.diskPoolBytes = disk_->poolBytes;
    return out;
}

Result<VirtualTextureStreamingStats> VirtualTextureStreaming::updateDisk() {
    auto& d = *disk_;
    try {
        if (d.reading.valid()) {
            if (d.reading.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
                return Result<VirtualTextureStreamingStats>::success(diskStats());
            auto read = d.reading.get();
            if (!read.ok()) return Result<VirtualTextureStreamingStats>::failure(read.status());
            if (d.readGeneration == generation_)
                d.ready = std::move(read).takeValue();
            else
                read.ignore("stale generation cannot publish");
        }
        if (!d.ready.empty()) return Result<VirtualTextureStreamingStats>::success(diskStats());
        std::vector<DiskState::Key> keys;
        std::set<DiskState::Key>    seen;
        for (auto it = feedback_.begin(); it != feedback_.end();) {
            const DiskState::Key key{it->pageX, it->pageY};
            if (auto resident = d.resident.find(key); resident != d.resident.end()) {
                resident->second.used = ++d.clock;
                it                    = feedback_.erase(it);
            } else if (seen.contains(key)) {
                it = feedback_.erase(it);
            } else if (keys.size() < d.batchLimit) {
                seen.insert(key);
                keys.push_back(key);
                it = feedback_.erase(it);
            } else
                ++it;
        }
        if (!keys.empty()) {
            d.readGeneration = generation_;
            lifetime_.uniqueFeedback += keys.size();
            d.reading =
                std::async(std::launch::async, [package = d.package, cancel = d.cancelled, keys = std::move(keys)]() {
                    std::vector<DiskState::Page> pages;
                    pages.reserve(keys.size());
                    for (const auto& key : keys) {
                        if (cancel->load())
                            return Result<std::vector<DiskState::Page>>::failure(
                                diskFailure("Disk request cancelled", DiagnosticCode::Cancelled));
                        auto page = package->readPage(0, key.first, key.second);
                        if (!page.ok()) return Result<std::vector<DiskState::Page>>::failure(page.status());
                        pages.push_back({key, std::move(page).takeValue()});
                    }
                    return Result<std::vector<DiskState::Page>>::success(std::move(pages));
                });
        }
        return Result<VirtualTextureStreamingStats>::success(diskStats());
    } catch (const std::exception& e) {
        return Result<VirtualTextureStreamingStats>::failure(Diagnostic::error(DiagnosticCode::Failed, e.what()));
    }
}

Result<void> VirtualTextureStreaming::validateDiskBinding(Graphics& gfx) const {
    if (!disk_ || !disk_->gpuLease || disk_->providerLifetime.expired() || disk_->provider != &gfx)
        return Result<void>::failure(
            diskFailure("Prepare the disk texture on this graphics provider before drawing", DiagnosticCode::Conflict));
    return Result<void>::success();
}

Result<void> VirtualTextureStreaming::syncDisk(Graphics& gfx, Material& material) {
    if (gfx.had3DThisFrame())
        return Result<void>::failure(
            diskFailure("Disk publication requires a frame preparation boundary", DiagnosticCode::Conflict));
    gfx.retireStreamTextures();
    auto& d = *disk_;
    try {
        if (!d.gpuLease || d.providerLifetime.expired() || d.provider != &gfx) {
            // A new device has no old mappings. The old provider owns retirement of its images.
            d.gpuLease.reset();
            d.resident.clear();
            d.provider         = &gfx;
            d.providerLifetime = gfx.resourceLifetime();
            auto lease         = std::make_shared<const int>(0);
            gfx.streamTextureRetirements_.reserve(gfx.streamTextureRetirements_.size() + 4);
            auto track = [&](Texture* texture) {
                if (!texture) throw std::runtime_error("Disk texture allocation failed");
                gfx.streamTextureRetirements_.push_back({lease, texture});
                return texture;
            };
            const int                 width = atlasSlotsX_ * pageExtent_, height = atlasSlotsY_ * pageExtent_;
            std::vector<std::uint8_t> pixels(std::size_t(width) * std::size_t(height) * 4u, 0);
            for (int y = 0; y < pageExtent_; ++y)
                std::copy_n(d.fallback.data() + std::size_t(y) * std::size_t(pageExtent_) * 4u,
                            std::size_t(pageExtent_) * 4u, pixels.data() + std::size_t(y) * std::size_t(width) * 4u);
            TextureCreateInfo info{};
            info.generateMipmaps = false;
            d.albedo             = track(gfx.newTexture(width, height, pixels.data(), info));
            for (std::size_t i = 0; i < pixels.size(); i += 4) {
                pixels[i]     = 128;
                pixels[i + 1] = 128;
                pixels[i + 2] = 255;
                pixels[i + 3] = 255;
            }
            d.normal = track(gfx.newTexture(width, height, pixels.data(), info));
            for (std::size_t i = 0; i < d.table.size(); i += 4) {
                d.table[i]     = std::uint8_t(std::lround(127.5 / atlasSlotsX_));
                d.table[i + 1] = std::uint8_t(std::lround(127.5 / atlasSlotsY_));
                d.table[i + 2] = 0;
                d.table[i + 3] = 255;
            }
            info.sampler = TextureSampler::nearest();
            d.tables[0]  = track(gfx.newTexture(pageCountX(), pageCountY(), d.table.data(), info));
            d.tables[1]  = track(gfx.newTexture(pageCountX(), pageCountY(), d.table.data(), info));
            auto bound   = material.setVirtualTexture(d.albedo, d.normal, d.tables[0], pageCountX(), pageCountY(),
                                                      atlasSlotsX_, atlasSlotsY_, borderFraction_);
            if (!bound.ok()) return bound;
            d.activeTable = 0;
            d.gpuLease    = std::move(lease);
        }
        if (d.ready.empty()) return Result<void>::success();
        // Do not overwrite any slot named by the currently published page table.
        std::set<int> occupied{0};
        for (const auto& [key, entry] : d.resident) {
            (void)key;
            occupied.insert(entry.slot);
        }
        auto             next = d.resident;
        std::vector<int> destinations;
        for (const auto& page : d.ready) {
            int slot = 1;
            while (occupied.contains(slot)) ++slot;
            if (std::size_t(slot) >= d.slotCount)
                return Result<void>::failure(diskFailure("No unpublished physical slot"));
            occupied.insert(slot);
            destinations.push_back(slot);
            next[page.key] = {slot, ++d.clock};
        }
        std::size_t evicted = 0;
        while (next.size() > config_.blend.residentPageCapacity) {
            auto victim = std::min_element(next.begin(), next.end(),
                                           [](const auto& a, const auto& b) { return a.second.used < b.second.used; });
            next.erase(victim);
            ++evicted;
        }
        auto table = d.table;
        for (std::size_t i = 0; i < table.size(); i += 4) {
            table[i]     = std::uint8_t(std::lround(127.5 / atlasSlotsX_));
            table[i + 1] = std::uint8_t(std::lround(127.5 / atlasSlotsY_));
            table[i + 2] = 0;
        }
        for (const auto& [key, entry] : next) {
            const auto i = (std::size_t(key.second) * std::size_t(pageCountX()) + std::size_t(key.first)) * 4u;
            table[i]     = std::uint8_t(std::lround((double(entry.slot % atlasSlotsX_) + .5) * 255.0 / atlasSlotsX_));
            table[i + 1] = std::uint8_t(std::lround((double(entry.slot / atlasSlotsX_) + .5) * 255.0 / atlasSlotsY_));
            table[i + 2] = 255;
        }
        for (std::size_t i = 0; i < d.ready.size(); ++i) {
            const int           slot = destinations[i];
            TextureRegionUpload region{(slot % atlasSlotsX_) * pageExtent_,
                                       (slot / atlasSlotsX_) * pageExtent_,
                                       pageExtent_,
                                       pageExtent_,
                                       d.ready[i].pixels,
                                       std::size_t(pageExtent_) * 4u};
            auto uploaded = gfx.updateTextureRegions(d.albedo, std::span<const TextureRegionUpload>(&region, 1));
            if (!uploaded.ok()) return uploaded;
        }
        const int           inactive = 1 - d.activeTable;
        TextureRegionUpload tableRegion{0, 0, pageCountX(), pageCountY(), table, std::size_t(pageCountX()) * 4u};
        auto                uploaded =
            gfx.updateTextureRegions(d.tables[inactive], std::span<const TextureRegionUpload>(&tableRegion, 1));
        if (!uploaded.ok()) return uploaded;
        auto bound = material.setVirtualTexture(d.albedo, d.normal, d.tables[inactive], pageCountX(), pageCountY(),
                                                atlasSlotsX_, atlasSlotsY_, borderFraction_);
        if (!bound.ok()) return bound;
        d.resident    = std::move(next);
        d.table       = std::move(table);
        d.activeTable = inactive;
        lifetime_.pagesDecoded += d.ready.size();
        lifetime_.pagesEvicted += evicted;
        ++lifetime_.publishes;
        ++generation_;
        d.ready.clear();
        return Result<void>::success();
    } catch (const std::exception& e) {
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::Failed, e.what()));
    }
}
}  // namespace eve::graphics
