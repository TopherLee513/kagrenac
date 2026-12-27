#include "godowind/runtime.hpp"

#include <godot_cpp/classes/os.hpp>

#include <sunder/bik_converter.hpp>

#include <algorithm>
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

} // namespace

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
    const fs::path cache = fs::path(gd_to_std(user_dir)) / "data_files" / m_game_id / "Video";
    fs::create_directories(cache, ec);
    if (ec) {
        m_last_error = "Could not create converted video cache: " + cache.string() + ": " + ec.message();
        return {};
    }
    const fs::path output = cache / (input.stem().string() + "_480x270_10.ogv");
    const godot::String resource_path = godot::String("user://data_files/") + std_to_gd(m_game_id) +
        "/Video/" + std_to_gd(output.filename().string());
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
                const fs::path cache = fs::path(user_dir) / "data_files" / game_id / "Video";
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
                        result = "user://data_files/" + game_id + "/Video/" + output.filename().string();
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
