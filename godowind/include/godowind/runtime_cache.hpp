#pragma once

#include <keening/tes3/world_data.hpp>

#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string.hpp>

#include <string>
#include <vector>

namespace godowind {

struct BakedWorldCache {
    keening::tes3::WorldData world;
    std::vector<std::string> plugin_load_order;
};

/** Load the first valid project/runtime TES3 .km file, if one is available. */
bool load_baked_world_cache(const std::string& game_id,
                            const godot::PackedStringArray& selected_plugins,
                            BakedWorldCache& result);

/** Serialize a merged TES3 world and its ordered source plugin names. */
godot::String save_baked_world_cache(const keening::tes3::WorldData& world,
                                     const std::vector<std::string>& plugin_load_order,
                                     const std::string& game_id,
                                     const godot::String& output_path,
                                     std::string& error);

} // namespace godowind
