/**
 * @file sunder/src/stream_video.cpp
 * @brief FFmpeg-backed BIK demuxing and decoded frame/audio streaming.
 */
#include "sunder/stream.hpp"

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <deque>
#include <limits>
#include <memory>
#include <string>
#include <utility>

#if defined(SUNDER_EMBED_FFMPEG)
extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/channel_layout.h>
#include <libavutil/error.h>
#include <libavutil/imgutils.h>
#include <libavutil/mem.h>
#include <libswresample/swresample.h>
#include <libswscale/swscale.h>
}
#endif

namespace sunder {
namespace {

#if defined(SUNDER_EMBED_FFMPEG)

constexpr int kAvioBufferBytes = 32 * 1024;
constexpr std::size_t kMaxQueuedVideoFrames = 3;
constexpr std::size_t kMaxQueuedAudioFrames = 8;
constexpr int kMaxVideoDimension = 16384;

std::string ffmpeg_error(int error_code) {
    char buffer[AV_ERROR_MAX_STRING_SIZE]{};
    av_strerror(error_code, buffer, sizeof(buffer));
    return buffer;
}

class BikVideoStream final : public VideoStream {
public:
    explicit BikVideoStream(ByteStreamPtr input) : m_input(std::move(input)) {
        initialize();
    }

    ~BikVideoStream() override {
        close();
    }

    bool good() const override {
        return m_good;
    }

    std::string last_error() const override {
        return m_last_error;
    }

    VideoStreamInfo info() const override {
        return m_info;
    }

    bool read_video_frame(VideoFrame& frame) override {
        frame = {};
        if (!m_good || !decode_until_video()) return false;
        frame = std::move(m_video_frames.front());
        m_video_frames.pop_front();
        return true;
    }

    bool read_audio_frame(VideoAudioFrame& frame) override {
        frame = {};
        if (!m_good || !m_audio_codec || !decode_until_audio()) return false;
        frame = std::move(m_audio_frames.front());
        m_audio_frames.pop_front();
        return true;
    }

    bool seek(double timestamp_sec) override {
        if (!m_good || !std::isfinite(timestamp_sec) || timestamp_sec < 0.0)
            return false;

        const AVRational time_base = m_format->streams[m_video_stream]->time_base;
        const int64_t target = av_rescale_q(
            static_cast<int64_t>(timestamp_sec * AV_TIME_BASE),
            AVRational{1, AV_TIME_BASE}, time_base);
        const int result = av_seek_frame(m_format, m_video_stream, target, AVSEEK_FLAG_BACKWARD);
        if (result < 0) {
            m_last_error = "FFmpeg seek failed: " + ffmpeg_error(result);
            return false;
        }

        avcodec_flush_buffers(m_video_codec);
        if (m_audio_codec) avcodec_flush_buffers(m_audio_codec);
        avformat_flush(m_format);
        m_video_frames.clear();
        m_audio_frames.clear();
        m_demux_eof = false;
        m_decoder_flushed = false;
        m_last_error.clear();
        m_next_video_timestamp = timestamp_sec;
        m_next_audio_timestamp = timestamp_sec;
        return true;
    }

private:
    void initialize() {
        if (!m_input || !m_input->good()) {
            m_last_error = "BIK input stream is unavailable";
            return;
        }

        m_format = avformat_alloc_context();
        if (!m_format) {
            m_last_error = "FFmpeg could not allocate an input context";
            return;
        }

        auto* io_buffer = static_cast<unsigned char*>(av_malloc(kAvioBufferBytes));
        if (!io_buffer) {
            m_last_error = "FFmpeg could not allocate an input buffer";
            return;
        }
        m_io = avio_alloc_context(io_buffer, kAvioBufferBytes, 0, this,
                                  &read_input, nullptr, &seek_input);
        if (!m_io) {
            av_free(io_buffer);
            m_last_error = "FFmpeg could not create the input stream";
            return;
        }
        m_format->pb = m_io;
        m_format->flags |= AVFMT_FLAG_CUSTOM_IO;

        int result = avformat_open_input(&m_format, nullptr, nullptr, nullptr);
        if (result < 0) {
            set_error("FFmpeg could not open BIK input", result);
            return;
        }
        result = avformat_find_stream_info(m_format, nullptr);
        if (result < 0) {
            set_error("FFmpeg could not inspect BIK streams", result);
            return;
        }

        for (unsigned int index = 0; index < m_format->nb_streams; ++index) {
            const AVMediaType type = m_format->streams[index]->codecpar->codec_type;
            if (type == AVMEDIA_TYPE_VIDEO && m_video_stream < 0)
                m_video_stream = static_cast<int>(index);
            else if (type == AVMEDIA_TYPE_AUDIO && m_audio_stream < 0)
                m_audio_stream = static_cast<int>(index);
        }
        if (m_video_stream < 0) {
            m_last_error = "BIK input contains no video stream";
            return;
        }

        if (!open_decoder(m_video_stream, m_video_codec, "video")) return;
        if (m_audio_stream >= 0 && !open_decoder(m_audio_stream, m_audio_codec, "audio")) {
            // Keep video usable if this BIK revision has unsupported audio.
            avcodec_free_context(&m_audio_codec);
            m_audio_stream = -1;
            m_last_error.clear();
        }
        if (m_audio_codec && !open_audio_resampler()) {
            avcodec_free_context(&m_audio_codec);
            m_audio_stream = -1;
            m_last_error.clear();
        }

        const AVStream* video = m_format->streams[m_video_stream];
        m_info.width = m_video_codec->width;
        m_info.height = m_video_codec->height;
        const AVRational rate = av_guess_frame_rate(m_format,
            const_cast<AVStream*>(video), nullptr);
        if (rate.num > 0 && rate.den > 0)
            m_info.fps = av_q2d(rate);
        if (m_format->duration != AV_NOPTS_VALUE && m_format->duration > 0)
            m_info.duration_sec = static_cast<double>(m_format->duration) / AV_TIME_BASE;
        if (m_video_codec->codec && m_video_codec->codec->name)
            m_info.codec = m_video_codec->codec->name;
        if (m_audio_codec) {
            m_info.has_audio = true;
            m_info.audio_sample_rate = m_audio_codec->sample_rate;
            m_info.audio_channels = m_audio_codec->ch_layout.nb_channels;
        }

        m_packet = av_packet_alloc();
        m_decoded_frame = av_frame_alloc();
        if (!m_packet || !m_decoded_frame) {
            m_last_error = "FFmpeg could not allocate packet/frame buffers";
            return;
        }
        m_good = true;
    }

    bool open_decoder(int stream_index, AVCodecContext*& context, const char* label) {
        AVStream* stream = m_format->streams[stream_index];
        const AVCodec* decoder = avcodec_find_decoder(stream->codecpar->codec_id);
        if (!decoder) {
            m_last_error = std::string("FFmpeg has no BIK ") + label + " decoder";
            return false;
        }
        context = avcodec_alloc_context3(decoder);
        if (!context) {
            m_last_error = std::string("FFmpeg could not allocate the ") + label + " decoder";
            return false;
        }
        int result = avcodec_parameters_to_context(context, stream->codecpar);
        if (result < 0) {
            set_error(std::string("FFmpeg could not read ") + label + " stream parameters", result);
            return false;
        }
        context->thread_count = 1;
        result = avcodec_open2(context, decoder, nullptr);
        if (result < 0) {
            set_error(std::string("FFmpeg could not start the ") + label + " decoder", result);
            return false;
        }
        return true;
    }

    bool open_audio_resampler() {
        AVChannelLayout output_layout{};
        const int channels = std::max(1, m_audio_codec->ch_layout.nb_channels);
        av_channel_layout_default(&output_layout, channels);
        const int result = swr_alloc_set_opts2(
            &m_audio_resampler,
            &output_layout, AV_SAMPLE_FMT_FLT, m_audio_codec->sample_rate,
            &m_audio_codec->ch_layout, m_audio_codec->sample_fmt,
            m_audio_codec->sample_rate, 0, nullptr);
        av_channel_layout_uninit(&output_layout);
        if (result < 0 || !m_audio_resampler || swr_init(m_audio_resampler) < 0) {
            m_last_error = "FFmpeg could not configure BIK audio conversion";
            return false;
        }
        return true;
    }

    bool decode_until_video() {
        while (m_video_frames.empty() && !m_decoder_flushed) {
            if (m_demux_eof) {
                flush_decoders();
                break;
            }
            const int result = av_read_frame(m_format, m_packet);
            if (result == AVERROR_EOF) {
                m_demux_eof = true;
                continue;
            }
            if (result < 0) {
                set_error("FFmpeg failed while reading BIK packet", result);
                m_demux_eof = true;
                continue;
            }
            decode_packet();
            av_packet_unref(m_packet);
        }
        return !m_video_frames.empty();
    }

    bool decode_until_audio() {
        while (m_audio_frames.empty() && !m_decoder_flushed) {
            if (m_demux_eof) {
                flush_decoders();
                break;
            }
            const int result = av_read_frame(m_format, m_packet);
            if (result == AVERROR_EOF) {
                m_demux_eof = true;
                continue;
            }
            if (result < 0) {
                set_error("FFmpeg failed while reading BIK packet", result);
                m_demux_eof = true;
                continue;
            }
            decode_packet();
            av_packet_unref(m_packet);
        }
        return !m_audio_frames.empty();
    }

    void decode_packet() {
        AVCodecContext* decoder = nullptr;
        if (m_packet->stream_index == m_video_stream)
            decoder = m_video_codec;
        else if (m_packet->stream_index == m_audio_stream)
            decoder = m_audio_codec;
        if (!decoder) return;

        int result = avcodec_send_packet(decoder, m_packet);
        if (result == AVERROR(EAGAIN)) {
            receive_frames(decoder);
            result = avcodec_send_packet(decoder, m_packet);
        }
        if (result < 0) {
            if (result != AVERROR_INVALIDDATA)
                set_error("FFmpeg rejected a BIK packet", result);
            return;
        }
        receive_frames(decoder);
    }

    void receive_frames(AVCodecContext* decoder) {
        while (true) {
            const int result = avcodec_receive_frame(decoder, m_decoded_frame);
            if (result == AVERROR(EAGAIN) || result == AVERROR_EOF) return;
            if (result < 0) {
                set_error("FFmpeg failed to decode a BIK frame", result);
                return;
            }
            if (decoder == m_video_codec)
                queue_video_frame();
            else
                queue_audio_frame();
            av_frame_unref(m_decoded_frame);
        }
    }

    void queue_video_frame() {
        const int width = m_decoded_frame->width;
        const int height = m_decoded_frame->height;
        if (width <= 0 || height <= 0 || width > kMaxVideoDimension ||
            height > kMaxVideoDimension ||
            static_cast<uint64_t>(width) * static_cast<uint64_t>(height) >
                std::numeric_limits<std::size_t>::max() / 4u) {
            m_last_error = "BIK decoder reported invalid video dimensions";
            return;
        }

        VideoFrame output;
        output.width = width;
        output.height = height;
        output.rgba.resize(static_cast<std::size_t>(width) * height * 4u);
        uint8_t* destination[] = {output.rgba.data(), nullptr, nullptr, nullptr};
        int strides[] = {width * 4, 0, 0, 0};
        m_scaler = sws_getCachedContext(
            m_scaler, width, height, static_cast<AVPixelFormat>(m_decoded_frame->format),
            width, height, AV_PIX_FMT_RGBA, SWS_BILINEAR, nullptr, nullptr, nullptr);
        if (!m_scaler || sws_scale(m_scaler, m_decoded_frame->data,
                                   m_decoded_frame->linesize, 0, height,
                                   destination, strides) <= 0) {
            m_last_error = "FFmpeg could not convert a BIK frame to RGBA";
            return;
        }

        const AVStream* stream = m_format->streams[m_video_stream];
        const int64_t pts = m_decoded_frame->best_effort_timestamp;
        if (pts != AV_NOPTS_VALUE)
            output.timestamp_sec = pts * av_q2d(stream->time_base);
        else
            output.timestamp_sec = m_next_video_timestamp;
        if (m_info.fps > 0.0)
            m_next_video_timestamp = output.timestamp_sec + 1.0 / m_info.fps;
        while (m_video_frames.size() >= kMaxQueuedVideoFrames)
            m_video_frames.pop_front();
        m_video_frames.push_back(std::move(output));
    }

    void queue_audio_frame() {
        if (!m_audio_resampler || m_decoded_frame->nb_samples <= 0) return;
        const int channels = m_info.audio_channels;
        const int rate = m_info.audio_sample_rate;
        const int output_capacity = av_rescale_rnd(
            swr_get_delay(m_audio_resampler, m_audio_codec->sample_rate) +
                m_decoded_frame->nb_samples,
            rate, m_audio_codec->sample_rate, AV_ROUND_UP);
        if (output_capacity <= 0 || channels <= 0 || rate <= 0) return;

        VideoAudioFrame output;
        output.sample_rate = rate;
        output.channels = channels;
        output.samples.resize(static_cast<std::size_t>(output_capacity) * channels);
        uint8_t* destination[] = {
            reinterpret_cast<uint8_t*>(output.samples.data()), nullptr, nullptr, nullptr
        };
        const int converted = swr_convert(
            m_audio_resampler, destination, output_capacity,
            const_cast<const uint8_t**>(m_decoded_frame->extended_data),
            m_decoded_frame->nb_samples);
        if (converted <= 0) {
            output.samples.clear();
            return;
        }
        output.samples.resize(static_cast<std::size_t>(converted) * channels);

        const AVStream* stream = m_format->streams[m_audio_stream];
        const int64_t pts = m_decoded_frame->best_effort_timestamp;
        output.timestamp_sec = pts != AV_NOPTS_VALUE
            ? pts * av_q2d(stream->time_base) : m_next_audio_timestamp;
        m_next_audio_timestamp = output.timestamp_sec +
            static_cast<double>(converted) / static_cast<double>(rate);
        while (m_audio_frames.size() >= kMaxQueuedAudioFrames)
            m_audio_frames.pop_front();
        m_audio_frames.push_back(std::move(output));
    }

    void flush_decoders() {
        if (m_decoder_flushed) return;
        if (m_video_codec) {
            avcodec_send_packet(m_video_codec, nullptr);
            receive_frames(m_video_codec);
        }
        if (m_audio_codec) {
            avcodec_send_packet(m_audio_codec, nullptr);
            receive_frames(m_audio_codec);
        }
        m_decoder_flushed = true;
    }

    void set_error(const std::string& operation, int error_code) {
        m_last_error = operation + ": " + ffmpeg_error(error_code);
    }

    void close() {
        if (m_scaler) sws_freeContext(m_scaler);
        if (m_audio_resampler) swr_free(&m_audio_resampler);
        if (m_packet) av_packet_free(&m_packet);
        if (m_decoded_frame) av_frame_free(&m_decoded_frame);
        if (m_video_codec) avcodec_free_context(&m_video_codec);
        if (m_audio_codec) avcodec_free_context(&m_audio_codec);
        if (m_format) avformat_close_input(&m_format);
        if (m_io) avio_context_free(&m_io);
        m_good = false;
    }

    static int read_input(void* opaque, uint8_t* buffer, int size) {
        auto* stream = static_cast<BikVideoStream*>(opaque);
        if (!stream || !stream->m_input || size <= 0) return AVERROR(EINVAL);
        const std::size_t read = stream->m_input->read(buffer, static_cast<std::size_t>(size));
        if (read == 0) return AVERROR_EOF;
        return static_cast<int>(std::min<std::size_t>(read, static_cast<std::size_t>(size)));
    }

    static int64_t seek_input(void* opaque, int64_t offset, int whence) {
        auto* stream = static_cast<BikVideoStream*>(opaque);
        if (!stream || !stream->m_input) return AVERROR(EINVAL);
        if (whence & AVSEEK_SIZE) {
            const std::uint64_t size = stream->m_input->size();
            return size > static_cast<std::uint64_t>(INT64_MAX)
                ? AVERROR(EOVERFLOW) : static_cast<int64_t>(size);
        }
        whence &= ~AVSEEK_FORCE;
        int64_t target = offset;
        if (whence == SEEK_CUR)
            target += static_cast<int64_t>(stream->m_input->tell());
        else if (whence == SEEK_END)
            target += static_cast<int64_t>(stream->m_input->size());
        else if (whence != SEEK_SET)
            return AVERROR(EINVAL);
        if (target < 0 || !stream->m_input->seek(static_cast<std::uint64_t>(target)))
            return AVERROR(EINVAL);
        return static_cast<int64_t>(stream->m_input->tell());
    }

    ByteStreamPtr m_input;
    AVFormatContext* m_format = nullptr;
    AVIOContext* m_io = nullptr;
    AVCodecContext* m_video_codec = nullptr;
    AVCodecContext* m_audio_codec = nullptr;
    AVPacket* m_packet = nullptr;
    AVFrame* m_decoded_frame = nullptr;
    SwsContext* m_scaler = nullptr;
    SwrContext* m_audio_resampler = nullptr;
    int m_video_stream = -1;
    int m_audio_stream = -1;
    bool m_good = false;
    bool m_demux_eof = false;
    bool m_decoder_flushed = false;
    double m_next_video_timestamp = 0.0;
    double m_next_audio_timestamp = 0.0;
    VideoStreamInfo m_info;
    std::string m_last_error;
    std::deque<VideoFrame> m_video_frames;
    std::deque<VideoAudioFrame> m_audio_frames;
};

#endif

} // namespace

std::unique_ptr<VideoStream> stream_bik(const std::string& input_path) {
    return stream_bik(input_path, nullptr);
}

std::unique_ptr<VideoStream> stream_bik(const std::string& input_path, std::string* error) {
    if (error) error->clear();
    auto input = stream_file(input_path);
    if (!input) {
        if (error) *error = "Could not open BIK input file: " + input_path;
        return nullptr;
    }
    return stream_bik(std::move(input), error);
}

std::unique_ptr<VideoStream> stream_bik(ByteStreamPtr input, std::string* error) {
    if (error) error->clear();
#if defined(SUNDER_EMBED_FFMPEG)
    auto stream = std::make_unique<BikVideoStream>(std::move(input));
    if (!stream->good()) {
        if (error) *error = stream->last_error();
        return nullptr;
    }
    return stream;
#else
    (void)input;
    if (error) *error = "Sunder was built without the FFmpeg library backend";
    return nullptr;
#endif
}

} // namespace sunder
