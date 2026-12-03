/**
 * @file keening/include/keening/tes3/record_serializer.tpp
 * @brief Template implementation for Keening record serialization.
 */

// keening/include/keening/tes3/record_serializer.tpp
#pragma once

#include "keening/tes3/record_serializer.hpp"
#include <fstream>
#include <iostream>
#include <typeinfo>

namespace keening {

// ─── Default templates (unsupported types → empty object, no hard fail) ───
template<typename T>
json RecordSerializer::to_json(const T& /*record*/) {
    return json{{"_unsupported", true}, {"type", typeid(T).name()}};
}

template<typename T>
bool RecordSerializer::from_json(const json& /*j*/, T& /*record*/) {
    return false;
}

// ─── Explicit specializations for types with full serializers ─────────────
template<>
inline json RecordSerializer::to_json<tes3::LandRecord>(const tes3::LandRecord& r) {
    return land_to_json(r);
}
template<>
inline bool RecordSerializer::from_json<tes3::LandRecord>(const json& j, tes3::LandRecord& r) {
    return land_from_json(j, r);
}

template<>
inline json RecordSerializer::to_json<tes3::CellRecord>(const tes3::CellRecord& r) {
    return cell_to_json(r);
}
template<>
inline bool RecordSerializer::from_json<tes3::CellRecord>(const json& j, tes3::CellRecord& r) {
    return cell_from_json(j, r);
}

template<>
inline json RecordSerializer::to_json<tes3::NPCRecord>(const tes3::NPCRecord& r) {
    return npc_to_json(r);
}
template<>
inline bool RecordSerializer::from_json<tes3::NPCRecord>(const json& j, tes3::NPCRecord& r) {
    return npc_from_json(j, r);
}

template<>
inline json RecordSerializer::to_json<tes3::WeaponRecord>(const tes3::WeaponRecord& r) {
    return weapon_to_json(r);
}
template<>
inline bool RecordSerializer::from_json<tes3::WeaponRecord>(const json& j, tes3::WeaponRecord& r) {
    return weapon_from_json(j, r);
}

template<>
inline json RecordSerializer::to_json<tes3::ArmorRecord>(const tes3::ArmorRecord& r) {
    return armor_to_json(r);
}
template<>
inline bool RecordSerializer::from_json<tes3::ArmorRecord>(const json& j, tes3::ArmorRecord& r) {
    return armor_from_json(j, r);
}

template<>
inline json RecordSerializer::to_json<tes3::StaticRecord>(const tes3::StaticRecord& r) {
    return static_to_json(r);
}
template<>
inline bool RecordSerializer::from_json<tes3::StaticRecord>(const json& j, tes3::StaticRecord& r) {
    return static_from_json(j, r);
}

template<>
inline json RecordSerializer::to_json<tes3::GMSTRecord>(const tes3::GMSTRecord& r) {
    return gmst_to_json(r);
}
template<>
inline bool RecordSerializer::from_json<tes3::GMSTRecord>(const json& j, tes3::GMSTRecord& r) {
    return gmst_from_json(j, r);
}

template<typename T>
json RecordSerializer::to_json_array(const std::vector<T>& records) {
    json arr = json::array();
    for (const auto& rec : records) {
        arr.push_back(to_json(rec));
    }
    return arr;
}

template<typename T>
bool RecordSerializer::from_json_array(const json& j, std::vector<T>& records) {
    if (!j.is_array()) return false;
    records.clear();
    records.reserve(j.size());
    for (const auto& item : j) {
        T rec;
        if (!from_json(item, rec)) return false;
        records.push_back(std::move(rec));
    }
    return true;
}

template<typename T>
bool RecordSerializer::save_to_file(const T& record, const std::string& path) {
    std::ofstream file(path);
    if (!file.is_open()) return false;
    file << to_json(record).dump(2);
    return true;
}

template<typename T>
bool RecordSerializer::load_from_file(const std::string& path, T& record) {
    std::ifstream file(path);
    if (!file.is_open()) return false;
    json j;
    try { file >> j; } catch (...) { return false; }
    return from_json(j, record);
}

template<typename T>
bool RecordSerializer::save_array_to_file(const std::vector<T>& records, const std::string& path) {
    std::ofstream file(path);
    if (!file.is_open()) return false;
    file << to_json_array(records).dump(2);
    return true;
}

template<typename T>
bool RecordSerializer::load_array_from_file(const std::string& path, std::vector<T>& records) {
    std::ifstream file(path);
    if (!file.is_open()) return false;
    json j;
    try { file >> j; } catch (...) { return false; }
    return from_json_array(j, records);
}


template<>
inline json RecordSerializer::to_json<tes3::DoorRecord>(const tes3::DoorRecord& r) { return door_to_json(r); }
template<>
inline json RecordSerializer::to_json<tes3::ActivatorRecord>(const tes3::ActivatorRecord& r) { return activator_to_json(r); }
template<>
inline json RecordSerializer::to_json<tes3::LightRecord>(const tes3::LightRecord& r) { return light_to_json(r); }
template<>
inline bool RecordSerializer::from_json<tes3::LightRecord>(const json& j, tes3::LightRecord& r) {
    return light_from_json(j, r);
}
template<>
inline json RecordSerializer::to_json<tes3::ContainerRecord>(const tes3::ContainerRecord& r) { return container_to_json(r); }
template<>
inline json RecordSerializer::to_json<tes3::LtexRecord>(const tes3::LtexRecord& r) { return ltex_to_json(r); }
template<>
inline json RecordSerializer::to_json<tes3::RegionRecord>(const tes3::RegionRecord& r) { return region_to_json(r); }
template<>
inline json RecordSerializer::to_json<tes3::SoundRecord>(const tes3::SoundRecord& r) { return sound_to_json(r); }
template<>
inline json RecordSerializer::to_json<tes3::ScriptRecord>(const tes3::ScriptRecord& r) { return script_to_json(r); }

} // namespace keening
