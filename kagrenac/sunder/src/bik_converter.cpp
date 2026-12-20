/**
 * @file sunder/src/bik_converter.cpp
 * @brief bik converter.
 */

// sunder/src/bik_converter.cpp
// BIK (and general) video conversion.
// Preferred path: statically linked libav* (SUNDER_EMBED_FFMPEG).
// Fallback: shell out to a system ffmpeg binary (SUNDER_USE_FFMPEG_EXECUTABLE).

#include "sunder/bik_converter.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <vector>

#if !defined(_WIN32)
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace fs = std::filesystem;

#if defined(SUNDER_EMBED_FFMPEG)
extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/avutil.h>
#include <libavutil/imgutils.h>
#include <libavutil/opt.h>
#include <libswscale/swscale.h>
#include <libswresample/swresample.h>
}
#endif

namespace sunder {
namespace {

static bool ends_with_ci(const std::string& s, const std::string& suf) {
    if (s.size() < suf.size()) return false;
    for (size_t i = 0; i < suf.size(); ++i) {
        char a = static_cast<char>(std::tolower(static_cast<unsigned char>(s[s.size() - suf.size() + i])));
        char b = static_cast<char>(std::tolower(static_cast<unsigned char>(suf[i])));
        if (a != b) return false;
    }
    return true;
}

static std::string ogv_playback_filter(const VideoConversionOptions& options) {
    std::string filter;
    if (options.width > 0 && options.height > 0) {
        filter = "scale=w='min(" + std::to_string(options.width) +
            ",iw)':h='min(" + std::to_string(options.height) +
            ",ih)':force_original_aspect_ratio=decrease:force_divisible_by=2";
    }
    if (options.fps > 0) {
        if (!filter.empty()) filter += ',';
        filter += "fps=" + std::to_string(options.fps);
    }
    return filter;
}

#if defined(SUNDER_EMBED_FFMPEG)

// Embedded Android conversion emits portable codecs in the requested
// container. An MP4 renamed to .ogv is not playable.
static bool embed_transcode(const std::string& input, const std::string& output,
                            VideoFormat format, const VideoConversionOptions& options,
                                   std::function<void(float)> progress,
                                   std::atomic<bool>* cancelled) {
    AVFormatContext* ifmt = nullptr;
    AVFormatContext* ofmt = nullptr;
    AVCodecContext* vdec = nullptr;
    AVCodecContext* venc = nullptr;
    AVCodecContext* adec = nullptr;
    AVCodecContext* aenc = nullptr;
    SwsContext* sws = nullptr;
    SwrContext* swr = nullptr;
    int video_stream = -1;
    int audio_stream = -1;
    int out_v_index = -1;
    int out_a_index = -1;
    AVRational video_input_rate{25, 1};
    int ret = 0;
    bool ok = false;
    const bool ogv = format == VideoFormat::OGV;
    const char* output_format = ogv ? "ogg" : "mp4";

    if ((ret = avformat_open_input(&ifmt, input.c_str(), nullptr, nullptr)) < 0) {
        std::cerr << "[BikConverter] avformat_open_input failed: " << input << "\n";
        return false;
    }
    if ((ret = avformat_find_stream_info(ifmt, nullptr)) < 0) {
        std::cerr << "[BikConverter] avformat_find_stream_info failed\n";
        goto cleanup;
    }

    for (unsigned i = 0; i < ifmt->nb_streams; ++i) {
        auto type = ifmt->streams[i]->codecpar->codec_type;
        if (type == AVMEDIA_TYPE_VIDEO && video_stream < 0)
            video_stream = static_cast<int>(i);
        else if (type == AVMEDIA_TYPE_AUDIO && audio_stream < 0)
            audio_stream = static_cast<int>(i);
    }
    if (video_stream < 0) {
        std::cerr << "[BikConverter] no video stream in " << input << "\n";
        goto cleanup;
    }
    if (audio_stream < 0) {
        std::cerr << "[BikConverter] warning: no audio stream in " << input
                  << " (video-only output)\n";
    }

    // Video decoder
    {
        const AVCodec* decoder = avcodec_find_decoder(ifmt->streams[video_stream]->codecpar->codec_id);
        if (!decoder) {
            std::cerr << "[BikConverter] video decoder not found\n";
            goto cleanup;
        }
        vdec = avcodec_alloc_context3(decoder);
        avcodec_parameters_to_context(vdec, ifmt->streams[video_stream]->codecpar);
        // The Godot caller may run this converter on a worker while the game
        // still renders and plays audio. Bound FFmpeg's internal pool instead
        // of letting each codec claim every logical CPU.
        vdec->thread_count = 2;
        if (avcodec_open2(vdec, decoder, nullptr) < 0) {
            std::cerr << "[BikConverter] avcodec_open2(video decoder) failed\n";
            goto cleanup;
        }
    }

    // Audio decoder (optional)
    if (audio_stream >= 0) {
        const AVCodec* decoder = avcodec_find_decoder(ifmt->streams[audio_stream]->codecpar->codec_id);
        if (!decoder) {
            std::cerr << "[BikConverter] warning: audio decoder not found; dropping audio\n";
            audio_stream = -1;
        } else {
            adec = avcodec_alloc_context3(decoder);
            avcodec_parameters_to_context(adec, ifmt->streams[audio_stream]->codecpar);
            adec->thread_count = 1;
            if (avcodec_open2(adec, decoder, nullptr) < 0) {
                std::cerr << "[BikConverter] warning: audio decoder open failed; dropping audio\n";
                avcodec_free_context(&adec);
                adec = nullptr;
                audio_stream = -1;
            }
        }
    }

    if (format == VideoFormat::WEBM) {
        std::cerr << "[BikConverter] embedded Android backend does not encode WebM\n";
        goto cleanup;
    }
    if (avformat_alloc_output_context2(&ofmt, nullptr, output_format, output.c_str()) < 0 || !ofmt) {
        std::cerr << "[BikConverter] cannot create " << output_format << " output context\n";
        goto cleanup;
    }

    // Ogg/Theora with Vorbis audio is the portable Android playback profile.
    {
        const AVCodec* encoder = ogv
            ? avcodec_find_encoder_by_name("libtheora")
            : avcodec_find_encoder(AV_CODEC_ID_MPEG4);
        if (!encoder) {
            std::cerr << "[BikConverter] " << (ogv ? "libtheora" : "mpeg4")
                      << " encoder missing in embedded FFmpeg\n";
            goto cleanup;
        }
        AVStream* out_stream = avformat_new_stream(ofmt, encoder);
        if (!out_stream) goto cleanup;
        out_v_index = out_stream->index;

        venc = avcodec_alloc_context3(encoder);
        venc->thread_count = 2;
        double resize_scale = 1.0;
        if (options.preserve_aspect_ratio && options.width > 0 && options.height > 0) {
            resize_scale = std::min({1.0,
                static_cast<double>(options.width) / vdec->width,
                static_cast<double>(options.height) / vdec->height});
        } else if (options.width > 0 && options.height > 0) {
            resize_scale = std::min(static_cast<double>(options.width) / vdec->width,
                                    static_cast<double>(options.height) / vdec->height);
        }
        venc->width = std::max(2, static_cast<int>(vdec->width * resize_scale) & ~1);
        venc->height = std::max(2, static_cast<int>(vdec->height * resize_scale) & ~1);
        venc->pix_fmt = AV_PIX_FMT_YUV420P;
        video_input_rate = av_guess_frame_rate(ifmt, ifmt->streams[video_stream], nullptr);
        if (video_input_rate.num <= 0 || video_input_rate.den <= 0)
            video_input_rate = AVRational{25, 1};
        AVRational output_rate = video_input_rate;
        if (options.fps > 0 && av_q2d(video_input_rate) > options.fps)
            output_rate = AVRational{options.fps, 1};
        venc->time_base = av_inv_q(output_rate);
        if (venc->time_base.num <= 0 || venc->time_base.den <= 0)
            venc->time_base = AVRational{1, 25};
        venc->framerate = output_rate;
        venc->bit_rate = 2'000'000;
        if (ofmt->oformat->flags & AVFMT_GLOBALHEADER)
            venc->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;

        if (avcodec_open2(venc, encoder, nullptr) < 0) {
            std::cerr << "[BikConverter] avcodec_open2(video encoder) failed\n";
            goto cleanup;
        }
        avcodec_parameters_from_context(out_stream->codecpar, venc);
        out_stream->time_base = venc->time_base;
    }

    // Match the container's supported audio codec.
    if (audio_stream >= 0 && adec) {
        const AVCodec* encoder = ogv
            ? avcodec_find_encoder_by_name("libvorbis")
            : avcodec_find_encoder(AV_CODEC_ID_AAC);
        if (!encoder) {
            std::cerr << "[BikConverter] warning: " << (ogv ? "libvorbis" : "AAC")
                      << " encoder missing; dropping audio\n";
            audio_stream = -1;
        } else {
            AVStream* out_stream = avformat_new_stream(ofmt, encoder);
            if (!out_stream) {
                audio_stream = -1;
            } else {
                out_a_index = out_stream->index;
                aenc = avcodec_alloc_context3(encoder);
                aenc->thread_count = 1;
                aenc->sample_rate = adec->sample_rate > 0 ? adec->sample_rate : 44100;
                // Prefer stereo 44.1k for broad player support
                if (aenc->sample_rate < 8000) aenc->sample_rate = 44100;
                av_channel_layout_default(&aenc->ch_layout, 2);
                aenc->sample_fmt = AV_SAMPLE_FMT_FLTP;
                aenc->bit_rate = 192000;
                aenc->time_base = AVRational{1, aenc->sample_rate};
                if (ofmt->oformat->flags & AVFMT_GLOBALHEADER)
                    aenc->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;

                // Prefer planar float; avcodec_open2 will reject if unsupported and we drop audio below.
                // Do not read AVCodec.sample_fmts (deprecated in FFmpeg 8+ / libavcodec 61+).

                if (avcodec_open2(aenc, encoder, nullptr) < 0) {
                    std::cerr << "[BikConverter] warning: audio encoder open failed; dropping audio\n";
                    avcodec_free_context(&aenc);
                    aenc = nullptr;
                    audio_stream = -1;
                    out_a_index = -1;
                } else {
                    avcodec_parameters_from_context(out_stream->codecpar, aenc);
                    out_stream->time_base = aenc->time_base;

                    // Resampler: decoder layout → encoder layout
                    ret = swr_alloc_set_opts2(
                        &swr,
                        &aenc->ch_layout, aenc->sample_fmt, aenc->sample_rate,
                        &adec->ch_layout, adec->sample_fmt, adec->sample_rate,
                        0, nullptr);
                    if (ret < 0 || !swr || swr_init(swr) < 0) {
                        std::cerr << "[BikConverter] warning: swr_init failed; dropping audio\n";
                        if (swr) { swr_free(&swr); swr = nullptr; }
                        avcodec_free_context(&aenc);
                        aenc = nullptr;
                        audio_stream = -1;
                        out_a_index = -1;
                    }
                }
            }
        }
    }

    if (!(ofmt->oformat->flags & AVFMT_NOFILE)) {
        if (avio_open(&ofmt->pb, output.c_str(), AVIO_FLAG_WRITE) < 0) {
            std::cerr << "[BikConverter] avio_open failed: " << output << "\n";
            goto cleanup;
        }
    }
    if (avformat_write_header(ofmt, nullptr) < 0) {
        std::cerr << "[BikConverter] write_header failed\n";
        goto cleanup;
    }

    sws = sws_getContext(vdec->width, vdec->height, vdec->pix_fmt,
                         venc->width, venc->height, venc->pix_fmt,
                         SWS_BILINEAR, nullptr, nullptr, nullptr);

    {
        AVPacket* ipkt = av_packet_alloc();
        AVPacket* opkt = av_packet_alloc();
        AVFrame* vframe = av_frame_alloc();
        AVFrame* yuv = av_frame_alloc();
        AVFrame* aframe = av_frame_alloc();
        AVFrame* aout = av_frame_alloc();
        yuv->format = venc->pix_fmt;
        yuv->width = venc->width;
        yuv->height = venc->height;
        av_frame_get_buffer(yuv, 32);

        int64_t vpts = 0;
        int64_t last_output_pts = -1;
        int64_t apts = 0;
        int64_t total = ifmt->streams[video_stream]->nb_frames;
        if (total <= 0) total = 1;

        auto flush_audio_encoder = [&]() {
            if (!aenc || out_a_index < 0) return;
            avcodec_send_frame(aenc, nullptr);
            while (avcodec_receive_packet(aenc, opkt) == 0) {
                av_packet_rescale_ts(opkt, aenc->time_base, ofmt->streams[out_a_index]->time_base);
                opkt->stream_index = out_a_index;
                av_interleaved_write_frame(ofmt, opkt);
                av_packet_unref(opkt);
            }
        };

        while (av_read_frame(ifmt, ipkt) >= 0) {
            if (cancelled && cancelled->load()) {
                av_packet_unref(ipkt);
                break;
            }

            if (ipkt->stream_index == video_stream) {
                if (avcodec_send_packet(vdec, ipkt) >= 0) {
                    while (avcodec_receive_frame(vdec, vframe) == 0) {
                        const int64_t frame_index = vpts++;
                        int64_t input_pts = vframe->best_effort_timestamp;
                        const bool missing_input_pts = input_pts == AV_NOPTS_VALUE;
                        if (missing_input_pts) input_pts = frame_index;
                        const AVRational input_time_base = missing_input_pts
                            ? av_inv_q(video_input_rate) : ifmt->streams[video_stream]->time_base;
                        const int64_t output_pts = av_rescale_q(input_pts, input_time_base,
                                                                venc->time_base);
                        if (output_pts <= last_output_pts) continue;
                        last_output_pts = output_pts;
                        sws_scale(sws, vframe->data, vframe->linesize, 0, vdec->height,
                                  yuv->data, yuv->linesize);
                        yuv->pts = output_pts;
                        if (avcodec_send_frame(venc, yuv) < 0) continue;
                        while (avcodec_receive_packet(venc, opkt) == 0) {
                            av_packet_rescale_ts(opkt, venc->time_base,
                                                 ofmt->streams[out_v_index]->time_base);
                            opkt->stream_index = out_v_index;
                            av_interleaved_write_frame(ofmt, opkt);
                            av_packet_unref(opkt);
                        }
                        if (progress)
                            progress(std::min(0.99f, static_cast<float>(frame_index + 1) / static_cast<float>(total)));
                    }
                }
            } else if (audio_stream >= 0 && ipkt->stream_index == audio_stream && adec && aenc && swr) {
                if (avcodec_send_packet(adec, ipkt) >= 0) {
                    while (avcodec_receive_frame(adec, aframe) == 0) {
                        aout->format = aenc->sample_fmt;
                        aout->sample_rate = aenc->sample_rate;
                        av_channel_layout_copy(&aout->ch_layout, &aenc->ch_layout);
                        int dst_nb = av_rescale_rnd(
                            swr_get_delay(swr, adec->sample_rate) + aframe->nb_samples,
                            aenc->sample_rate, adec->sample_rate, AV_ROUND_UP);
                        if (dst_nb <= 0) continue;
                        if (av_frame_get_buffer(aout, 0) < 0) continue;
                        int converted = swr_convert(swr,
                            aout->data, dst_nb,
                            (const uint8_t**)aframe->data, aframe->nb_samples);
                        if (converted < 0) {
                            av_frame_unref(aout);
                            continue;
                        }
                        aout->nb_samples = converted;
                        aout->pts = apts;
                        apts += converted;
                        if (avcodec_send_frame(aenc, aout) >= 0) {
                            while (avcodec_receive_packet(aenc, opkt) == 0) {
                                av_packet_rescale_ts(opkt, aenc->time_base,
                                                     ofmt->streams[out_a_index]->time_base);
                                opkt->stream_index = out_a_index;
                                av_interleaved_write_frame(ofmt, opkt);
                                av_packet_unref(opkt);
                            }
                        }
                        av_frame_unref(aout);
                    }
                }
            }
            av_packet_unref(ipkt);
        }

        // Flush video
        avcodec_send_frame(venc, nullptr);
        while (avcodec_receive_packet(venc, opkt) == 0) {
            av_packet_rescale_ts(opkt, venc->time_base, ofmt->streams[out_v_index]->time_base);
            opkt->stream_index = out_v_index;
            av_interleaved_write_frame(ofmt, opkt);
            av_packet_unref(opkt);
        }
        flush_audio_encoder();

        av_write_trailer(ofmt);
        av_packet_free(&ipkt);
        av_packet_free(&opkt);
        av_frame_free(&vframe);
        av_frame_free(&yuv);
        av_frame_free(&aframe);
        av_frame_free(&aout);
        ok = true;
        if (progress) progress(1.0f);
        if (audio_stream >= 0 && aenc)
            std::cerr << "[BikConverter] wrote video+audio → " << output << "\n";
        else
            std::cerr << "[BikConverter] wrote video-only → " << output << "\n";
    }

cleanup:
    if (sws) sws_freeContext(sws);
    if (swr) swr_free(&swr);
    if (vdec) avcodec_free_context(&vdec);
    if (venc) avcodec_free_context(&venc);
    if (adec) avcodec_free_context(&adec);
    if (aenc) avcodec_free_context(&aenc);
    if (ifmt) avformat_close_input(&ifmt);
    if (ofmt) {
        if (!(ofmt->oformat->flags & AVFMT_NOFILE) && ofmt->pb)
            avio_closep(&ofmt->pb);
        avformat_free_context(ofmt);
    }
    return ok;
}

#endif // SUNDER_EMBED_FFMPEG

} // namespace

BikConverter::BikConverter() {
#if defined(SUNDER_EMBED_FFMPEG)
    m_available = true;
    m_ffmpeg_path = "(embedded libav)";
#else
    m_ffmpeg_path = find_ffmpeg();
    m_available = !m_ffmpeg_path.empty();
#endif
}

BikConverter::~BikConverter() = default;

void BikConverter::set_ffmpeg_path(const std::string& path) {
    if (fs::exists(path)) {
        m_ffmpeg_path = path;
        m_available = true;
    }
}

void BikConverter::add_search_dir(const std::string& dir) {
    m_search_dirs.push_back(dir);
#if !defined(SUNDER_EMBED_FFMPEG)
    if (!m_available) {
        m_ffmpeg_path = find_ffmpeg();
        m_available = !m_ffmpeg_path.empty();
    }
#endif
}

std::string BikConverter::find_ffmpeg() const {
#if !defined(SUNDER_USE_FFMPEG_EXECUTABLE)
    return {};
#else
    std::vector<std::string> candidates;
    if (const char* env = std::getenv("SUNDER_FFMPEG"))
        candidates.emplace_back(env);
#if defined(FFMPEG_EXECUTABLE)
    // Path baked in at configure time (CMake find_program)
    candidates.emplace_back(FFMPEG_EXECUTABLE);
#endif
    for (const auto& d : m_search_dirs) {
        candidates.push_back((fs::path(d) / "ffmpeg").string());
        candidates.push_back((fs::path(d) / "ffmpeg.exe").string());
    }
    candidates.insert(candidates.end(), {
        "./ffmpeg", "./ffmpeg.exe", "ffmpeg",
        "/data/data/com.termux/files/usr/bin/ffmpeg",
        "/usr/bin/ffmpeg", "/usr/local/bin/ffmpeg",
        "/opt/homebrew/bin/ffmpeg",
    });
    for (const auto& p : candidates) {
        std::error_code ec;
        if (fs::exists(p, ec) && !fs::is_directory(p, ec))
            return p;
    }
    if (FILE* pipe = popen("command -v ffmpeg 2>/dev/null", "r")) {
        char buf[512] = {};
        if (fgets(buf, sizeof(buf), pipe)) {
            std::string path(buf);
            while (!path.empty() && (path.back() == '\n' || path.back() == '\r'))
                path.pop_back();
            pclose(pipe);
            if (!path.empty()) return path;
        } else {
            pclose(pipe);
        }
    }
    return {};
#endif
}

std::string BikConverter::extension_for(VideoFormat f) {
    switch (f) {
        case VideoFormat::MP4:  return ".mp4";
        case VideoFormat::WEBM: return ".webm";
        case VideoFormat::OGV:
        default:                return ".ogv";
    }
}

std::vector<std::string> BikConverter::build_argv(const std::string& input, const std::string& output,
                                                   VideoFormat format,
                                                   const VideoConversionOptions& options) const {
    // Argv form — never pass through a shell (avoids injection via paths).
    // Do not use "0:a:0?" (breaks on older FFmpeg). Map all input streams; encode A/V.
    std::vector<std::string> argv;
    argv.push_back(m_ffmpeg_path);
    argv.push_back("-hide_banner");
    argv.push_back("-y");
    // Keep this utility usable on low-core mobile/desktop devices when called
    // asynchronously by the launcher. FFmpeg otherwise consumes every core.
    argv.insert(argv.end(), {"-threads", "2", "-filter_threads", "1"});
    argv.push_back("-i");
    argv.push_back(input);
    argv.insert(argv.end(), {"-map", "0"});
    switch (format) {
        case VideoFormat::OGV:
            // Theora + Vorbis — real Ogg container (not MP4 bytes with a .ogv name)
            if (const auto filter = ogv_playback_filter(options); !filter.empty())
                argv.insert(argv.end(), {"-vf", filter});
            argv.insert(argv.end(), {
                "-c:v", "libtheora", "-q:v", "7",
                "-c:a", "libvorbis", "-q:a", "5", "-ar", "44100", "-ac", "2",
                "-f", "ogg"
            });
            break;
        case VideoFormat::MP4:
            argv.insert(argv.end(), {
                "-c:v", "libx264", "-preset", "fast", "-crf", "23",
                "-c:a", "aac", "-b:a", "192k", "-ar", "44100", "-ac", "2",
                "-movflags", "+faststart",
                "-f", "mp4"
            });
            break;
        case VideoFormat::WEBM:
            argv.insert(argv.end(), {
                "-c:v", "libvpx", "-crf", "10", "-b:v", "1M",
                "-c:a", "libvorbis", "-q:a", "5", "-ar", "44100", "-ac", "2",
                "-f", "webm"
            });
            break;
    }
    argv.insert(argv.end(), {"-threads", "2"});
    argv.push_back(output);
    return argv;
}

bool BikConverter::execute_argv(const std::vector<std::string>& argv,
                                std::function<void(float)> progress) const {
    (void)progress;
    if (argv.empty()) return false;
#if defined(_WIN32)
    std::ostringstream cmd;
    for (size_t i = 0; i < argv.size(); ++i) {
        if (i) cmd << ' ';
        cmd << '"' << argv[i] << '"';
    }
    int rc = std::system(cmd.str().c_str());
    return rc == 0;
#else
    std::vector<char*> cargv;
    cargv.reserve(argv.size() + 1);
    for (const auto& s : argv)
        cargv.push_back(const_cast<char*>(s.c_str()));
    cargv.push_back(nullptr);

    pid_t pid = fork();
    if (pid < 0) {
        std::cerr << "[BikConverter] fork failed\n";
        return false;
    }
    if (pid == 0) {
        execvp(cargv[0], cargv.data());
        _exit(127);
    }
    int status = 0;
    if (waitpid(pid, &status, 0) < 0) return false;
    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
#endif
}

std::string BikConverter::build_command(const std::string& input, const std::string& output,
                                        VideoFormat format) const {
    VideoConversionOptions options;
    options.format = format;
    auto argv = build_argv(input, output, format, options);
    std::ostringstream cmd;
    for (size_t i = 0; i < argv.size(); ++i) {
        if (i) cmd << ' ';
        cmd << '"' << argv[i] << '"';
    }
    return cmd.str();
}

bool BikConverter::execute(const std::string& cmd, std::function<void(float)> progress) const {
    (void)progress;
#if defined(_WIN32)
    int rc = std::system(cmd.c_str());
    return rc == 0;
#else
    (void)cmd;
    std::cerr << "[BikConverter] execute(string) disabled on POSIX; use execute_argv\n";
    return false;
#endif
}

bool BikConverter::is_bik_file(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) return false;
    char magic[4] = {};
    file.read(magic, 4);
    return magic[0] == 'B' && magic[1] == 'I' && magic[2] == 'K' &&
           (magic[3] == 'f' || magic[3] == 'b' || magic[3] == 'i');
}

bool BikConverter::is_video_file(const std::string& path) {
    static const char* exts[] = {".bik", ".avi", ".mp4", ".mkv", ".mov", ".webm", ".ogv", ".wmv"};
    for (const char* e : exts)
        if (ends_with_ci(path, e)) return true;
    return is_bik_file(path);
}

VideoInfo BikConverter::get_info(const std::string& input) {
    VideoInfo info;
#if defined(SUNDER_EMBED_FFMPEG)
    AVFormatContext* fmt = nullptr;
    if (avformat_open_input(&fmt, input.c_str(), nullptr, nullptr) >= 0) {
        avformat_find_stream_info(fmt, nullptr);
        if (fmt->duration > 0)
            info.duration = static_cast<double>(fmt->duration) / AV_TIME_BASE;
        for (unsigned i = 0; i < fmt->nb_streams; ++i) {
            auto* p = fmt->streams[i]->codecpar;
            if (p->codec_type == AVMEDIA_TYPE_VIDEO) {
                info.width = p->width;
                info.height = p->height;
                if (const AVCodec* c = avcodec_find_decoder(p->codec_id))
                    info.video_codec = c->name;
            } else if (p->codec_type == AVMEDIA_TYPE_AUDIO) {
                info.audio_sample_rate = p->sample_rate;
                info.audio_channels = p->ch_layout.nb_channels;
                if (const AVCodec* c = avcodec_find_decoder(p->codec_id))
                    info.audio_codec = c->name;
            }
        }
        avformat_close_input(&fmt);
    }
#else
    (void)input;
#endif
    return info;
}

VideoInfo BikConverter::get_info(const std::vector<uint8_t>& data) {
    fs::path temp = fs::temp_directory_path() / "sunder_probe.bik";
    {
        std::ofstream f(temp, std::ios::binary);
        f.write(reinterpret_cast<const char*>(data.data()),
                static_cast<std::streamsize>(data.size()));
    }
    VideoInfo info = get_info(temp.string());
    std::error_code ec;
    fs::remove(temp, ec);
    return info;
}

bool BikConverter::convert_to_ogv(const std::string& input, const std::string& output,
                                  std::function<void(float)> progress) {
    VideoConversionOptions options;
    options.format = VideoFormat::OGV;
    // Godot's built-in Theora playback decodes on the CPU. Keep BIK previews
    // at 360p/15 so conversion and playback stay responsive on lower-end
    // devices; smaller sources remain at their native size.
    options.width = 640;
    options.height = 360;
    options.fps = 15;
    options.progress = std::move(progress);
    return convert(input, output, options);
}

bool BikConverter::convert_to_mp4(const std::string& input, const std::string& output,
                                  std::function<void(float)> progress) {
    return convert(input, output, VideoFormat::MP4, progress);
}

bool BikConverter::convert_to_webm(const std::string& input, const std::string& output,
                                   std::function<void(float)> progress) {
    return convert(input, output, VideoFormat::WEBM, progress);
}

bool BikConverter::convert(const std::string& input, const std::string& output,
                           VideoFormat format, std::function<void(float)> progress) {
    VideoConversionOptions opts;
    opts.format = format;
    opts.progress = progress;
    return convert(input, output, opts);
}

bool BikConverter::convert(const std::string& input, const std::string& output,
                           const VideoConversionOptions& options) {
    if (!fs::exists(input)) {
        std::cerr << "[BikConverter] input missing: " << input << "\n";
        return false;
    }
    fs::create_directories(fs::path(output).parent_path());

    VideoFormat actual_format = options.format;
    std::string actual_output = output;

    // Prefer system ffmpeg whenever available — reliable Theora+Vorbis OGV with audio.
    // Embedded libav path is for Android/APK when no ffmpeg binary exists on device.
    std::string ff = m_ffmpeg_path;
    if (ff.empty() || ff == "(embedded libav)")
        ff = find_ffmpeg();
    const bool have_system_ffmpeg = !ff.empty() && ff != "(embedded libav)";

    if (have_system_ffmpeg) {
        // Keep container extension honest (never write MP4 bytes as .ogv).
        fs::path outp(actual_output);
        if (actual_format == VideoFormat::OGV && !ends_with_ci(actual_output, ".ogv")
            && !ends_with_ci(actual_output, ".ogg")) {
            actual_output = (outp.parent_path() / (outp.stem().string() + ".ogv")).string();
        } else if (actual_format == VideoFormat::MP4 && !ends_with_ci(actual_output, ".mp4")) {
            actual_output = (outp.parent_path() / (outp.stem().string() + ".mp4")).string();
        } else if (actual_format == VideoFormat::WEBM && !ends_with_ci(actual_output, ".webm")) {
            actual_output = (outp.parent_path() / (outp.stem().string() + ".webm")).string();
        }

        std::string saved = m_ffmpeg_path;
        const_cast<BikConverter*>(this)->m_ffmpeg_path = ff;
        auto argv = build_argv(input, actual_output, actual_format, options);
        const_cast<BikConverter*>(this)->m_ffmpeg_path = saved;
        if (execute_argv(argv, options.progress))
            return true;

        // Retry without forcing -map 0 if the first attempt failed (odd stream layouts)
        std::cerr << "[BikConverter] first ffmpeg pass failed; retrying with default stream selection\n";
        std::vector<std::string> argv2;
        argv2.push_back(ff);
        argv2.push_back("-hide_banner");
        argv2.push_back("-y");
        argv2.insert(argv2.end(), {"-threads", "2", "-filter_threads", "1"});
        argv2.push_back("-i");
        argv2.push_back(input);
        if (actual_format == VideoFormat::OGV) {
            if (const auto filter = ogv_playback_filter(options); !filter.empty())
                argv2.insert(argv2.end(), {"-vf", filter});
            argv2.insert(argv2.end(), {
                "-c:v", "libtheora", "-q:v", "7",
                "-c:a", "libvorbis", "-q:a", "5", "-ar", "44100", "-ac", "2",
                "-f", "ogg"
            });
        } else if (actual_format == VideoFormat::MP4) {
            argv2.insert(argv2.end(), {
                "-c:v", "libx264", "-preset", "fast", "-crf", "23",
                "-c:a", "aac", "-b:a", "192k", "-ar", "44100", "-ac", "2",
                "-f", "mp4"
            });
        } else {
            argv2.insert(argv2.end(), {
                "-c:v", "libvpx", "-crf", "10", "-b:v", "1M",
                "-c:a", "libvorbis", "-q:a", "5", "-ar", "44100", "-ac", "2",
                "-f", "webm"
            });
        }
        argv2.insert(argv2.end(), {"-threads", "2"});
        argv2.push_back(actual_output);
        return execute_argv(argv2, options.progress);
    }

#if defined(SUNDER_EMBED_FFMPEG)
    // Keep Ogg/Theora output explicit, with Vorbis audio where available.
    // Fail clearly when this FFmpeg build lacks those encoders.
    return embed_transcode(input, actual_output, actual_format, options,
                           options.progress, &m_cancelled);
#else
    (void)actual_format;
    (void)actual_output;
#endif

    std::cerr << "[BikConverter] no ffmpeg binary and embedded convert unavailable\n";
    return false;
}

int BikConverter::batch_convert(const std::string& input_dir, const std::string& output_dir,
                                VideoFormat format, bool preserve_structure,
                                std::function<void(int, int)> progress) {
    std::vector<std::string> inputs;
    if (!fs::exists(input_dir)) return 0;
    for (auto& e : fs::recursive_directory_iterator(input_dir)) {
        if (!e.is_regular_file()) continue;
        if (!is_bik_file(e.path().string()) && !ends_with_ci(e.path().string(), ".bik"))
            continue;
        inputs.push_back(e.path().string());
    }
    (void)preserve_structure;
    return batch_convert(inputs, output_dir, format, progress);
}

int BikConverter::batch_convert(const std::vector<std::string>& inputs,
                                const std::string& output_dir,
                                VideoFormat format,
                                std::function<void(int, int)> progress) {
    fs::create_directories(output_dir);
    int done = 0;
    const int total = static_cast<int>(inputs.size());
    for (int i = 0; i < total; ++i) {
        if (m_cancelled) break;
        fs::path in(inputs[i]);
        fs::path out = fs::path(output_dir) / (in.stem().string() + extension_for(format));
        if (convert(inputs[i], out.string(), format, nullptr))
            ++done;
        if (progress) progress(i + 1, total);
    }
    return done;
}

} // namespace sunder
