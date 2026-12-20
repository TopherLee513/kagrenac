#pragma once

#include "keening/core/format.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace keening {

/** Recognition metadata only. Save payload parsing is intentionally separate
 * from ESMReader because ESS and OMW save containers are not plugins. */
struct SaveGameDescriptor {
    SaveGameFormat format = SaveGameFormat::Unknown;
    GameId game = GameId::Unknown;
    std::string path;
    std::uint64_t file_size = 0;
    std::string character_name;
    std::string class_name;
    std::string current_cell;
    std::string description;
    std::int32_t level = 0;
    std::int32_t year = 0;
    std::int32_t month = 0;
    std::int32_t day = 0;
    float game_hour = 0.0f;
    double time_played_seconds = 0.0;
    float current_health = 0.0f;
    float maximum_health = 0.0f;
    float current_fatigue = 0.0f;
    float maximum_fatigue = 0.0f;
    float current_magicka = 0.0f;
    float maximum_magicka = 0.0f;
    std::vector<float> attributes;
    std::vector<float> maximum_attributes;
    float position_x = 0.0f;
    float position_y = 0.0f;
    float position_z = 0.0f;
    float rotation_x = 0.0f;
    float rotation_y = 0.0f;
    float rotation_z = 0.0f;
    std::int32_t grid_x = 0;
    std::int32_t grid_y = 0;
    bool has_player_transform = false;
    bool is_interior = false;
    std::vector<std::string> required_plugins;
    std::vector<std::uint8_t> screenshot;
    bool metadata_parsed = false;
};

/** Identifies supported save-family extensions without misreading them as ESM. */
class SaveGameReader {
public:
    bool probe(const std::string& path, SaveGameDescriptor& result,
               std::string& error) const;
};

} // namespace keening
