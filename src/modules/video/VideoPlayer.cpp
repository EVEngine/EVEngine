// eve-hot-path
#include "video/VideoPlayer.h"
#include "video/VideoAudio.h"
#include "video/VideoDecode.h"

#include <algorithm>
#include <cmath>
#include <optional>

namespace eve::video {
namespace {
Diagnostic error(DiagnosticCode code, const char* message) { return Diagnostic::error(code, message, "video.player"); }
}  // namespace

struct VideoPlayer::Impl {
    std::shared_ptr<const std::vector<uint8_t>> bytes;
    std::unique_ptr<detail::VideoDecode>        source;
    std::shared_ptr<const detail::AudioTrack>   audio;
    // Output closes its callback before releasing its shared immutable PCM.
    std::unique_ptr<detail::VideoAudio> output;
    std::optional<detail::DecodedFrame> pending;
    std::vector<uint8_t>                pixels;
    int                                 width      = 0;
    int                                 height     = 0;
    double                              fps        = 0;
    double                              length     = 0;
    double                              clock      = 0;
    double                              frameTime  = 0;
    uint64_t                            revision   = 0;
    uint64_t                            audioCycle = 0;
    PlaybackState                       state      = PlaybackState::Stopped;
    bool                                loop       = false;
    bool                                hasAudio   = false;
    float                               volume     = 1;
    std::optional<double>               requested;
    std::optional<detail::AudioClock>   pausedClock;

    void publish(detail::DecodedFrame frame) {
        frameTime = frame.seconds;
        pixels    = std::move(frame.rgba);
        ++revision;
    }
};

VideoPlayer::VideoPlayer(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}
VideoPlayer::~VideoPlayer() = default;

Result<std::unique_ptr<VideoPlayer>> VideoPlayer::open(std::vector<uint8_t> encoded) {
    if (encoded.empty() || encoded.size() > 256u * 1024u * 1024u)
        return Result<std::unique_ptr<VideoPlayer>>::failure(
            error(DiagnosticCode::InvalidArgument, "Clip must contain 1..256 MiB of encoded media"));
    try {
        auto candidate      = std::make_unique<Impl>();
        candidate->bytes    = std::make_shared<const std::vector<uint8_t>>(std::move(encoded));
        candidate->source   = std::make_unique<detail::VideoDecode>(candidate->bytes);
        candidate->fps      = candidate->source->frameRate();
        auto probe          = candidate->source->probe();
        candidate->length   = probe.duration;
        candidate->hasAudio = probe.hasAudio;
        candidate->audio    = std::move(probe.audio);
        auto first          = candidate->source->next();
        if (!first) throw detail::MediaDecodeError("Clip has no decodable video frames");
        candidate->width  = first->width;
        candidate->height = first->height;
        candidate->publish(std::move(*first));
        candidate->pending = candidate->source->next();
        return Result<std::unique_ptr<VideoPlayer>>::success(
            std::unique_ptr<VideoPlayer>(new VideoPlayer(std::move(candidate))));
    } catch (const std::exception& e) {
        return Result<std::unique_ptr<VideoPlayer>>::failure(error(DiagnosticCode::ParseError, e.what()));
    }
}

void VideoPlayer::play() {
    if (impl_->state == PlaybackState::Ended && !impl_->requested) impl_->requested = 0;
    impl_->state = PlaybackState::Playing;
    impl_->pausedClock.reset();
    if (impl_->output && !impl_->requested) impl_->output->play();
}
void VideoPlayer::pause() {
    if (impl_->output) {
        impl_->output->pause();
        if (impl_->state == PlaybackState::Playing) impl_->pausedClock = impl_->output->clock();
    }
    if (impl_->state == PlaybackState::Playing) impl_->state = PlaybackState::Paused;
}
void VideoPlayer::stop() {
    impl_->state = PlaybackState::Stopped;
    impl_->pausedClock.reset();
    if (impl_->output) impl_->output->pause();
    if (impl_->clock != 0 || impl_->frameTime != 0 || (impl_->output && impl_->output->clock().seconds != 0))
        impl_->requested = 0;
    else
        impl_->requested.reset();
}
void VideoPlayer::setLooping(bool enabled) {
    impl_->loop = enabled;
    if (impl_->output) impl_->output->setLooping(enabled);
}
bool          VideoPlayer::isLooping() const { return impl_->loop; }
PlaybackState VideoPlayer::state() const { return impl_->state; }
double        VideoPlayer::position() const { return impl_->clock; }
double        VideoPlayer::duration() const { return impl_->length; }
double        VideoPlayer::frameRate() const { return impl_->fps; }
uint64_t      VideoPlayer::revision() const { return impl_->revision; }
FrameView     VideoPlayer::frame() const { return {impl_->width, impl_->height, impl_->frameTime, impl_->pixels}; }
bool          VideoPlayer::hasAudio() const { return impl_->hasAudio; }
bool          VideoPlayer::isAudioEnabled() const { return impl_->output != nullptr; }
AudioView     VideoPlayer::audio() const {
    return {detail::AudioTrack::rate, detail::AudioTrack::channels, impl_->audio->samples};
}
double       VideoPlayer::audioPosition() const { return impl_->output ? impl_->output->clock().seconds : 0; }
float        VideoPlayer::volume() const { return impl_->volume; }
Result<void> VideoPlayer::setVolume(float gain) {
    if (!std::isfinite(gain) || gain < 0 || gain > 1)
        return Result<void>::failure(error(DiagnosticCode::InvalidArgument, "Volume must be finite in [0,1]"));
    impl_->volume = gain;
    if (impl_->output) impl_->output->setVolume(gain);
    return Result<void>::success();
}
Result<void> VideoPlayer::enableAudio() {
    if (impl_->output || !impl_->hasAudio) return Result<void>::success(Status::success(StatusCode::NoOp));
    try {
        auto output = std::make_unique<detail::VideoAudio>(impl_->audio, impl_->length, impl_->clock);
        output->setVolume(impl_->volume);
        output->setLooping(impl_->loop);
        if (impl_->state == PlaybackState::Playing && !impl_->requested) output->play();
        impl_->output = std::move(output);
        return Result<void>::success();
    } catch (const std::exception& e) {
        return Result<void>::failure(error(DiagnosticCode::Failed, e.what()));
    }
}

Result<void> VideoPlayer::seek(double seconds) {
    if (!std::isfinite(seconds) || seconds < 0)
        return Result<void>::failure(
            error(DiagnosticCode::InvalidArgument, "Seek time must be finite and nonnegative"));
    const double target = std::min(seconds, std::max(0.0, impl_->length - 1.0 / impl_->fps));
    if (target == impl_->clock && (!impl_->output || impl_->output->clock().seconds == target)) {
        impl_->requested.reset();
        if (impl_->output && impl_->state == PlaybackState::Playing) impl_->output->play();
        return Result<void>::success(Status::success(StatusCode::NoOp));
    }
    impl_->requested = target;
    if (impl_->output) impl_->output->pause();
    return Result<void>::success();
}

Result<FrameUpdate> VideoPlayer::update(double dt) {
    if (!std::isfinite(dt) || dt < 0)
        return Result<FrameUpdate>::failure(
            error(DiagnosticCode::InvalidArgument, "dt must be finite and nonnegative"));
    auto&      p             = *impl_;
    const auto oldRevision   = p.revision;
    double     target        = p.requested.value_or(p.clock);
    bool       audioWrapped  = false;
    uint64_t   observedCycle = p.audioCycle;
    if (!p.requested && p.pausedClock) {
        target        = p.pausedClock->seconds;
        observedCycle = p.pausedClock->cycles;
        audioWrapped  = observedCycle != p.audioCycle;
    }
    if (p.state == PlaybackState::Playing && !p.requested) {
        if (p.output) {
            const auto clock = p.output->clock();
            target           = clock.seconds;
            observedCycle    = clock.cycles;
            audioWrapped     = observedCycle != p.audioCycle;
        } else if (p.loop)
            target = std::fmod(target + std::fmod(dt, p.length), p.length);
        else
            target = std::min(target, p.length) + std::min(dt, p.length - std::min(target, p.length));
    }
    bool wrapped = p.loop && p.state == PlaybackState::Playing && target + 1e-9 >= p.length;
    if (wrapped) target = std::fmod(target, p.length);
    try {
        if (p.requested || target < p.clock || wrapped || audioWrapped) {
            const bool                          requestedSeek = p.requested.has_value();
            auto                                replacement   = std::make_unique<detail::VideoDecode>(p.bytes);
            std::optional<detail::DecodedFrame> selected;
            try {
                replacement->seek(target);
                selected = replacement->next();
            } catch (const detail::MediaDecodeError&) {
                // Some containers have no usable keyframe index. Exact seeking
                // still has one canonical path: prepare from the start.
            }
            if (!selected || selected->seconds > target + 1e-9) {
                replacement = std::make_unique<detail::VideoDecode>(p.bytes);
                selected    = replacement->next();
            }
            if (!selected) throw detail::MediaDecodeError("Seek could not prepare a video frame");
            auto following = replacement->next();
            // Pick the last frame at/before the requested timestamp (VFR-safe).
            while (following && following->seconds <= target + 1e-9) {
                selected  = std::move(following);
                following = replacement->next();
            }
            if (selected->width != p.width || selected->height != p.height)
                throw detail::MediaDecodeError("Mid-stream resolution changes are unsupported");
            p.publish(std::move(*selected));
            p.pending = std::move(following);
            p.source  = std::move(replacement);
            p.requested.reset();
            if (p.state == PlaybackState::Ended) p.state = PlaybackState::Paused;
            if (p.output && requestedSeek) {
                p.output->seek(target);
                observedCycle = 0;
                if (p.state == PlaybackState::Playing) p.output->play();
            }
        }
        while (p.pending && p.pending->seconds <= target + 1e-9) {
            if (p.pending->width != p.width || p.pending->height != p.height)
                throw detail::MediaDecodeError("Mid-stream resolution changes are unsupported");
            p.publish(std::move(*p.pending));
            p.pending = p.source->next();
        }
    } catch (const std::exception& e) {
        if (p.output) p.output->pause();
        return Result<FrameUpdate>::failure(error(DiagnosticCode::ParseError, e.what()));
    }
    p.clock      = target;
    p.audioCycle = observedCycle;
    p.pausedClock.reset();
    if (p.state == PlaybackState::Playing && !p.pending && target + 1e-9 >= p.length) {
        p.state = PlaybackState::Ended;
        if (p.output) p.output->pause();
        return Result<FrameUpdate>::success(FrameUpdate::Ended);
    }
    return Result<FrameUpdate>::success(p.revision == oldRevision ? FrameUpdate::Unchanged : FrameUpdate::Changed);
}
}  // namespace eve::video
