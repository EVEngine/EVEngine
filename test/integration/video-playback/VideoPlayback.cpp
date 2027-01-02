// eve-test-policy: {"schema":"evengine.test-policy","version":1,"module":"video","default":"module-composition"}

#include "video/VideoPlayer.h"
#include "zeroerr/assert.h"
#include "zeroerr/unittest.h"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>

using namespace eve::video;

namespace {
std::vector<uint8_t> fixture() {
    std::ifstream file(
        std::filesystem::path(__FILE__).parent_path().parent_path().parent_path() / "fixtures/video/test-pattern.mpg",
        std::ios::binary);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}
std::unique_ptr<VideoPlayer> player() {
    auto opened = VideoPlayer::open(fixture());
    REQUIRE(opened.ok());
    return std::move(opened).takeValue();
}
std::vector<uint8_t> pixels(const VideoPlayer& p) {
    auto frame = p.frame();
    return {frame.rgba.begin(), frame.rgba.end()};
}
}  // namespace

TEST_CASE("video.decode.real_mpeg_first_frame") {
    auto p = player();
    REQUIRE(p->state() == PlaybackState::Stopped);
    REQUIRE_EQ(p->frame().width, 64);
    REQUIRE_EQ(p->frame().height, 48);
    REQUIRE_EQ(p->frame().rgba.size(), size_t(64 * 48 * 4));
    REQUIRE(std::abs(p->frameRate() - 25) < 0.001);
    REQUIRE(std::abs(p->duration() - 2) < 0.05);
    auto   rgba   = p->frame().rgba;
    size_t opaque = 0;
    for (size_t i = 3; i < rgba.size(); i += 4) opaque += rgba[i] == 255;
    REQUIRE_EQ(opaque, size_t(64 * 48));
    REQUIRE((rgba[0] != rgba[1000] || rgba[1] != rgba[1001]));
}

TEST_CASE("video.transport.pause_resume_stop") {
    auto p     = player();
    auto first = pixels(*p);
    p->play();
    REQUIRE(p->update(0.6).ok());
    REQUIRE(pixels(*p) != first);
    const auto revision = p->revision();
    p->pause();
    REQUIRE(p->update(5).ok());
    REQUIRE_EQ(p->revision(), revision);
    REQUIRE(std::abs(p->position() - 0.6) < 1e-8);
    p->play();
    REQUIRE(p->update(0.2).ok());
    REQUIRE(std::abs(p->position() - 0.8) < 1e-8);
    p->stop();
    REQUIRE(p->update(10).ok());
    REQUIRE(p->state() == PlaybackState::Stopped);
    REQUIRE_EQ(p->position(), 0);
    REQUIRE(pixels(*p) == first);
}

TEST_CASE("video.transport.seek_is_deferred_and_last_request_wins") {
    auto       p        = player();
    const auto original = pixels(*p);
    REQUIRE(p->seek(0.8).ok());
    REQUIRE(p->seek(0.4).ok());
    REQUIRE(pixels(*p) == original);
    REQUIRE(p->update(0).ok());
    REQUIRE(std::abs(p->position() - 0.4) < 1e-8);
    REQUIRE(std::abs(p->frame().seconds - 0.4) < 0.041);
    REQUIRE(p->state() == PlaybackState::Stopped);
    REQUIRE(pixels(*p) != original);
    REQUIRE(p->seek(0).ok());
    REQUIRE(p->update(0).ok());
    REQUIRE(pixels(*p) == original);
}

TEST_CASE("video.transport.end_replay_and_loop_overflow") {
    auto p = player();
    p->play();
    auto ended = p->update(10);
    REQUIRE(ended.ok());
    REQUIRE(ended.value() == FrameUpdate::Ended);
    REQUIRE(p->state() == PlaybackState::Ended);
    auto revision = p->revision();
    REQUIRE(p->update(1).ok());
    REQUIRE_EQ(p->revision(), revision);
    p->play();
    REQUIRE(p->update(0).ok());
    REQUIRE(p->state() == PlaybackState::Playing);
    REQUIRE_EQ(p->position(), 0);
    p->setLooping(true);
    REQUIRE(p->update(p->duration() * 3 + 0.3).ok());
    REQUIRE(p->state() == PlaybackState::Playing);
    REQUIRE(std::abs(p->position() - 0.3) < 1e-7);
    REQUIRE(p->update(std::numeric_limits<double>::max()).ok());
    REQUIRE(std::isfinite(p->position()));
}

TEST_CASE("video.failure.invalid_time_is_atomic") {
    auto p = player();
    REQUIRE(p->seek(0.5).ok());
    for (double bad : {-1.0, std::numeric_limits<double>::infinity(), std::numeric_limits<double>::quiet_NaN()}) {
        REQUIRE(!p->seek(bad).ok());
        REQUIRE(!p->update(bad).ok());
        REQUIRE_EQ(p->position(), 0);
    }
    REQUIRE(p->update(0).ok());
    REQUIRE(std::abs(p->position() - 0.5) < 1e-8);
}

TEST_CASE("video.transport.seek_clamp_and_equal_requests") {
    auto       p        = player();
    const auto revision = p->revision();
    REQUIRE(p->seek(0.8).ok());
    REQUIRE(p->seek(0).ok());
    REQUIRE(p->update(0).ok());
    REQUIRE_EQ(p->revision(), revision);
    p->stop();
    REQUIRE(p->update(0).ok());
    REQUIRE_EQ(p->revision(), revision);
    REQUIRE(p->seek(1e9).ok());
    REQUIRE(p->update(0).ok());
    REQUIRE(std::abs(p->position() - 1.96) < 1e-8);
    REQUIRE(std::abs(p->frame().seconds - 1.96) < 0.041);
    p->play();
    REQUIRE(p->update(0.08).ok());
    REQUIRE(p->state() == PlaybackState::Ended);
    REQUIRE(p->seek(0).ok());
    REQUIRE(p->update(0).ok());
    REQUIRE(p->state() == PlaybackState::Paused);
}

TEST_CASE("video.failure.empty_corrupt_and_independent_lifetimes") {
    REQUIRE(!VideoPlayer::open({}).ok());
    REQUIRE(!VideoPlayer::open(std::vector<uint8_t>(128, 0xff)).ok());
    auto bytes = fixture();
    bytes.resize(20);
    REQUIRE(!VideoPlayer::open(std::move(bytes)).ok());
    auto a = player();
    auto b = player();
    a->play();
    REQUIRE(a->update(0.8).ok());
    REQUIRE_EQ(b->position(), 0);
    a.reset();
    b->play();
    REQUIRE(b->update(0.5).ok());
    REQUIRE(b->position() > 0);
}

#include "video/VideoPlayer.h"
#include "zeroerr/assert.h"
#include "zeroerr/unittest.h"

#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <thread>

using namespace eve::video;
namespace {
std::unique_ptr<VideoPlayer> clip(const char* name) {
    std::ifstream file(
        std::filesystem::path(__FILE__).parent_path().parent_path().parent_path() / "fixtures/video" / name,
        std::ios::binary);
    auto opened = VideoPlayer::open({std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()});
    REQUIRE(opened.ok());
    return std::move(opened).takeValue();
}
double rms(AudioView audio, double begin, double end) {
    double     squares = 0;
    const auto first   = static_cast<size_t>(begin * audio.sampleRate) * static_cast<size_t>(audio.channels);
    const auto last    = std::min(audio.samples.size(),
                                  static_cast<size_t>(end * audio.sampleRate) * static_cast<size_t>(audio.channels));
    for (size_t i = first; i < last; ++i) {
        const double value = audio.samples[i] / 32768.0;
        squares += value * value;
    }
    return last > first ? std::sqrt(squares / static_cast<double>(last - first)) : 0;
}
}  // namespace

TEST_CASE("video.formats.h264_aac_and_real_pcm") {
    auto p = clip("h264-aac.mp4");
    REQUIRE(p->hasAudio());
    REQUIRE(!p->isAudioEnabled());
    REQUIRE_EQ(p->frame().width, 96);
    REQUIRE_EQ(p->frame().height, 64);
    REQUIRE(std::abs(p->duration() - 2) < 0.05);
    const auto audio = p->audio();
    REQUIRE_EQ(audio.sampleRate, 48000);
    REQUIRE_EQ(audio.channels, 2);
    REQUIRE(rms(audio, 0.1, 1.0) > 0.02);
    REQUIRE(rms(audio, 0.1, 1.0) < 0.2);
    std::ifstream           referenceFile(std::filesystem::path(__FILE__).parent_path().parent_path().parent_path() /
                                              "fixtures/video/aac-reference.s16le",
                                          std::ios::binary);
    const std::vector<char> referenceBytes{std::istreambuf_iterator<char>(referenceFile),
                                           std::istreambuf_iterator<char>()};
    REQUIRE_EQ(referenceBytes.size(), size_t(48000 * 2 * 2));
    double referenceEnergy = 0;
    double errorEnergy     = 0;
    for (size_t i = 0; i < referenceBytes.size() / 2; ++i) {
        const auto   low        = static_cast<uint8_t>(referenceBytes[i * 2]);
        const auto   high       = static_cast<uint8_t>(referenceBytes[i * 2 + 1]);
        const auto   sample     = static_cast<int16_t>(uint16_t(low) | (uint16_t(high) << 8));
        const double difference = static_cast<double>(audio.samples[i]) - sample;
        errorEnergy += difference * difference;
        referenceEnergy += static_cast<double>(sample) * sample;
    }
    REQUIRE(std::sqrt(errorEnergy / referenceEnergy) < 0.01);
    REQUIRE(p->seek(0.7).ok());
    REQUIRE(p->update(0).ok());
    REQUIRE(std::abs(p->frame().seconds - 0.7) < 0.041);
}

TEST_CASE("video.formats.vp9_opus_and_silent_mp4") {
    auto webm = clip("vp9-opus.webm");
    REQUIRE(webm->hasAudio());
    REQUIRE(rms(webm->audio(), 0.1, 0.8) > 0.02);
    webm->play();
    REQUIRE(webm->update(0.4).ok());
    REQUIRE(webm->frame().seconds > 0.3);
    auto silent = clip("h264-silent.mp4");
    REQUIRE(!silent->hasAudio());
    REQUIRE(silent->audio().samples.empty());
    REQUIRE(silent->enableAudio().ok());
    REQUIRE(!silent->isAudioEnabled());
}

TEST_CASE("video.audio.delayed_track_keeps_leading_silence") {
    auto p = clip("h264-aac-delayed.mp4");
    REQUIRE(p->hasAudio());
    REQUIRE(rms(p->audio(), 0, 0.15) < 0.001);
    REQUIRE(rms(p->audio(), 0.4, 0.9) > 0.02);
}

TEST_CASE("video.formats.variable_frame_rate_uses_timestamps") {
    auto p = clip("h264-vfr.mp4");
    REQUIRE(p->seek(0.65).ok());
    REQUIRE(p->update(0).ok());
    REQUIRE(std::abs(p->frame().seconds - 0.6) < 0.002);
    p->play();
    REQUIRE(p->update(0.5).ok());
    REQUIRE(p->frame().seconds > 1.0);
    REQUIRE(p->frame().seconds <= p->position() + 1e-8);
}

TEST_CASE("video.audio.device_clock_pause_seek_loop_and_lifetime") {
    auto p = clip("h264-aac.mp4");
    REQUIRE(p->enableAudio().ok());
    REQUIRE(p->isAudioEnabled());
    REQUIRE(p->enableAudio().ok());
    p->play();
    std::this_thread::sleep_for(std::chrono::milliseconds(160));
    REQUIRE(p->update(1000).ok());
    REQUIRE(p->position() > 0.05);
    REQUIRE(p->position() < 0.8);
    REQUIRE(std::abs(p->frame().seconds - p->position()) < 0.055);
    p->pause();
    const auto paused = p->audioPosition();
    std::this_thread::sleep_for(std::chrono::milliseconds(40));
    REQUIRE(p->update(10).ok());
    REQUIRE(std::abs(p->audioPosition() - paused) < 0.001);
    REQUIRE(p->seek(0.7).ok());
    REQUIRE(p->update(0).ok());
    REQUIRE(std::abs(p->audioPosition() - 0.7) < 0.001);
    REQUIRE(p->setVolume(0).ok());
    REQUIRE_EQ(p->volume(), 0);
    REQUIRE(!p->setVolume(std::numeric_limits<float>::quiet_NaN()).ok());
    REQUIRE(!p->setVolume(-1).ok());
    REQUIRE(p->setVolume(0.5f).ok());
    p->setLooping(false);
    REQUIRE(p->seek(1.96).ok());
    REQUIRE(p->update(0).ok());
    p->play();
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    REQUIRE(p->update(100).ok());
    REQUIRE(p->state() == PlaybackState::Ended);
    p->setLooping(true);
    REQUIRE(p->seek(1.96).ok());
    REQUIRE(p->update(0).ok());
    p->play();
    std::this_thread::sleep_for(std::chrono::milliseconds(120));
    REQUIRE(p->audioPosition() < 0.3);
    REQUIRE(p->update(0).ok());
    REQUIRE(p->state() == PlaybackState::Playing);
    REQUIRE(p->position() < 0.15);
    p->stop();
    REQUIRE(p->update(0).ok());
    REQUIRE_EQ(p->audioPosition(), 0);
    // The active callback must have stopped before the unique owner frees PCM.
    p->play();
    p.reset();
    auto second = clip("h264-aac.mp4");
    REQUIRE(second->enableAudio().ok());
}
