/**
 * @file keening/src/core/record_api.cpp
 * @brief record api.
 */

// keening/src/core/record_api.cpp
#include "keening/core/record_api.hpp"
#include "keening/tes3/record_parser.hpp"
#include "keening/tes3/world_data.hpp"

namespace keening {

json RecordAPI::get_record(const std::string& path, 
                          const std::string& type, 
                          size_t index) {
    GameAwareReader reader;
    if (!reader.load_types(path, {type})) {
        return json::object();
    }
    
    // Use the game context to get the correct record type
    const auto* ctx = reader.context();
    if (!ctx) return json::object();
    
    // Parse records
    tes3::RecordParser parser;
    tes3::WorldData world;
    
    // Match against game-specific type names
    if (type == ctx->land_type()) {
        parser.parse_lands(reader.esm_reader(), world.lands);
        if (index < world.lands.size()) {
            return RecordSerializer::to_json(world.lands[index]);
        }
    } else if (type == ctx->cell_type()) {
        parser.parse_cells(reader.esm_reader(), world.cells);
        if (index < world.cells.size()) {
            return RecordSerializer::to_json(world.cells[index]);
        }
    } else if (type == ctx->npc_type()) {
        parser.parse_npcs(reader.esm_reader(), world.npcs);
        if (index < world.npcs.size()) {
            return RecordSerializer::to_json(world.npcs[index]);
        }
    } else if (type == ctx->static_type()) {
        parser.parse_statics(reader.esm_reader(), world.statics);
        if (index < world.statics.size()) {
            return RecordSerializer::to_json(world.statics[index]);
        }
    } else if (type == ctx->weapon_type()) {
        parser.parse_weapons(reader.esm_reader(), world.weapons);
        if (index < world.weapons.size()) {
            return RecordSerializer::to_json(world.weapons[index]);
        }
    } else if (type == ctx->armor_type()) {
        parser.parse_armors(reader.esm_reader(), world.armors);
        if (index < world.armors.size()) {
            return RecordSerializer::to_json(world.armors[index]);
        }
    }
    // ... handle all other types
    
    return json::object();
}

json RecordAPI::get_records_by_type(const std::string& path, 
                                   const std::string& type) {
    GameAwareReader reader;
    if (!reader.load_types(path, {type})) {
        return json::array();
    }
    
    const auto* ctx = reader.context();
    if (!ctx) return json::array();
    
    tes3::RecordParser parser;
    tes3::WorldData world;
    
    if (type == ctx->land_type()) {
        parser.parse_lands(reader.esm_reader(), world.lands);
        return RecordSerializer::to_json_array(world.lands);
    } else if (type == ctx->cell_type()) {
        parser.parse_cells(reader.esm_reader(), world.cells);
        return RecordSerializer::to_json_array(world.cells);
    } else if (type == ctx->npc_type()) {
        parser.parse_npcs(reader.esm_reader(), world.npcs);
        return RecordSerializer::to_json_array(world.npcs);
    }
    // ... handle all other types
    
    return json::array();
}

json RecordAPI::get_all_records(const std::string& path) {
    GameAwareReader reader;
    if (!reader.load(path)) {
        return json::object();
    }
    
    tes3::RecordParser parser;
    tes3::WorldData world;
    parser.parse_all(reader.esm_reader(), world);
    
    return RecordSerializer::world_to_json(world);
}

json RecordAPI::get_header(const std::string& path) {
    GameAwareReader reader;
    if (!reader.load_header_only(path)) {
        return json::object();
    }
    
    json j;
    j["plugin_name"] = reader.get_plugin_name();
    j["file_path"] = reader.get_file_path();
    j["is_master"] = reader.is_master();
    j["game_id"] = game_id_to_string(reader.game_id());
    j["format"] = esm_format_string(reader.format());
    j["version"] = reader.get_hedr().version;
    j["author"] = reader.get_hedr().author;
    j["description"] = reader.get_hedr().description;
    j["num_records"] = reader.get_hedr().num_records;
    
    json masters = json::array();
    for (const auto& m : reader.get_hedr().masters) {
        masters.push_back({{"name", m.name}, {"size", m.size}});
    }
    j["masters"] = masters;
    
    return j;
}

json RecordAPI::get_type_counts(const std::string& path) {
    GameAwareReader reader;
    if (!reader.load_header_only(path)) {
        return json::object();
    }
    
    json j;
    for (const auto& [type, count] : reader.get_type_counts()) {
        j[type] = count;
    }
    return j;
}

} // namespace keening
