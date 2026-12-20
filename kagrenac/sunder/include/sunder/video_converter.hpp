/**
 * @file sunder/include/sunder/video_converter.hpp
 * @brief Video conversion interfaces and output configuration.
 */

// sunder/include/sunder/video_converter.hpp
// DEPRECATED: VideoConverter was a parallel deepseek sketch that duplicated
// BikConverter and never worked correctly. This header is a thin compatibility
// shim around BikConverter. New code should use BikConverter directly.
#pragma once

#include "sunder/bik_converter.hpp"

#include <functional>
#include <string>
#include <vector>

namespace sunder {

class VideoConverter {
public:
    VideoConverter() = default;
    ~VideoConverter() = default;

    static void set_ffmpeg_path(const std::string& path) {
        instance().set_ffmpeg_path(path);
    }
    static void set_output_format(const std::string&) {}
    static void set_quality(int) {}
    static void set_bitrate(int) {}

    bool convert_to_ogv(const std::string& in, const std::string& out,
                        std::function<void(float)> progress = nullptr) {
        return instance().convert_to_ogv(in, out, progress);
    }
    bool convert_to_mp4(const std::string& in, const std::string& out,
                        std::function<void(float)> progress = nullptr) {
        return instance().convert_to_mp4(in, out, progress);
    }
    bool convert_to_format(const std::string& in, const std::string& out,
                           const std::string& format,
                           std::function<void(float)> progress = nullptr) {
        VideoFormat f = VideoFormat::OGV;
        if (format == "mp4") f = VideoFormat::MP4;
        else if (format == "webm") f = VideoFormat::WEBM;
        return instance().convert(in, out, f, progress);
    }

    size_t batch_convert(const std::vector<std::string>& inputs,
                         const std::string& output_dir,
                         const std::string& format = "ogv",
                         std::function<void(size_t, size_t)> progress = nullptr) {
        VideoFormat f = VideoFormat::OGV;
        if (format == "mp4") f = VideoFormat::MP4;
        else if (format == "webm") f = VideoFormat::WEBM;
        auto bridge = [&](int a, int b) {
            if (progress) progress(static_cast<size_t>(a), static_cast<size_t>(b));
        };
        return static_cast<size_t>(instance().batch_convert(inputs, output_dir, f, bridge));
    }

    using VideoInfo = sunder::VideoInfo;
    VideoInfo get_info(const std::string& path) { return instance().get_info(path); }

    static bool is_bik_file(const std::string& path) { return BikConverter::is_bik_file(path); }
    static bool is_supported_video(const std::string& path) { return BikConverter::is_video_file(path); }
    static bool ffmpeg_available() { return instance().is_available(); }

private:
    static BikConverter& instance() {
        static BikConverter c;
        return c;
    }
};

} // namespace sunder
