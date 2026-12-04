#include <algorithm>
#include <future>
#include <memory>
#include "common/AsyncWork.h"
#include "common/Capability.h"
#include "common/Exception.h"
#include "common/Resource.h"
#include "common/StartupTiming.h"
#include "filesystem/FileData.h"
#include "filesystem/Filesystem.h"
#include "graphics/Graphics.h"
#include "graphics/Texture.h"
#include "image/Image.h"
#include "image/ImageData.h"
namespace eve::graphics {

namespace {
std::unique_ptr<image::ImageData> readOwnedTexturePixels(const std::string& key) {
    auto*                                      fs = eve::filesystem::Filesystem::create();
    std::unique_ptr<eve::filesystem::FileData> file(fs->read(key));
    if (!file) throw eve::Exception("texture source could not be read: %s", key.c_str());
    return std::make_unique<image::ImageData>(file.get());
}
}  // namespace
struct Graphics::FileTextureDecodeJob {
    std::string                                    key;
    std::future<std::unique_ptr<image::ImageData>> future;
    ~FileTextureDecodeJob() {
        if (future.valid()) future.wait();
    }
};
void Graphics::dropDeferredFileTexture(Texture* texture) {
    if (!texture) return;
    deferredFileTextures_.erase(
        std::remove_if(deferredFileTextures_.begin(), deferredFileTextures_.end(),
                       [texture](const DeferredFileTexture& item) { return item.texture == texture; }),
        deferredFileTextures_.end());
    if (fileTextureDecodeJob_ &&
        std::none_of(deferredFileTextures_.begin(), deferredFileTextures_.end(),
                     [&](const DeferredFileTexture& item) { return item.key == fileTextureDecodeJob_->key; }))
        fileTextureDecodeJob_.reset();
    texture->clearDeferredFilePixels();
}

void Graphics::requestFileImageDecode(const std::string& key) {
    if (fileTextureDecodeJob_ || ResourceManager::getInstance().peek(key)) return;
    auto* executor = eve::cap::query<eve::caps::IAsyncWorkExecutor>();
    if (!executor) return;  // Explicit inline path is counted at realization.
    // Initialize module owners on the graphics thread before a worker can decode.
    [[maybe_unused]] auto* imageModule = image::Image::create();
    [[maybe_unused]] auto* filesystem  = eve::filesystem::Filesystem::create();
    auto                   job         = std::make_shared<FileTextureDecodeJob>();
    job->key                           = key;
    auto task                          = std::make_shared<std::packaged_task<std::unique_ptr<image::ImageData>()>>(
        [key]() { return readOwnedTexturePixels(key); });
    job->future    = task->get_future();
    auto submitted = executor->submit([task]() { (*task)(); });
    if (!submitted.ok()) {
        // Destroy the task first so the future becomes ready with broken_promise.
        task.reset();
        throw eve::Exception("%s", submitted.status().describe().c_str());
    }
    ++memoryStats_.fileDecodeAsyncJobs;
    fileTextureDecodeJob_ = std::move(job);
}

std::unique_ptr<image::ImageData> Graphics::decodeFileTexture(const std::string& key) {
    // Preserve intentionally cached/edited CPU images without populating the cache
    // for upload-only files. The owning snapshot survives either destruction order.
    auto& resources = eve::ResourceManager::getInstance();
    if (auto cached = resources.peek(key)) {
        auto pin = resources.pin(&cached->get());
        if (pin.ok()) {
            auto* pixels = dynamic_cast<image::ImageData*>(pin.value().get());
            if (pixels) {
                if (fileTextureDecodeJob_ && fileTextureDecodeJob_->key == key) fileTextureDecodeJob_.reset();
                return std::make_unique<image::ImageData>(*pixels);
            }
        }
    }
    if (fileTextureDecodeJob_ && fileTextureDecodeJob_->key == key) {
        auto job = std::move(fileTextureDecodeJob_);
        return job->future.get();
    }
    ++memoryStats_.fileDecodeInlineJobs;
    return readOwnedTexturePixels(key);
}
Texture* Graphics::newTextureFromFile(const std::string& filename) {
    auto requested = requestFileTexture(filename);
    if (!requested.ok()) throw eve::Exception("%s", requested.status().describe().c_str());
    return &requested.value().get();
}

ResultRef<Texture> Graphics::loadTexture(const std::string& filename) {
    try {
        auto requested = requestFileTexture(filename);
        if (!requested.ok()) return ResultRef<Texture>::failure(requested.status());
        auto* texture = &requested.value().get();
        if (texture->hasDeferredFilePixels()) ensureFileTexturesReady();
        if (!texture->gpuHandle)
            return ResultRef<Texture>::failure(Diagnostic::error(
                DiagnosticCode::Failed, "file texture did not become resident", {}, {}, "graphics.texture.load"));
        return ResultRef<Texture>::success(std::ref(*texture));
    } catch (const std::exception& error) {
        return ResultRef<Texture>::failure(
            Diagnostic::error(DiagnosticCode::Failed, error.what(), {}, {}, "graphics.texture.load"));
    }
}
void Graphics::ensureFileTexturesReady() {
    if (deferredFileTextures_.empty() || realizingFileTextures_) return;
    realizingFileTextures_ = true;
    StartupStage stage("graphics: realize file textures");
    struct Guard {
        Graphics* g;
        ~Guard() { g->realizingFileTextures_ = false; }
    } guard{this};

    std::vector<DeferredFileTexture> pending = std::move(deferredFileTextures_);
    deferredFileTextures_.clear();

    auto restoreUnrealized = [&]() {
        for (const auto& item : pending) {
            if (item.texture && item.texture->hasDeferredFilePixels()) deferredFileTextures_.push_back(item);
        }
    };


    try {
        for (std::size_t index = 0; index < pending.size(); ++index) {
            const auto& item = pending[index];
            // Upload-only images never enter ResourceManager: its public borrowed
            // ImageData users keep their existing lifetime and editing semantics.
            auto data = decodeFileTexture(item.key);
            if (index + 1 < pending.size()) requestFileImageDecode(pending[index + 1].key);
            memoryStats_.fileDecodeBytes     = data->getSize();
            memoryStats_.fileDecodePeakBytes = std::max(memoryStats_.fileDecodePeakBytes, memoryStats_.fileDecodeBytes);
            struct DecodeScope {
                GraphicsMemoryStats& stats;
                ~DecodeScope() { stats.fileDecodeBytes = 0; }
            } decodeScope{memoryStats_};
            if (!uploadDeferredFileTexture(item.texture, data.get()))
                throw eve::Exception("newTextureFromFile: GPU upload failed '%s'", item.key.c_str());
            if (item.texture) item.texture->clearDeferredFilePixels();
            ++memoryStats_.uploadedFileCount;
        }
    } catch (...) {
        restoreUnrealized();
        throw;
    }
}

Texture* Graphics::newTextureFromFileRepeated(const std::string& filename, bool repeatU, bool repeatV) {
    if (filename.empty()) throw eve::Exception("newTextureFromFileRepeated: empty filename");
    auto*                                      fs = eve::filesystem::Filesystem::create();
    std::unique_ptr<eve::filesystem::FileData> fileData(fs->read(filename));
    if (!fileData) throw eve::Exception("newTextureFromFileRepeated: failed to read '%s'", filename.c_str());
    auto*                                  imgMod = eve::image::Image::create();
    std::unique_ptr<eve::image::ImageData> data(imgMod->newImageData(fileData.get()));
    return newTextureFromImageData(data.get(), repeatU, repeatV);
}
}  // namespace eve::graphics
