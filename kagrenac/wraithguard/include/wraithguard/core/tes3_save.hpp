#pragma once

#include <array>
#include <string>
#include <vector>
#include <cstdint>
#include <utility>

namespace wraithguard::tes3 {

/** Runtime changes loaded after the ordered plugin world. Save-specific binary
 * readers populate required_plugins and these overlay fields; the .ess and
 * .omwsave readers are not implemented yet. */
struct SaveOverlay {
    std::vector<std::string> required_plugins;
    std::uint64_t elapsed_game_seconds = 0;
    float game_hour = 8.0f;
    std::int32_t year = 427;
    std::uint8_t month = 8;
    std::uint8_t day = 16;
    std::uint8_t weather_id = 0;
    std::string current_cell;
    std::array<float, 3> player_position{};
    float player_yaw = 0.0f;
    bool is_interior = false;
    std::int32_t grid_x = 0;
    std::int32_t grid_y = 0;
    /** JSON object containing quest, script, actor, and other runtime state. */
    std::string runtime_state_json = "{}";
    std::vector<std::pair<std::string, bool>> door_open_states;
};

/** Starts with user order, then appends save-required plugins not already
 * present. The save overlay itself is applied after this plugin layer. */
std::vector<std::string> append_save_plugins(
    const std::vector<std::string>& user_order,
    const std::vector<std::string>& save_required_plugins);

/** Versioned Godowind JSON save envelope (.kwsave). */
bool write_godowind_save(const SaveOverlay& save, const std::string& path,
                         std::string& error);
bool read_godowind_save(const std::string& path, SaveOverlay& save,
                        std::string& error);

} // namespace wraithguard::tes3
