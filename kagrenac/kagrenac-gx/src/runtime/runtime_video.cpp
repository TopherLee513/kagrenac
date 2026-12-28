#include "godowind/runtime.hpp"

#include <godot_cpp/classes/os.hpp>

#include <sunder/bik_converter.hpp>

#include <algorithm>
#include <cctype>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <set>
#include <string_view>
#include <system_error>
#include <utility>

namespace fs = std::filesystem;

namespace godowind {
namespace {

std::string gd_to_std(const godot::String& value) {
    const godot::CharString utf8 = value.utf8();
    return std::string(utf8.get_data(), utf8.length());
}

godot::String std_to_gd(const std::string& value) {
    return godot::String::utf8(value.c_str());
}

std::string lower_copy(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    return value;
}

} // namespace

bool GodowindRuntime::open_media_archive(const godot::String& archive_path) {
    m_last_error.clear();
    const std::string path = gd_to_std(archive_path);
    if (path.empty() || !fs::is_regular_file(path)) {
        m_media_archive.reset();
        m_last_error = "BSA archive path is empty or does not exist";
        return false;
    }
    m_media_archive = sunder::stream_bsa(path);
    if (!m_media_archive || !m_media_archive->is_open()) {
        m_media_archive.reset();
        m_last_error = "Sunder could not open the BSA archive: " + path;
        return false;
    }
    return true;
}

godot::PackedStringArray GodowindRuntime::list_media_archive_entries() const {
    godot::PackedStringArray entries;
    if (!m_media_archive || !m_media_archive->is_open()) return entries;
    for (const auto& name : m_media_archive->list_files())
        entries.push_back(std_to_gd(name));
    return entries;
}

godot::PackedByteArray GodowindRuntime::read_media_archive_entry(const godot::String& entry_path) {
    godot::PackedByteArray output;
    m_last_error.clear();
    if (!m_media_archive || !m_media_archive->is_open()) {
        m_last_error = "No media BSA archive is open";
        return output;
    }
    const std::string entry_name = gd_to_std(entry_path);
    auto stream = m_media_archive->open_entry(entry_name);
    if (!stream || !stream->good()) {
        m_last_error = "Could not read BSA entry: " + entry_name;
        return output;
    }
    const auto bytes = stream->read_all();
    if (bytes.empty()) {
        m_last_error = "BSA entry is empty or unreadable: " + entry_name;
        return output;
    }
    output.resize(static_cast<int64_t>(bytes.size()));
    std::memcpy(output.ptrw(), bytes.data(), bytes.size());
    return output;
}

bool GodowindRuntime::convert_video_to_ogv(
    const godot::String& input_path, const godot::String& output_path) {
    m_last_error.clear();
    const fs::path input(gd_to_std(input_path));
    const fs::path output(gd_to_std(output_path));
    std::error_code ec;
    if (!fs::is_regular_file(input, ec)) {
        m_last_error = "Video source does not exist: " + input.string();
        return false;
    }
    if (fs::exists(output, ec)) {
        m_last_error = "Refusing to overwrite video output: " + output.string();
        return false;
    }
    fs::create_directories(output.parent_path(), ec);
    if (ec) {
        m_last_error = "Could not create video output folder: " + output.parent_path().string();
        return false;
    }
    sunder::BikConverter converter;
    if (!converter.is_available()) {
        m_last_error = "Sunder could not find FFmpeg or an embedded video backend";
        return false;
    }
    if (!converter.convert_to_ogv(input.string(), output.string()) || !fs::is_regular_file(output, ec)) {
        fs::remove(output, ec);
        m_last_error = "Sunder failed to convert video to OGV: " + input.filename().string();
        return false;
    }
    return true;
}

godot::PackedStringArray GodowindRuntime::list_intro_videos() const {
    godot::PackedStringArray out;
    const godot::String intro = find_video_path("mw_intro.bik");
    if (!intro.is_empty()) out.push_back(intro);
    return out;
}

godot::String GodowindRuntime::find_video_path(const godot::String& filename) const {
    if (m_data_files.empty()) return {};
    const fs::path data(m_data_files);
    const fs::path dirs[] = {
        data / "Video",
        data / "video",
        data.parent_path() / "Video",
        data.parent_path() / "video",
    };
    const std::string wanted = lower_copy(gd_to_std(filename));
    for (const fs::path& dir : dirs) {
        std::error_code ec;
        if (!fs::is_directory(dir, ec)) continue;
        for (fs::directory_iterator it(dir, ec), end; it != end && !ec; it.increment(ec)) {
            if (!it->is_regular_file(ec)) continue;
            if (lower_copy(it->path().filename().string()) == wanted)
                return std_to_gd(it->path().string());
        }
    }
    return {};
}

godot::String GodowindRuntime::menu_video_path() const {
    return find_video_path("mw_menu.bik");
}

godot::String GodowindRuntime::convert_bik_to_ogv(const godot::String& bik_path) {
    m_last_error.clear();
    const fs::path input(gd_to_std(bik_path));
    std::error_code ec;
    if (!fs::is_regular_file(input, ec)) {
        m_last_error = "Video not found: " + input.string();
        return {};
    }
    static const std::set<std::string> supported_games = {"tes3", "tes4", "fo3", "fnv"};
    if (!supported_games.contains(m_game_id)) {
        m_last_error = "Unknown game id '" + m_game_id + "'; cannot place converted video cache.";
        return {};
    }
    const godot::String user_dir = godot::OS::get_singleton()->get_user_data_dir();
    const fs::path cache = fs::path(gd_to_std(user_dir)) / m_game_id / "data_files" / "video";
    fs::create_directories(cache, ec);
    if (ec) {
        m_last_error = "Could not create converted video cache: " + cache.string() + ": " + ec.message();
        return {};
    }
    const fs::path output = cache / (input.stem().string() + "_480x270_10.ogv");
    const godot::String resource_path = godot::String("user://") + std_to_gd(m_game_id) +
        "/data_files/video/" + std_to_gd(output.filename().string());
    const auto is_ogg_file = [](const fs::path& path) {
        std::ifstream stream(path, std::ios::binary);
        char signature[4]{};
        stream.read(signature, sizeof(signature));
        return stream.gcount() == static_cast<std::streamsize>(sizeof(signature)) &&
            std::string_view(signature, sizeof(signature)) == "OggS";
    };
    if (fs::is_regular_file(output, ec) && is_ogg_file(output)) {
        const auto in_time = fs::last_write_time(input, ec);
        const auto out_time = fs::last_write_time(output, ec);
        if (!ec && out_time >= in_time) return resource_path;
    }
    sunder::BikConverter converter;
    if (!converter.is_available()) {
        m_last_error = "FFmpeg video support is unavailable; the BIK video cannot play";
        return {};
    }
    if (!converter.convert_to_ogv(input.string(), output.string()) || !is_ogg_file(output)) {
        fs::remove(output, ec);
        m_last_error = "Could not create a playable Ogg/Theora stream from " +
            input.filename().string() + "; the Android FFmpeg build needs libtheora and libvorbis encoders";
        return {};
    }
    return resource_path;
}

bool GodowindRuntime::start_bik_conversion(const godot::String& bik_path) {
    const std::string input_path = gd_to_std(bik_path);
    {
        const std::lock_guard<std::mutex> lock(m_bik_conversion_mutex);
        if (m_bik_conversion_stop || m_bik_conversion_running.load() || m_bik_conversion_pending)
            return false;
        m_bik_conversion_input = input_path;
        m_bik_conversion_game_id = m_game_id;
        m_bik_conversion_user_dir = gd_to_std(godot::OS::get_singleton()->get_user_data_dir());
        m_bik_conversion_result.clear();
        m_bik_conversion_error.clear();
        m_bik_conversion_pending = true;
        m_bik_conversion_started = true;
        m_bik_conversion_progress.store(0.0f);
        m_bik_conversion_running.store(true);
    }
    if (!m_bik_conversion_thread.joinable())
        m_bik_conversion_thread = std::thread(&GodowindRuntime::bik_conversion_worker, this);
    m_bik_conversion_condition.notify_one();
    return true;
}

bool GodowindRuntime::start_bik_stream(const godot::String& bik_path) {
    const std::string input_path = gd_to_std(bik_path);
    if (input_path.empty()) {
        m_last_error = "BIK stream source path is empty";
        return false;
    }

    stop_bik_stream();
    {
        const std::lock_guard<std::mutex> lock(m_bik_stream_mutex);
        m_bik_stream_input = input_path;
        m_bik_stream_info = {};
        m_bik_stream_error.clear();
        m_bik_video_frames.clear();
        m_bik_audio_frames.clear();
        m_bik_stream_stop = false;
        m_bik_stream_done.store(false);
        m_bik_stream_running.store(true);
    }
    m_bik_stream_thread = std::thread(&GodowindRuntime::bik_stream_worker, this);
    return true;
}

void GodowindRuntime::bik_stream_worker() {
    std::string input_path;
    {
        const std::lock_guard<std::mutex> lock(m_bik_stream_mutex);
        input_path = m_bik_stream_input;
    }

    std::string error;
    auto stream = sunder::stream_bik(input_path, &error);
    if (!stream) {
        const std::lock_guard<std::mutex> lock(m_bik_stream_mutex);
        m_bik_stream_error = error.empty() ? "Sunder could not open the BIK stream" : std::move(error);
        m_bik_stream_running.store(false);
        m_bik_stream_done.store(true);
        m_bik_stream_condition.notify_all();
        return;
    }

    {
        const std::lock_guard<std::mutex> lock(m_bik_stream_mutex);
        m_bik_stream_info = stream->info();
    }

    for (;;) {
        {
            std::unique_lock<std::mutex> lock(m_bik_stream_mutex);
            m_bik_stream_condition.wait(lock, [this]() {
                return m_bik_stream_stop ||
                    (m_bik_video_frames.size() < 3 && m_bik_audio_frames.size() < 8);
            });
            if (m_bik_stream_stop) break;
        }

        sunder::VideoFrame video_frame;
        if (!stream->read_video_frame(video_frame)) {
            const std::lock_guard<std::mutex> lock(m_bik_stream_mutex);
            m_bik_stream_error = stream->last_error();
            m_bik_stream_running.store(false);
            m_bik_stream_done.store(true);
            m_bik_stream_condition.notify_all();
            return;
        }

        {
            const std::lock_guard<std::mutex> lock(m_bik_stream_mutex);
            if (m_bik_stream_stop) break;
            m_bik_video_frames.push_back(std::move(video_frame));
        }
        m_bik_stream_condition.notify_all();

        while (true) {
            {
                const std::lock_guard<std::mutex> lock(m_bik_stream_mutex);
                if (m_bik_stream_stop || m_bik_audio_frames.size() >= 8) break;
            }
            sunder::VideoAudioFrame audio_frame;
            if (!stream->read_audio_frame(audio_frame)) break;
            {
                const std::lock_guard<std::mutex> lock(m_bik_stream_mutex);
                if (m_bik_stream_stop) break;
                m_bik_audio_frames.push_back(std::move(audio_frame));
            }
            m_bik_stream_condition.notify_all();
        }
    }

    const std::lock_guard<std::mutex> lock(m_bik_stream_mutex);
    m_bik_stream_running.store(false);
    m_bik_stream_done.store(true);
    m_bik_stream_condition.notify_all();
}

godot::Dictionary GodowindRuntime::get_bik_stream_status() const {
    godot::Dictionary status;
    const std::lock_guard<std::mutex> lock(m_bik_stream_mutex);
    status["running"] = m_bik_stream_running.load();
    status["done"] = m_bik_stream_done.load();
    status["error"] = std_to_gd(m_bik_stream_error);
    status["width"] = m_bik_stream_info.width;
    status["height"] = m_bik_stream_info.height;
    status["fps"] = m_bik_stream_info.fps;
    status["duration"] = m_bik_stream_info.duration_sec;
    status["has_audio"] = m_bik_stream_info.has_audio;
    status["audio_sample_rate"] = m_bik_stream_info.audio_sample_rate;
    status["audio_channels"] = m_bik_stream_info.audio_channels;
    status["queued_video_frames"] = static_cast<int64_t>(m_bik_video_frames.size());
    status["queued_audio_frames"] = static_cast<int64_t>(m_bik_audio_frames.size());
    return status;
}

godot::Dictionary GodowindRuntime::pop_bik_video_frame() {
    godot::Dictionary result;
    sunder::VideoFrame frame;
    {
        const std::lock_guard<std::mutex> lock(m_bik_stream_mutex);
        if (m_bik_video_frames.empty()) return result;
        frame = std::move(m_bik_video_frames.front());
        m_bik_video_frames.pop_front();
    }
    m_bik_stream_condition.notify_all();

    godot::PackedByteArray pixels;
    pixels.resize(static_cast<int64_t>(frame.rgba.size()));
    if (!frame.rgba.empty())
        std::memcpy(pixels.ptrw(), frame.rgba.data(), frame.rgba.size());
    result["pixels"] = pixels;
    result["width"] = frame.width;
    result["height"] = frame.height;
    result["timestamp"] = frame.timestamp_sec;
    return result;
}

godot::Dictionary GodowindRuntime::pop_bik_audio_frame() {
    godot::Dictionary result;
    sunder::VideoAudioFrame frame;
    {
        const std::lock_guard<std::mutex> lock(m_bik_stream_mutex);
        if (m_bik_audio_frames.empty()) return result;
        frame = std::move(m_bik_audio_frames.front());
        m_bik_audio_frames.pop_front();
    }
    m_bik_stream_condition.notify_all();

    godot::PackedFloat32Array samples;
    samples.resize(static_cast<int64_t>(frame.samples.size()));
    for (int64_t i = 0; i < samples.size(); ++i)
        samples.set(i, frame.samples[static_cast<std::size_t>(i)]);
    result["samples"] = samples;
    result["sample_rate"] = frame.sample_rate;
    result["channels"] = frame.channels;
    result["timestamp"] = frame.timestamp_sec;
    return result;
}

void GodowindRuntime::stop_bik_stream() {
    {
        const std::lock_guard<std::mutex> lock(m_bik_stream_mutex);
        m_bik_stream_stop = true;
    }
    m_bik_stream_condition.notify_all();
    if (m_bik_stream_thread.joinable()) m_bik_stream_thread.join();
    {
        const std::lock_guard<std::mutex> lock(m_bik_stream_mutex);
        m_bik_video_frames.clear();
        m_bik_audio_frames.clear();
        m_bik_stream_running.store(false);
        m_bik_stream_done.store(true);
    }
}

void GodowindRuntime::bik_conversion_worker() {
    for (;;) {
        std::string input_path;
        std::string game_id;
        std::string user_dir;
        {
            std::unique_lock<std::mutex> lock(m_bik_conversion_mutex);
            m_bik_conversion_condition.wait(lock, [this]() {
                return m_bik_conversion_stop || m_bik_conversion_pending;
            });
            if (m_bik_conversion_stop) return;
            input_path = m_bik_conversion_input;
            game_id = m_bik_conversion_game_id;
            user_dir = m_bik_conversion_user_dir;
            m_bik_conversion_pending = false;
        }

        std::string result;
        std::string error;
        try {
            const fs::path input(input_path);
            std::error_code ec;
            if (!fs::is_regular_file(input, ec)) {
                error = "Video not found: " + input.string();
            } else if (game_id != "tes3" && game_id != "tes4" && game_id != "fo3" && game_id != "fnv") {
                error = "Unknown game id '" + game_id + "'; cannot place converted video cache.";
            } else {
                const fs::path cache = fs::path(user_dir) / game_id / "data_files" / "video";
                fs::create_directories(cache, ec);
                if (ec) {
                    error = "Could not create converted video cache: " + cache.string() + ": " + ec.message();
                } else {
                    const fs::path output = cache / (input.stem().string() + "_480x270_10.ogv");
                    const auto is_ogg_file = [](const fs::path& path) {
                        std::ifstream stream(path, std::ios::binary);
                        char signature[4]{};
                        stream.read(signature, sizeof(signature));
                        return stream.gcount() == static_cast<std::streamsize>(sizeof(signature)) &&
                            std::string_view(signature, sizeof(signature)) == "OggS";
                    };
                    bool cached = false;
                    if (fs::is_regular_file(output, ec) && is_ogg_file(output)) {
                        const auto in_time = fs::last_write_time(input, ec);
                        const auto out_time = fs::last_write_time(output, ec);
                        cached = !ec && out_time >= in_time;
                    }
                    if (!cached) {
                        sunder::BikConverter converter;
                        if (!converter.is_available()) {
                            error = "FFmpeg video support is unavailable; the BIK video cannot play";
                        } else if (!converter.convert_to_ogv(input.string(), output.string(), [this](float progress) {
                            m_bik_conversion_progress.store(std::clamp(progress, 0.0f, 1.0f));
                        }) || !is_ogg_file(output)) {
                            fs::remove(output, ec);
                            error = "Could not create a playable Ogg/Theora stream from " +
                                input.filename().string() + "; this FFmpeg build needs libtheora and libvorbis encoders";
                        }
                    }
                    if (error.empty())
                        result = "user://" + game_id + "/data_files/video/" + output.filename().string();
                }
            }
        } catch (const std::exception& exception) {
            error = std::string("BIK conversion failed: ") + exception.what();
        } catch (...) {
            error = "BIK conversion failed with an unknown worker error";
        }
        bool converted = false;
        {
            const std::lock_guard<std::mutex> lock(m_bik_conversion_mutex);
            converted = !result.empty();
            m_bik_conversion_result = std::move(result);
            m_bik_conversion_error = std::move(error);
            if (converted) m_bik_conversion_progress.store(1.0f);
            m_bik_conversion_running.store(false);
        }
    }
}

godot::Dictionary GodowindRuntime::get_bik_conversion_status() {
    godot::Dictionary status;
    const std::lock_guard<std::mutex> lock(m_bik_conversion_mutex);
    const bool running = m_bik_conversion_running.load();
    status["running"] = running;
    status["done"] = m_bik_conversion_started && !running;
    status["progress"] = m_bik_conversion_progress.load();
    status["path"] = std_to_gd(m_bik_conversion_result);
    status["error"] = std_to_gd(m_bik_conversion_error);
    return status;
}

} // namespace godowind
