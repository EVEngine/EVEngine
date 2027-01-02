#pragma once

#include "common/Export.h"
#include "common/Result.h"

#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace eve::video {

/** @brief Observable transport state; a newly opened clip is stopped on its first frame. */
enum class PlaybackState { Stopped, Playing, Paused, Ended };

/** @brief Publication outcome of a playback preparation step. */
enum class FrameUpdate { Unchanged, Changed, Ended };

/**
 * @brief Borrowed RGBA8 frame, with opaque alpha and tightly packed rows.
 * @ownership Player owns pixels; borrow ends on the next update or player destruction.
 */
struct FrameView {
    int                      width   = 0;
    int                      height  = 0;
    double                   seconds = 0;
    std::span<const uint8_t> rgba;
};

/** @brief Borrowed complete interleaved signed-16 PCM; player owns it until destruction. */
struct AudioView {
    int                      sampleRate = 0;
    int                      channels   = 0;
    std::span<const int16_t> samples;
};

/**
 * @brief Native FFmpeg video/audio transport with optional owned SDL audio output.
 * @thread All methods and destruction are affine to the owner's thread.
 * @reentrancy No application callbacks or VM calls. Owned audio callback only reads immutable PCM.
 * @ownership Owns encoded bytes, decoder and current frame. No external object is retained.
 * @note Audio output uses its sample cursor as master clock; without output, injected dt drives video.
 */
class EVENGINE_API_BACKENDS VideoPlayer {
public:
    /**
     * @brief Decode clip metadata, complete audio PCM and first video frame without starting playback.
     * @param encoded Consumed owning bytes; 256 MiB maximum, dimensions at most 4096x4096.
     * @return Unique player, or InvalidArgument/Unsupported/ParseError/Failed diagnostics.
     * @cost Linear input scan plus full audio decoding (256 MiB PCM budget) and first-frame decode;
     * video remains incremental. Perform once per clip before attaching an audio device.
     */
    [[nodiscard]] static Result<std::unique_ptr<VideoPlayer>> open(std::vector<uint8_t> encoded);
    /** @brief Release all owned CPU resources; no graphics or module owner is required. */
    ~VideoPlayer();
    VideoPlayer(const VideoPlayer&)            = delete;
    VideoPlayer& operator=(const VideoPlayer&) = delete;

    /** @brief Start/resume; after Ended, queue a rewind for the next update. */
    void play();
    /** @brief Pause only a playing transport; queued seeks still prepare during update. */
    void pause();
    /** @brief Stop and queue rewind; first-frame pixels are published by the next update. */
    void stop();
    /** @brief Set looping without touching the decoder or publishing pixels. */
    void setLooping(bool enabled);
    /** @brief Query the looping policy. */
    bool isLooping() const;
    /** @brief Query transport state without preparing pending work. */
    PlaybackState state() const;
    /** @brief Current playback clock in seconds, unchanged by a queued seek until update. */
    double position() const;
    /** @brief Common audio/video timeline duration in seconds, including the final display interval. */
    double duration() const;
    /** @brief Container/codec nominal frame rate; presentation follows decoded timestamps. */
    double frameRate() const;
    /** @brief Whether the input contains a selected, successfully decoded audio track. */
    bool hasAudio() const;
    /** @brief Whether the player owns a live audio output device. */
    bool isAudioEnabled() const;
    /** @brief Borrow immutable decoded PCM; no device or allocation, empty for silent clips. */
    AudioView audio() const;
    /**
     * @brief Open an owned audio device; no-op for silent clips or an already attached output.
     * @return Failed diagnostic for device failure; no silent downgrade or state mutation on failure.
     * @thread Owner thread; callback lifetime ends synchronously during destruction.
     * @cost Device initialization once per audible player; playback uses sample-cursor timing.
     */
    [[nodiscard]] Result<void> enableAudio();
    /** @brief Audio device sample cursor in seconds, or zero when output is not enabled. */
    double audioPosition() const;
    /** @brief Current normalized volume. */
    float volume() const;
    /** @brief Set finite [0,1] gain; zero mutes without stopping the audio clock. */
    [[nodiscard]] Result<void> setVolume(float gain);
    /** @brief Borrow the current published frame; never decodes or allocates. */
    FrameView frame() const;
    /** @brief Publication counter for avoiding redundant texture uploads. */
    uint64_t revision() const;
    /**
     * @brief Queue a seek; the latest request wins, with no decoding during this call.
     * @param seconds Finite nonnegative time, clamped to the last frame timestamp.
     * @return InvalidArgument for non-finite/negative time, with the pending request unchanged.
     * @note update prepares a separate decoder and commits atomically; failure keeps old pixels/state.
     */
    [[nodiscard]] Result<void> seek(double seconds);
    /**
     * @brief Prepare queued seeks and advance playing video by injected seconds.
     * @param dt Finite nonnegative simulation time; output-enabled clips use audio device time instead.
     * @return Publication outcome or structured failure. Invalid dt changes nothing.
     * @cost Sequential frame decoding is proportional to elapsed video frames; seek prepares a decoder.
     * Pixel conversion respects decoded format. Paused/stopped playback never accumulates dt.
     */
    [[nodiscard]] Result<FrameUpdate> update(double dt);

private:
    struct Impl;
    explicit VideoPlayer(std::unique_ptr<Impl> impl);
    std::unique_ptr<Impl> impl_;
};

}  // namespace eve::video
