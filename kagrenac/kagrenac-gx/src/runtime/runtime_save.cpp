#include "godowind/runtime.hpp"

#include <wraithguard/core/tes3_save.hpp>

#include <nlohmann/json.hpp>

namespace godowind {
namespace {

std::string to_std(const godot::String& value) {
    const godot::CharString utf8 = value.utf8();
    return std::string(utf8.get_data(), utf8.length());
}

godot::String to_godot(const std::string& value) {
    return godot::String::utf8(value.c_str());
}

} // namespace

godot::Dictionary GodowindRuntime::read_godowind_save(const godot::String& save_path) const {
    godot::Dictionary result;
    result["readable"] = false;
    wraithguard::tes3::SaveOverlay save;
    std::string error;
    if (!wraithguard::tes3::read_godowind_save(to_std(save_path), save, error)) {
        result["error"] = to_godot(error);
        return result;
    }

    godot::PackedStringArray required_plugins;
    for (const auto& plugin : save.required_plugins)
        required_plugins.push_back(to_godot(plugin));
    godot::Dictionary doors;
    for (const auto& [id, is_open] : save.door_open_states)
        doors[to_godot(id)] = is_open;

    result["readable"] = true;
    result["format"] = "Godowind save";
    result["game"] = "tes3";
    result["required_plugins"] = required_plugins;
    result["elapsed_game_seconds"] = static_cast<int64_t>(save.elapsed_game_seconds);
    result["game_hour"] = save.game_hour;
    result["year"] = save.year;
    result["month"] = save.month;
    result["day"] = save.day;
    result["weather_id"] = save.weather_id;
    result["current_cell"] = to_godot(save.current_cell);
    result["player_position"] = godot::Vector3(save.player_position[0],
        save.player_position[1], save.player_position[2]);
    result["player_yaw"] = save.player_yaw;
    result["is_interior"] = save.is_interior;
    result["grid_x"] = save.grid_x;
    result["grid_y"] = save.grid_y;
    result["door_open_states"] = doors;
    result["runtime_state_json"] = to_godot(save.runtime_state_json);
    result["has_player_transform"] = true;
    result["metadata_parsed"] = true;
    result["time_played_seconds"] = static_cast<double>(save.elapsed_game_seconds);
    result["description"] = "Godowind portable Morrowind save";
    try {
        const auto runtime_state = nlohmann::json::parse(save.runtime_state_json);
        const auto player = runtime_state.value("player_state", nlohmann::json::object());
        if (player.is_object()) {
            result["character_name"] = to_godot(player.value("character_name", std::string{}));
            result["class_name"] = to_godot(player.value("class_name", std::string{}));
            result["level"] = player.value("level", 0);
            result["current_health"] = player.value("health", 0.0f);
            result["maximum_health"] = player.value("max_health", 0.0f);
            result["current_magicka"] = player.value("magicka", 0.0f);
            result["current_fatigue"] = player.value("fatigue", 0.0f);
        }
    } catch (const std::exception&) {
        // The core reader already validates the JSON object; leave optional
        // character metadata unavailable when an older payload omits it.
    }
    return result;
}

bool GodowindRuntime::write_godowind_save(const godot::String& save_path,
        const godot::String& snapshot_json) {
    m_last_error.clear();
    try {
        const auto snapshot = nlohmann::json::parse(to_std(snapshot_json));
        if (!snapshot.is_object()) {
            m_last_error = "Godowind save snapshot must be a JSON object.";
            return false;
        }
        wraithguard::tes3::SaveOverlay save;
        save.required_plugins = snapshot.value("required_plugins", std::vector<std::string>{});
        save.elapsed_game_seconds = snapshot.value("elapsed_game_seconds", std::uint64_t{});
        save.game_hour = snapshot.value("game_hour", 8.0f);
        save.year = snapshot.value("year", 427);
        save.month = snapshot.value("month", static_cast<std::uint8_t>(8));
        save.day = snapshot.value("day", static_cast<std::uint8_t>(16));
        save.weather_id = snapshot.value("weather_id", static_cast<std::uint8_t>(0));
        save.current_cell = snapshot.value("current_cell", std::string{});
        const auto position = snapshot.value("player_position", nlohmann::json::array());
        if (!position.is_array() || position.size() != 3) {
            m_last_error = "Godowind save snapshot requires a three-component player_position.";
            return false;
        }
        for (std::size_t axis = 0; axis < 3; ++axis)
            save.player_position[axis] = position[axis].get<float>();
        save.player_yaw = snapshot.value("player_yaw", 0.0f);
        save.is_interior = snapshot.value("is_interior", false);
        save.grid_x = snapshot.value("grid_x", 0);
        save.grid_y = snapshot.value("grid_y", 0);
        const auto runtime_state = snapshot.value("runtime_state", nlohmann::json::object());
        if (!runtime_state.is_object()) {
            m_last_error = "Godowind save snapshot runtime_state must be a JSON object.";
            return false;
        }
        save.runtime_state_json = runtime_state.dump();
        const auto doors = snapshot.value("door_open_states", nlohmann::json::object());
        if (!doors.is_object()) {
            m_last_error = "Godowind save snapshot door_open_states must be an object.";
            return false;
        }
        for (auto it = doors.begin(); it != doors.end(); ++it) {
            if (!it.value().is_boolean()) {
                m_last_error = "Godowind save door states must be boolean values.";
                return false;
            }
            save.door_open_states.emplace_back(it.key(), it.value().get<bool>());
        }
        std::string error;
        if (!wraithguard::tes3::write_godowind_save(save, to_std(save_path), error)) {
            m_last_error = std::move(error);
            return false;
        }
        return true;
    } catch (const std::exception& exception) {
        m_last_error = std::string("Invalid Godowind save snapshot: ") + exception.what();
        return false;
    }
}

} // namespace godowind
