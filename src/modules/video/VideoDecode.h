#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>
#include <vector>

namespace eve::video::detail {

struct DecodedFrame {
    int                  width    = 0;
    int                  height   = 0;
    double               seconds  = 0;
    double               duration = 0;
    std::vector<uint8_t> rgba;
};

struct AudioTrack {
    static constexpr int rate     = 48000;
    static constexpr int channels = 2;
    std::vector<int16_t> samples;
};

struct ClipProbe {
    double                      duration = 0;
    bool                        hasAudio = false;
    std::shared_ptr<AudioTrack> audio;
};

class MediaDecodeError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// Private, thread-affine decoder. All bytes are owned; no VFS or protocol I/O.
class VideoDecode {
public:
    explicit VideoDecode(std::shared_ptr<const std::vector<uint8_t>> bytes);
    ~VideoDecode();
    std::optional<DecodedFrame> next();
    void                        seek(double seconds);
    double                      frameRate() const;
    ClipProbe                   probe();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
}  // namespace eve::video::detail
