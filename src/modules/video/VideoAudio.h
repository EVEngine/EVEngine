#pragma once

#include <cstdint>
#include <memory>

namespace eve::video::detail {
struct AudioTrack;
struct AudioClock {
    double   seconds = 0;
    uint64_t cycles  = 0;
};

// Private SDL output. The device callback only reads owned PCM and advances
// its cursor. Main-thread controls use SDL's device lock; no application code
// or script runs under that lock. Close waits for the callback before freeing.
class VideoAudio {
public:
    VideoAudio(std::shared_ptr<const AudioTrack> audio, double duration, double position);
    ~VideoAudio();
    void       play();
    void       pause();
    void       seek(double seconds);
    void       setVolume(float gain);
    void       setLooping(bool enabled);
    AudioClock clock() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
}  // namespace eve::video::detail
