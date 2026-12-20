/**
 * @file sunder/include/sunder/bik_converter.hpp
 * @brief Bink video decoding and conversion interfaces.
 */

// sunder/include/sunder/bik_converter.hpp
#pragma once

#include <functional>
#include <string>
#include <vector>
#include <memory>
#include <atomic>

namespace sunder {

enum class VideoFormat { OGV, MP4, WEBM };

struct VideoInfo {
    std::string video_codec;
    std::string audio_codec;
    int width = 0;
    int height = 0;
    double duration = 0.0;
    int fps = 0;
    int bitrate = 0;
    int audio_sample_rate = 0;
    int audio_channels = 0;
};

struct VideoConversionOptions {
    VideoFormat format = VideoFormat::OGV;
    int video_bitrate = 0; // 0 = auto
    int audio_bitrate = 0; // 0 = auto
    int fps = 0; // 0 = original
    int width = 0; // 0 = original
    int height = 0; // 0 = original
    bool preserve_aspect_ratio = true;
    std::function<void(float)> progress = nullptr;
};

class BikConverter {
public:
    BikConverter();
    ~BikConverter();

    // ─── Availability ──────────────────────────────────────────────────────
    
    bool is_available() const { return m_available; }
    std::string ffmpeg_path() const { return m_ffmpeg_path; }
    void set_ffmpeg_path(const std::string& path);
    void add_search_dir(const std::string& dir);

    // ─── Single Conversion ─────────────────────────────────────────────────
    
    bool convert_to_ogv(const std::string& input, const std::string& output,
                        std::function<void(float)> progress = nullptr);
    
    bool convert_to_mp4(const std::string& input, const std::string& output,
                        std::function<void(float)> progress = nullptr);
    
    bool convert_to_webm(const std::string& input, const std::string& output,
                         std::function<void(float)> progress = nullptr);
    
    bool convert(const std::string& input, const std::string& output,
                 VideoFormat format = VideoFormat::OGV,
                 std::function<void(float)> progress = nullptr);
    
    bool convert(const std::string& input, const std::string& output,
                 const VideoConversionOptions& options);

    // ─── Batch Conversion ──────────────────────────────────────────────────
    
    int batch_convert(const std::string& input_dir, const std::string& output_dir,
                      VideoFormat format = VideoFormat::OGV,
                      bool preserve_structure = true,
                      std::function<void(int, int)> progress = nullptr);
    
    int batch_convert(const std::vector<std::string>& inputs,
                      const std::string& output_dir,
                      VideoFormat format = VideoFormat::OGV,
                      std::function<void(int, int)> progress = nullptr);

    // ─── Info ──────────────────────────────────────────────────────────────
    
    VideoInfo get_info(const std::string& input);
    VideoInfo get_info(const std::vector<uint8_t>& data);
    
    // ─── Detection ─────────────────────────────────────────────────────────
    
    static bool is_bik_file(const std::string& path);
    static bool is_video_file(const std::string& path);

    // ─── Cancellation ──────────────────────────────────────────────────────
    
    void cancel() { m_cancelled = true; }
    bool is_cancelled() const { return m_cancelled; }
    void reset_cancel() { m_cancelled = false; }

private:
    std::string m_ffmpeg_path;
    bool m_available = false;
    std::vector<std::string> m_search_dirs;
    std::atomic<bool> m_cancelled{false};

    std::string find_ffmpeg() const;
    std::vector<std::string> build_argv(const std::string& input, const std::string& output,
                                        VideoFormat format,
                                        const VideoConversionOptions& options) const;
    bool execute_argv(const std::vector<std::string>& argv,
                      std::function<void(float)> progress = nullptr) const;
    std::string build_command(const std::string& input, const std::string& output,
                              VideoFormat format) const;
    bool execute(const std::string& cmd, std::function<void(float)> progress = nullptr) const;
    static std::string extension_for(VideoFormat f);
};

} // namespace sunder
