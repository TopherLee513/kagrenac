#include <wraithguard/core/tes3_save.hpp>

#include <algorithm>
#include <cctype>
#include <fstream>
#include <nlohmann/json.hpp>

namespace wraithguard::tes3 {
namespace {
std::string fold(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    return value;
}
} // namespace

std::vector<std::string> append_save_plugins(
    const std::vector<std::string>& user_order,
    const std::vector<std::string>& save_required_plugins) {
    std::vector<std::string> result = user_order;
    std::vector<std::string> keys;
    keys.reserve(result.size() + save_required_plugins.size());
    for (const auto& plugin : result) keys.push_back(fold(plugin));
    for (const auto& plugin : save_required_plugins) {
        const auto key = fold(plugin);
        if (plugin.empty() || std::find(keys.begin(), keys.end(), key) != keys.end()) continue;
        keys.push_back(key);
        result.push_back(plugin);
    }
    return result;
}

bool write_godowind_save(const SaveOverlay& save, const std::string& path,
                         std::string& error) {
    error.clear();
    nlohmann::json root;
    root["format"] = "KagrenacGodowindSave";
    root["version"] = 1;
    root["game"] = "tes3";
    root["required_plugins"] = save.required_plugins;
    root["elapsed_game_seconds"] = save.elapsed_game_seconds;
    root["date"] = {{"year", save.year}, {"month", save.month}, {"day", save.day}};
    root["weather_id"] = save.weather_id;
    root["current_cell"] = save.current_cell;
    root["player_position"] = save.player_position;
    root["player_yaw"] = save.player_yaw;
    root["door_open_states"] = nlohmann::json::object();
    for (const auto& [key, is_open] : save.door_open_states)
        root["door_open_states"][key] = is_open;
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output) {
        error = "Could not open Godowind save for writing";
        return false;
    }
    output << root.dump(2) << '\n';
    if (!output) {
        error = "Could not write Godowind save";
        return false;
    }
    return true;
}

bool read_godowind_save(const std::string& path, SaveOverlay& save,
                        std::string& error) {
    error.clear();
    try {
        std::ifstream input(path, std::ios::binary);
        if (!input) {
            error = "Could not open Godowind save";
            return false;
        }
        const auto root = nlohmann::json::parse(input);
        if (root.value("format", std::string{}) != "KagrenacGodowindSave"
            || root.value("version", 0) != 1 || root.value("game", std::string{}) != "tes3") {
            error = "Unsupported Godowind save format or version";
            return false;
        }
        SaveOverlay parsed;
        parsed.required_plugins = root.value("required_plugins", std::vector<std::string>{});
        parsed.elapsed_game_seconds = root.value("elapsed_game_seconds", std::uint64_t{});
        const auto date = root.value("date", nlohmann::json::object());
        parsed.year = date.value("year", 427);
        parsed.month = date.value("month", 8);
        parsed.day = date.value("day", 16);
        parsed.weather_id = root.value("weather_id", 0);
        parsed.current_cell = root.value("current_cell", std::string{});
        parsed.player_position = root.value("player_position", std::array<float, 3>{});
        parsed.player_yaw = root.value("player_yaw", 0.0f);
        const auto doors = root.value("door_open_states", nlohmann::json::object());
        for (auto it = doors.begin(); it != doors.end(); ++it)
            parsed.door_open_states.emplace_back(it.key(), it.value().get<bool>());
        save = std::move(parsed);
        return true;
    } catch (const std::exception& exception) {
        error = std::string("Invalid Godowind save: ") + exception.what();
        return false;
    }
}

} // namespace wraithguard::tes3
