// eve-hot-path
#include "video/VideoDecode.h"

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/channel_layout.h>
#include <libavutil/error.h>
#include <libavutil/samplefmt.h>
#include <libswresample/swresample.h>
#include <libswscale/swscale.h>
}

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
#include <string>

namespace eve::video::detail {
#if LIBAVUTIL_VERSION_MAJOR < 58
#error "Native video requires FFmpeg 6 or newer development headers"
#endif
namespace {
constexpr size_t maxPcmSamples = 256u * 1024u * 1024u / sizeof(int16_t);

void checked(int result, const char* operation) {
    if (result >= 0) return;
    char message[AV_ERROR_MAX_STRING_SIZE]{};
    av_strerror(result, message, sizeof(message));
    throw MediaDecodeError(std::string(operation) + ": " + message);
}

struct FrameDelete {
    void operator()(AVFrame* frame) const { av_frame_free(&frame); }
};
struct PacketDelete {
    void operator()(AVPacket* packet) const { av_packet_free(&packet); }
};
struct CodecDelete {
    void operator()(AVCodecContext* codec) const { avcodec_free_context(&codec); }
};
struct ResampleDelete {
    void operator()(SwrContext* context) const { swr_free(&context); }
};
using Frame  = std::unique_ptr<AVFrame, FrameDelete>;
using Packet = std::unique_ptr<AVPacket, PacketDelete>;
using Codec  = std::unique_ptr<AVCodecContext, CodecDelete>;

struct Input {
    std::shared_ptr<const std::vector<uint8_t>> bytes;
    int64_t                                     position = 0;
    AVIOContext*                                io       = nullptr;
    AVFormatContext*                            format   = nullptr;

    static int read(void* opaque, uint8_t* output, int capacity) {
        auto&        input     = *static_cast<Input*>(opaque);
        const size_t remaining = input.bytes->size() - static_cast<size_t>(input.position);
        const size_t count     = std::min(remaining, static_cast<size_t>(capacity));
        if (count == 0) return AVERROR_EOF;
        std::memcpy(output, input.bytes->data() + input.position, count);
        input.position += static_cast<int64_t>(count);
        return static_cast<int>(count);
    }
    static int64_t seek(void* opaque, int64_t offset, int whence) {
        auto&         input = *static_cast<Input*>(opaque);
        const int64_t size  = static_cast<int64_t>(input.bytes->size());
        if (whence == AVSEEK_SIZE) return size;
        whence &= ~AVSEEK_FORCE;
        int64_t base = 0;
        if (whence == SEEK_CUR)
            base = input.position;
        else if (whence == SEEK_END)
            base = size;
        else if (whence != SEEK_SET)
            return AVERROR(EINVAL);
        if (offset < -base || offset > size - base) return AVERROR(EINVAL);
        input.position = base + offset;
        return input.position;
    }
    static int rejectExternal(AVFormatContext*, AVIOContext**, const char*, int, AVDictionary**) {
        return AVERROR(EPERM);
    }
    explicit Input(std::shared_ptr<const std::vector<uint8_t>> data) : bytes(std::move(data)) {
        try {
            auto* buffer = static_cast<uint8_t*>(av_malloc(32768));
            if (!buffer) throw std::bad_alloc();
            io = avio_alloc_context(buffer, 32768, 0, this, read, nullptr, seek);
            if (!io) {
                av_free(buffer);
                throw std::bad_alloc();
            }
            format = avformat_alloc_context();
            if (!format) throw std::bad_alloc();
            format->pb = io;
            format->flags |= AVFMT_FLAG_CUSTOM_IO | AVFMT_FLAG_GENPTS;
            format->io_open = rejectExternal;
            checked(avformat_open_input(&format, nullptr, nullptr, nullptr), "Open media container");
            checked(avformat_find_stream_info(format, nullptr), "Read media streams");
        } catch (...) {
            close();
            throw;
        }
    }
    ~Input() { close(); }
    void close() {
        if (format) avformat_close_input(&format);
        if (io) {
            av_freep(&io->buffer);
            avio_context_free(&io);
        }
    }
    double origin() const {
        return format->start_time == AV_NOPTS_VALUE ? 0 : static_cast<double>(format->start_time) / AV_TIME_BASE;
    }
};

Codec openCodec(Input& input, int index) {
    auto*       parameters     = input.format->streams[index]->codecpar;
    const auto* implementation = avcodec_find_decoder(parameters->codec_id);
    if (!implementation) throw MediaDecodeError("No decoder available for the selected stream");
    Codec codec(avcodec_alloc_context3(implementation));
    if (!codec) throw std::bad_alloc();
    checked(avcodec_parameters_to_context(codec.get(), parameters), "Copy codec parameters");
    // Deterministic worker count; bounded admission and no retained application callbacks.
    codec->thread_count = 1;
    checked(avcodec_open2(codec.get(), implementation, nullptr), "Open decoder");
    return codec;
}

double timestamp(int64_t value, AVRational timeBase, double origin) {
    return value == AV_NOPTS_VALUE ? std::numeric_limits<double>::quiet_NaN()
                                   : static_cast<double>(value) * av_q2d(timeBase) - origin;
}
}  // namespace

struct VideoDecode::Impl {
    Input       input;
    int         video = -1;
    Codec       codec;
    Frame       frame{av_frame_alloc()};
    Packet      packet{av_packet_alloc()};
    SwsContext* scale    = nullptr;
    bool        flushed  = false;
    double      fps      = 0;
    double      nextTime = 0;

    explicit Impl(std::shared_ptr<const std::vector<uint8_t>> bytes) : input(std::move(bytes)) {
        video = av_find_best_stream(input.format, AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
        checked(video, "Find video stream");
        codec           = openCodec(input, video);
        const auto rate = av_guess_frame_rate(input.format, input.format->streams[video], nullptr);
        fps             = rate.den > 0 ? av_q2d(rate) : 0;
        if (!std::isfinite(fps) || fps <= 0) throw MediaDecodeError("Video has no usable frame rate");
        if (!frame || !packet) throw std::bad_alloc();
    }
    ~Impl() { sws_freeContext(scale); }
};

VideoDecode::VideoDecode(std::shared_ptr<const std::vector<uint8_t>> bytes)
    : impl_(std::make_unique<Impl>(std::move(bytes))) {}
VideoDecode::~VideoDecode() = default;
double VideoDecode::frameRate() const { return impl_->fps; }

std::optional<DecodedFrame> VideoDecode::next() {
    auto& p = *impl_;
    for (;;) {
        int status = avcodec_receive_frame(p.codec.get(), p.frame.get());
        if (status == AVERROR_EOF) return std::nullopt;
        if (status == 0) {
            auto& frame = *p.frame;
            if (frame.width <= 0 || frame.height <= 0 || frame.width > 4096 || frame.height > 4096)
                throw MediaDecodeError("Video dimensions exceed 4096x4096");
            DecodedFrame output;
            output.width        = frame.width;
            output.height       = frame.height;
            const auto timeBase = p.input.format->streams[p.video]->time_base;
            output.seconds      = timestamp(frame.best_effort_timestamp, timeBase, p.input.origin());
            if (!std::isfinite(output.seconds)) output.seconds = p.nextTime;
            output.seconds  = std::max(0.0, output.seconds);
            output.duration = frame.duration > 0 ? static_cast<double>(frame.duration) * av_q2d(timeBase) : 1.0 / p.fps;
            p.nextTime      = output.seconds + output.duration;
            output.rgba.resize(static_cast<size_t>(frame.width) * static_cast<size_t>(frame.height) * 4);
            p.scale = sws_getCachedContext(p.scale, frame.width, frame.height, static_cast<AVPixelFormat>(frame.format),
                                           frame.width, frame.height, AV_PIX_FMT_RGBA, SWS_BILINEAR, nullptr, nullptr,
                                           nullptr);
            if (!p.scale) throw MediaDecodeError("Could not create video pixel converter");
            int colorSpace = SWS_CS_DEFAULT;
            switch (frame.colorspace) {
                case AVCOL_SPC_BT709: colorSpace = SWS_CS_ITU709; break;
                case AVCOL_SPC_FCC: colorSpace = SWS_CS_FCC; break;
                case AVCOL_SPC_SMPTE240M: colorSpace = SWS_CS_SMPTE240M; break;
                case AVCOL_SPC_BT2020_NCL:
                case AVCOL_SPC_BT2020_CL: colorSpace = SWS_CS_BT2020; break;
                default: break;
            }
            const auto* coefficients = sws_getCoefficients(colorSpace);
            checked(sws_setColorspaceDetails(p.scale, coefficients, frame.color_range == AVCOL_RANGE_JPEG, coefficients,
                                             1, 0, 1 << 16, 1 << 16),
                    "Configure video color conversion");
            uint8_t* destination[] = {output.rgba.data(), nullptr, nullptr, nullptr};
            int      strides[]     = {frame.width * 4, 0, 0, 0};
            if (sws_scale(p.scale, frame.data, frame.linesize, 0, frame.height, destination, strides) != frame.height)
                throw MediaDecodeError("Could not convert a complete video frame");
            av_frame_unref(p.frame.get());
            return output;
        }
        if (status != AVERROR(EAGAIN)) checked(status, "Decode video frame");
        if (p.flushed) throw MediaDecodeError("Video decoder did not finish after flush");
        for (;;) {
            status = av_read_frame(p.input.format, p.packet.get());
            if (status == AVERROR_EOF) {
                checked(avcodec_send_packet(p.codec.get(), nullptr), "Flush video decoder");
                p.flushed = true;
                break;
            }
            checked(status, "Read video packet");
            if (p.packet->stream_index == p.video) {
                status = avcodec_send_packet(p.codec.get(), p.packet.get());
                av_packet_unref(p.packet.get());
                checked(status, "Submit video packet");
                break;
            }
            av_packet_unref(p.packet.get());
        }
    }
}

void VideoDecode::seek(double seconds) {
    auto&        p        = *impl_;
    const auto*  stream   = p.input.format->streams[p.video];
    const double absolute = seconds + p.input.origin();
    const auto   value    = static_cast<int64_t>(absolute / av_q2d(stream->time_base));
    checked(av_seek_frame(p.input.format, p.video, value, AVSEEK_FLAG_BACKWARD), "Seek video keyframe");
    avcodec_flush_buffers(p.codec.get());
    p.flushed  = false;
    p.nextTime = seconds;
}

ClipProbe VideoDecode::probe() {
    auto&     video = *impl_;
    Input     input(video.input.bytes);
    ClipProbe result;
    const int audioIndex = av_find_best_stream(input.format, AVMEDIA_TYPE_AUDIO, -1, -1, nullptr, 0);
    result.hasAudio      = audioIndex >= 0;
    result.audio         = std::make_shared<AudioTrack>();
    Codec                                       audio;
    std::unique_ptr<SwrContext, ResampleDelete> resample;
    Frame                                       frame(av_frame_alloc());
    Packet                                      packet(av_packet_alloc());
    if (!frame || !packet) throw std::bad_alloc();
    if (result.hasAudio) {
        audio                  = openCodec(input, audioIndex);
        AVChannelLayout stereo = AV_CHANNEL_LAYOUT_STEREO;
        SwrContext*     raw    = nullptr;
        checked(swr_alloc_set_opts2(&raw, &stereo, AV_SAMPLE_FMT_S16, AudioTrack::rate, &audio->ch_layout,
                                    audio->sample_fmt, audio->sample_rate, 0, nullptr),
                "Create audio resampler");
        resample.reset(raw);
        checked(swr_init(raw), "Initialize audio resampler");
    }
    int64_t    audioCursor     = 0;
    size_t     videoPackets    = 0;
    bool       missingVideoPts = false;
    const auto append          = [&](const uint8_t** source, int count, int64_t at) {
        const int capacity = swr_get_out_samples(resample.get(), count);
        checked(capacity, "Measure audio output");
        if (static_cast<size_t>(capacity) > maxPcmSamples / AudioTrack::channels)
            throw MediaDecodeError("One decoded audio frame exceeds the PCM budget");
        std::vector<int16_t> converted(static_cast<size_t>(capacity) * AudioTrack::channels);
        uint8_t*             destination[] = {reinterpret_cast<uint8_t*>(converted.data())};
        const int            produced      = swr_convert(resample.get(), destination, capacity, source, count);
        checked(produced, "Resample audio frame");
        const int64_t skip  = std::min<int64_t>(produced, std::max<int64_t>(0, -at));
        const int64_t begin = std::max<int64_t>(0, at);
        const int64_t end   = begin + produced - skip;
        if (end < 0 || static_cast<uint64_t>(end) > maxPcmSamples / AudioTrack::channels)
            throw MediaDecodeError("Decoded audio exceeds the 256 MiB PCM budget");
        auto& pcm = result.audio->samples;
        pcm.resize(std::max(pcm.size(), static_cast<size_t>(end) * AudioTrack::channels), 0);
        std::copy(converted.begin() + skip * AudioTrack::channels,
                           converted.begin() + static_cast<int64_t>(produced) * AudioTrack::channels,
                           pcm.begin() + begin * AudioTrack::channels);
        audioCursor = end;
    };
    const auto drain = [&] {
        for (;;) {
            const int status = avcodec_receive_frame(audio.get(), frame.get());
            if (status == AVERROR(EAGAIN) || status == AVERROR_EOF) return;
            checked(status, "Decode audio frame");
            const double pts =
                timestamp(frame->best_effort_timestamp, input.format->streams[audioIndex]->time_base, input.origin());
            int64_t start =
                std::isfinite(pts) ? static_cast<int64_t>(std::llround(pts * AudioTrack::rate)) : audioCursor;
            start -= av_rescale_rnd(swr_get_delay(resample.get(), audio->sample_rate), AudioTrack::rate,
                                    audio->sample_rate, AV_ROUND_NEAR_INF);
            // Independently rounded PTS and resampler delay differ by a sample
            // at 44.1 -> 48 kHz boundaries. Keep contiguous decoded samples
            // contiguous; preserve real timestamp gaps rather than jitter.
            if (std::abs(start - audioCursor) <= 2) start = audioCursor;
            const int planes =
                av_sample_fmt_is_planar(static_cast<AVSampleFormat>(frame->format)) ? frame->ch_layout.nb_channels : 1;
            std::vector<const uint8_t*> source(static_cast<size_t>(planes));
            for (int i = 0; i < planes; ++i) source[static_cast<size_t>(i)] = frame->extended_data[i];
            append(source.data(), frame->nb_samples, start);
            av_frame_unref(frame.get());
        }
    };
    for (;;) {
        const int status = av_read_frame(input.format, packet.get());
        if (status == AVERROR_EOF) break;
        checked(status, "Probe media packet");
        const auto* stream = input.format->streams[packet->stream_index];
        if (packet->stream_index == video.video) {
            ++videoPackets;
            missingVideoPts       = missingVideoPts || packet->pts == AV_NOPTS_VALUE;
            const double pts      = timestamp(packet->pts, stream->time_base, input.origin());
            const double interval = packet->duration > 0
                                        ? static_cast<double>(packet->duration) * av_q2d(stream->time_base)
                                        : 1.0 / video.fps;
            if (std::isfinite(pts)) result.duration = std::max(result.duration, pts + interval);
        }
        if (packet->stream_index == audioIndex) {
            checked(avcodec_send_packet(audio.get(), packet.get()), "Submit audio packet");
            drain();
        }
        av_packet_unref(packet.get());
    }
    if (missingVideoPts) result.duration = std::max(result.duration, static_cast<double>(videoPackets) / video.fps);
    if (audio) {
        checked(avcodec_send_packet(audio.get(), nullptr), "Flush audio decoder");
        drain();
        append(nullptr, 0, audioCursor);
        const auto* stream = input.format->streams[audioIndex];
        if (stream->duration > 0 && stream->duration != AV_NOPTS_VALUE) {
            const double start = timestamp(stream->start_time, stream->time_base, input.origin());
            const double end =
                (std::isfinite(start) ? start : 0) + static_cast<double>(stream->duration) * av_q2d(stream->time_base);
            if (end > 0 && end < static_cast<double>(maxPcmSamples) / (AudioTrack::rate * AudioTrack::channels)) {
                const auto declared = static_cast<size_t>(std::llround(end * AudioTrack::rate)) * AudioTrack::channels;
                if (declared < result.audio->samples.size()) result.audio->samples.resize(declared);
            }
        }
        result.duration = std::max(result.duration, static_cast<double>(result.audio->samples.size()) /
                                                        (AudioTrack::rate * AudioTrack::channels));
        if (result.audio->samples.empty()) throw MediaDecodeError("Audio stream contains no decodable samples");
    }
    if (!std::isfinite(result.duration) || result.duration <= 0 || result.duration > 86400)
        throw MediaDecodeError("Media has no usable timeline");
    return result;
}
}  // namespace eve::video::detail
