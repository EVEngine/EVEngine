#include "video/Video.h"
#include "video/VideoPlayer.h"

#include "common/SquirrelBinding.h"
#include "common/SquirrelOwnership.h"
#include "filesystem/FileData.h"
#include "filesystem/Filesystem.h"
#include "image/Image.h"
#include "image/ImageData.h"

#include <cstring>
#include <exception>
#include <simplesquirrel/simplesquirrel.hpp>

namespace eve::video {
Module_IMPL(Video, new Video());

Result<std::unique_ptr<VideoPlayer>> Video::openFile(filesystem::Filesystem& filesystem, std::string_view path) {
    if (path.empty() || path.find('\0') != std::string_view::npos)
        return Result<std::unique_ptr<VideoPlayer>>::failure(Diagnostic::error(
            DiagnosticCode::InvalidArgument, "Expected a nonempty VFS path without NUL", "video.path"));
    try {
        std::unique_ptr<filesystem::FileData> data(filesystem.read(std::string(path)));
        if (!data || !data->getData())
            return Result<std::unique_ptr<VideoPlayer>>::failure(
                Diagnostic::error(DiagnosticCode::NotFound, "Video file could not be read", std::string(path)));
        if (data->getSize() > 256u * 1024u * 1024u)
            return Result<std::unique_ptr<VideoPlayer>>::failure(
                Diagnostic::error(DiagnosticCode::InvalidArgument, "Video exceeds 256 MiB", std::string(path)));
        const auto* bytes  = static_cast<const uint8_t*>(data->getData());
        auto        opened = VideoPlayer::open(std::vector<uint8_t>(bytes, bytes + data->getSize()));
        if (!opened.ok()) return opened;
        auto player = std::move(opened).takeValue();
        auto audio  = player->enableAudio();
        if (!audio.ok()) return Result<std::unique_ptr<VideoPlayer>>::failure(audio.status());
        return Result<std::unique_ptr<VideoPlayer>>::success(std::move(player));
    } catch (const std::exception& e) {
        return Result<std::unique_ptr<VideoPlayer>>::failure(
            Diagnostic::error(DiagnosticCode::Failed, e.what(), std::string(path)));
    }
}

void Video::expose(ssq::Table& table) {
    // Activate the dependency's canonical lazy exposer once at composition.
    // ImageData must be registered before an owned frame can cross into script.
    const auto imageBinding = table.find(image::Image::name);
    if (imageBinding.isEmpty()) throw ssq::RuntimeException("Video requires the Image binding");
    auto cls = table.addClass(name, Video::create, false);
    expose(cls);
    auto player =
        table.addClass<VideoPlayer>("VideoPlayer", std::function<VideoPlayer*()>([] { return nullptr; }), true);
    player.addFunc("play", &VideoPlayer::play);
    player.addFunc("pause", &VideoPlayer::pause);
    player.addFunc("stop", &VideoPlayer::stop);
    player.addFunc("setLooping", &VideoPlayer::setLooping);
    player.addFunc("isLooping", &VideoPlayer::isLooping);
    // The default Squirrel VM uses SQFloat=float; its double binding is disabled.
    player.addFunc("getPosition", [](VideoPlayer* self) { return static_cast<float>(self->position()); });
    player.addFunc("getDuration", [](VideoPlayer* self) { return static_cast<float>(self->duration()); });
    player.addFunc("getFrameRate", [](VideoPlayer* self) { return static_cast<float>(self->frameRate()); });
    player.addFunc("getRevision", &VideoPlayer::revision);
    player.addFunc("hasAudio", &VideoPlayer::hasAudio);
    player.addFunc("isAudioEnabled", &VideoPlayer::isAudioEnabled);
    player.addFunc("getAudioPosition", [](VideoPlayer* self) { return static_cast<float>(self->audioPosition()); });
    player.addFunc("getVolume", &VideoPlayer::volume);
    player.addFunc("setVolume", [vm = player.getHandle()](VideoPlayer* self, float gain) {
        return script::projectResult(vm, self->setVolume(gain));
    });
    player.addFunc("getState", [](VideoPlayer* self) {
        switch (self->state()) {
            case PlaybackState::Playing: return std::string("playing");
            case PlaybackState::Paused: return std::string("paused");
            case PlaybackState::Ended: return std::string("ended");
            default: return std::string("stopped");
        }
    });
    player.addFunc("seek", [vm = player.getHandle()](VideoPlayer* self, float seconds) {
        return script::projectResult(vm, self->seek(seconds));
    });
    player.addFunc("update", [vm = player.getHandle()](VideoPlayer* self, float dt) {
        return script::projectResult(vm, self->update(dt), [](FrameUpdate outcome) {
            return Value(outcome == FrameUpdate::Ended     ? "ended"
                         : outcome == FrameUpdate::Changed ? "changed"
                                                           : "unchanged");
        });
    });
    player.addFunc("newFrameImage", [vm = player.getHandle()](VideoPlayer* self) {
        const auto frame  = self->frame();
        auto       pixels = std::make_unique<image::ImageData>(frame.width, frame.height, "RGBA8");
        std::memcpy(pixels->getData(), frame.rgba.data(), frame.rgba.size());
        auto owned = script::makeOwnedSquirrelInstance<image::ImageData>(vm, std::move(pixels));
        if (!owned.ok()) return script::projectStatusResult(vm, owned.status());
        return script::projectStatusResult(vm, Status::success(), std::move(owned).takeValue());
    });
    player.addFunc("copyFrameTo", [vm = player.getHandle()](VideoPlayer* self, image::ImageData* destination) {
        const auto frame = self->frame();
        if (!destination || destination->getWidth() != frame.width || destination->getHeight() != frame.height ||
            destination->getFormat() != "RGBA8")
            return script::projectResult(
                vm, Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                            "Destination must be same-size RGBA8 ImageData",
                                                            "video.copyFrameTo")));
        std::memcpy(destination->getData(), frame.rgba.data(), frame.rgba.size());
        return script::projectResult(vm, Result<void>::success());
    });
}

void Video::expose(ssq::Class& cls) {
    cls.addFunc("getName", &Video::getName);
    cls.addFunc("openFile", [vm = cls.getHandle()](Video* self, filesystem::Filesystem* fs, const std::string& path) {
        if (!fs)
            return script::projectResult(
                vm, Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument, "Filesystem is required",
                                                            "video.openFile")));
        auto opened = self->openFile(*fs, path);
        if (!opened.ok()) return script::projectStatusResult(vm, opened.status());
        auto owned = script::makeOwnedSquirrelInstance<VideoPlayer>(vm, std::move(opened).takeValue());
        if (!owned.ok()) return script::projectStatusResult(vm, owned.status());
        return script::projectStatusResult(vm, Status::success(), std::move(owned).takeValue());
    });
}
}  // namespace eve::video
