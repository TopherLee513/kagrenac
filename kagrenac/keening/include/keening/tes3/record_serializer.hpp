/**
 * @file keening/include/keening/tes3/record_serializer.hpp
 * @brief record serializer.
 */

// keening/include/keening/tes3/record_serializer.hpp
#pragma once

#include "keening/core/esm_reader.hpp"
#include "keening/tes3/records.hpp"
#include "keening/tes3/world_data.hpp"
#include <nlohmann/json.hpp>
#include <string>
#include <vector>
#include <fstream>

namespace keening {

using json = nlohmann::json;

/**
 * RecordSerializer - Converts Keening records to/from JSON
 * 
 * Supports:
 *   - Single record → JSON
 *   - Record array → JSON array
 *   - WorldData → JSON object
 *   - Streaming to/from files
 */
class RecordSerializer {
public:
    RecordSerializer() = default;
    ~RecordSerializer() = default;

    // ─── Single Record ──────────────────────────────────────────
    template<typename T>
    static json to_json(const T& record);
    
    template<typename T>
    static bool from_json(const json& j, T& record);

    // ─── Record Arrays ──────────────────────────────────────────
    template<typename T>
    static json to_json_array(const std::vector<T>& records);
    
    template<typename T>
    static bool from_json_array(const json& j, std::vector<T>& records);

    // ─── WorldData ──────────────────────────────────────────────
    static json world_to_json(const tes3::WorldData& world);
    static bool world_from_json(const json& j, tes3::WorldData& world);

    // ─── File I/O ───────────────────────────────────────────────
    template<typename T>
    static bool save_to_file(const T& record, const std::string& path);
    
    template<typename T>
    static bool load_from_file(const std::string& path, T& record);
    
    template<typename T>
    static bool save_array_to_file(const std::vector<T>& records, const std::string& path);
    
    template<typename T>
    static bool load_array_from_file(const std::string& path, std::vector<T>& records);
    
    static bool save_world_to_file(const tes3::WorldData& world, const std::string& path);
    static bool load_world_from_file(const std::string& path, tes3::WorldData& world);

    /**
     * @brief Write one JSON file per populated WorldData collection (semantic fields).
     * @param world Typed parse result from RecordParser::parse_all
     * @param out_dir Directory for TYPE.json files
     * @param type_filter Optional four-char group name (e.g. "CELL", "STAT")
     * @return Number of record instances written
     */
    static size_t export_world_semantic_dir(const tes3::WorldData& world,
                                            const std::string& out_dir,
                                            const std::string& type_filter = {});

private:
    // ─── Record-specific serializers ────────────────────────────
    static json land_to_json(const tes3::LandRecord& land);
    static bool land_from_json(const json& j, tes3::LandRecord& land);
    
    static json cell_to_json(const tes3::CellRecord& cell);
    static bool cell_from_json(const json& j, tes3::CellRecord& cell);
    
    static json npc_to_json(const tes3::NPCRecord& npc);
    static bool npc_from_json(const json& j, tes3::NPCRecord& npc);
    
    static json weapon_to_json(const tes3::WeaponRecord& weapon);
    static bool weapon_from_json(const json& j, tes3::WeaponRecord& weapon);
    
    static json armor_to_json(const tes3::ArmorRecord& armor);
    static bool armor_from_json(const json& j, tes3::ArmorRecord& armor);
    
    static json static_to_json(const tes3::StaticRecord& stat);
    static bool static_from_json(const json& j, tes3::StaticRecord& stat);
    
    static json gmst_to_json(const tes3::GMSTRecord& gmst);
    static json faction_to_json(const tes3::FactionRecord& faction);
    static bool faction_from_json(const json& j, tes3::FactionRecord& faction);

    // Additional TES3 object / world serializers (semantic plugin-json)
    static json door_to_json(const tes3::DoorRecord& r);
    static json activator_to_json(const tes3::ActivatorRecord& r);
    static json light_to_json(const tes3::LightRecord& r);
    static bool light_from_json(const json& j, tes3::LightRecord& r);
    static json container_to_json(const tes3::ContainerRecord& r);
    static json ltex_to_json(const tes3::LtexRecord& r);
    static json region_to_json(const tes3::RegionRecord& r);
    static json sound_to_json(const tes3::SoundRecord& r);
    static json script_to_json(const tes3::ScriptRecord& r);

    static bool gmst_from_json(const json& j, tes3::GMSTRecord& gmst);
};

} // namespace keening

#include "keening/tes3/record_serializer.tpp"
