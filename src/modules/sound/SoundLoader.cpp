// Loads SoundData through the unified resource cache (common/Resource.h).
//
// Decoded PCM is the largest CPU asset in the engine, so repeated loads of one
// file share a single buffer; a file change refreshes it in place.

#include "common/AssetReloader.h"
#include "common/AsyncWork.h"
#include "common/Capability.h"
#include "common/Exception.h"
#include "common/Module.h"
#include "common/Resource.h"
#include "filesystem/FileData.h"
#include "filesystem/Filesystem.h"
#include "sound/Sound.h"
#include "sound/SoundData.h"

#include <cctype>
#include <memory>
#include <string>

namespace eve::sound {
namespace {

std::string extensionOf(const std::string &path) {
    const auto pos = path.find_last_of('.');
    if (pos == std::string::npos) return {};
    std::string ext = path.substr(pos);
    for (char &c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return ext;
}

bool isSoundPath(const std::string &path) {
    const std::string ext = extensionOf(path);
    return ext == ".wav" || ext == ".ogg" || ext == ".mp3" || ext == ".flac" || ext == ".mod" ||
           ext == ".xm" || ext == ".s3m" || ext == ".it";
}

SoundData *decodeFile(filesystem::Filesystem *fs, Sound *sound, const std::string &path) {
    std::unique_ptr<filesystem::FileData> fd(fs->read(path));
    if (!fd || !fd->getData() || !fd->getSize()) throw eve::Exception("Could not read sound file: %s", path.c_str());
    return sound->newSoundData(fd.get());
}

class SoundLoader : public eve::caps::IAssetReloader {
public:
    const char *reloadKind() const override { return "sound"; }

    bool handlesPath(const std::string &normPath) const override {
        return isSoundPath(eve::ResourceManager::pathOfKey(normPath));
    }

    /**
     * @brief Participate in the canonical cache reload protocol.
     * @return `false`; ResourceManager is the authoritative CPU SoundData
     *         owner and performs the actual transactional refresh.
     */
    eve::Result<bool> reload(const std::string &) override { return eve::Result<bool>::success(false); }

    eve::Resource *load(const std::string &key) override {
        const std::string path = eve::ResourceManager::pathOfKey(key);
        if (!isSoundPath(path)) return nullptr;

        auto *fs = filesystem::Filesystem::create();
        if (!fs) return nullptr;
        auto *mod = Sound::create();
        if (!mod) throw eve::Exception("eve::sound module is not loaded");
        return decodeFile(fs, mod, path);
    }
};

struct Register {
    Register() {
        static SoundLoader loader;
        eve::cap::addListener<eve::caps::IAssetReloader>(&loader, eve::caps::IAssetReloader::kCache);
    }
} g_register;

}  // namespace

Result<void> Sound::requestSoundData(std::string path) {
#if defined(__EMSCRIPTEN__)
    // The browser decoder calls JS on the main thread.
    (void)path;
    return Result<void>::failure(
        Diagnostic::error(DiagnosticCode::Unsupported, "Browser audio requires the main thread"));
#else
    if (!isSoundPath(path) || path.find('?') != std::string::npos)
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument, "Invalid sound path", path));
    if (!cap::query<caps::IAsyncWorkExecutor>())
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::Unsupported, "No audio worker executor"));
    // Resolve both singletons on the owner thread, never in the decoder job.
    auto *fs    = filesystem::Filesystem::create();
    auto *sound = Sound::create();
    if (!fs || !sound)
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::Failed, "Sound or filesystem unavailable"));
    return ResourceManager::getInstance().requestWithLoader(
        std::move(path), [fs, sound](const std::string &key) { return decodeFile(fs, sound, key); });
#endif
}

std::string Sound::soundDataStatus(std::string path) {
    if (!isSoundPath(path) || path.find('?') != std::string::npos) return "unavailable";
    auto &cache = ResourceManager::getInstance();
    // Check pending first: a completion between the two lookups is then harmless.
    if (cache.isPending(path)) return "pending";
    auto cached = cache.peek(path);
    return cached && dynamic_cast<SoundData *>(&cached->get()) ? "ready" : "unavailable";
}

}  // namespace eve::sound
