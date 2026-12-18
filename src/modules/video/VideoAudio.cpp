// eve-hot-path
#include "video/VideoAudio.h"
#include "video/VideoDecode.h"

#include <SDL2/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>

namespace eve::video::detail {
struct VideoAudio::Impl {
    std::shared_ptr<const AudioTrack> audio;
    SDL_AudioDeviceID                 device      = 0;
    int64_t                           cursor      = 0;
    int64_t                           total       = 0;
    int                               gain        = SDL_MIX_MAXVOLUME;
    uint64_t                          cycles      = 0;
    bool                              loop        = false;
    bool                              initialized = false;

    static void mix(void* opaque, Uint8* destination, int bytes) {
        auto& p = *static_cast<Impl*>(opaque);
        std::memset(destination, 0, static_cast<size_t>(bytes));
        int64_t       requested = bytes / (AudioTrack::channels * static_cast<int>(sizeof(int16_t)));
        const int64_t available = static_cast<int64_t>(p.audio->samples.size() / AudioTrack::channels);
        while (requested > 0) {
            const int64_t frames  = std::min(requested, p.total - p.cursor);
            const int64_t audible = std::max<int64_t>(0, std::min(frames, available - p.cursor));
            if (audible > 0) {
                const auto* source =
                    reinterpret_cast<const Uint8*>(p.audio->samples.data() + p.cursor * AudioTrack::channels);
                SDL_MixAudioFormat(destination, source, AUDIO_S16SYS,
                                   static_cast<Uint32>(audible * AudioTrack::channels * sizeof(int16_t)), p.gain);
            }
            p.cursor += frames;
            requested -= frames;
            destination += frames * AudioTrack::channels * sizeof(int16_t);
            // Loop inside the output callback rather than waiting for a game frame.
            if (p.cursor == p.total && p.loop) {
                p.cursor = 0;
                ++p.cycles;
            } else if (frames == 0)
                break;
        }
    }
    ~Impl() {
        if (device) SDL_CloseAudioDevice(device);
        if (initialized) SDL_QuitSubSystem(SDL_INIT_AUDIO);
    }
};

VideoAudio::VideoAudio(std::shared_ptr<const AudioTrack> audio, double duration, double position)
    : impl_(std::make_unique<Impl>()) {
    auto& p  = *impl_;
    p.audio  = std::move(audio);
    p.total  = static_cast<int64_t>(std::ceil(duration * AudioTrack::rate));
    p.cursor = std::clamp<int64_t>(static_cast<int64_t>(position * AudioTrack::rate), 0, p.total);
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0)
        throw MediaDecodeError(std::string("Initialize video audio: ") + SDL_GetError());
    p.initialized = true;
    SDL_AudioSpec requested{};
    requested.freq     = AudioTrack::rate;
    requested.format   = AUDIO_S16SYS;
    requested.channels = AudioTrack::channels;
    requested.samples  = 512;
    requested.callback = Impl::mix;
    requested.userdata = &p;
    SDL_AudioSpec actual{};
    p.device = SDL_OpenAudioDevice(nullptr, 0, &requested, &actual, 0);
    if (!p.device) throw MediaDecodeError(std::string("Open video audio device: ") + SDL_GetError());
}
VideoAudio::~VideoAudio() = default;
void VideoAudio::play() { SDL_PauseAudioDevice(impl_->device, 0); }
void VideoAudio::pause() { SDL_PauseAudioDevice(impl_->device, 1); }
void VideoAudio::seek(double seconds) {
    auto& p = *impl_;
    SDL_LockAudioDevice(p.device);
    p.cursor = std::clamp<int64_t>(static_cast<int64_t>(seconds * AudioTrack::rate), 0, p.total);
    p.cycles = 0;
    SDL_UnlockAudioDevice(p.device);
}
void VideoAudio::setVolume(float gain) {
    SDL_LockAudioDevice(impl_->device);
    impl_->gain = static_cast<int>(std::lround(gain * SDL_MIX_MAXVOLUME));
    SDL_UnlockAudioDevice(impl_->device);
}
void VideoAudio::setLooping(bool enabled) {
    SDL_LockAudioDevice(impl_->device);
    impl_->loop = enabled;
    SDL_UnlockAudioDevice(impl_->device);
}
AudioClock VideoAudio::clock() const {
    SDL_LockAudioDevice(impl_->device);
    const AudioClock result{static_cast<double>(impl_->cursor) / AudioTrack::rate, impl_->cycles};
    SDL_UnlockAudioDevice(impl_->device);
    return result;
}
}  // namespace eve::video::detail
