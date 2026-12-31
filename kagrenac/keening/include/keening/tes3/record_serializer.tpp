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

template<>
inline json RecordSerializer::to_json<tes3::FactionRecord>(const tes3::FactionRecord& r) {
    return faction_to_json(r);
}
template<>
inline bool RecordSerializer::from_json<tes3::FactionRecord>(const json& j, tes3::FactionRecord& r) {
    return faction_from_json(j, r);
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

template<>
inline json RecordSerializer::to_json<tes3::DialogueRecord>(const tes3::DialogueRecord& r) {
    return json{{"editor_id", r.editor_id}, {"type", r.type}, {"topic_id", r.topic_id},
        {"priority", r.priority}, {"info_ids", r.info_ids}, {"info_indices", r.info_indices}};
}
template<>
inline bool RecordSerializer::from_json<tes3::DialogueRecord>(const json& j, tes3::DialogueRecord& r) {
    try {
        r.editor_id = j.value("editor_id", ""); r.type = j.value("type", 0);
        r.topic_id = j.value("topic_id", r.editor_id); r.priority = j.value("priority", 0);
        r.info_ids = j.value("info_ids", std::vector<tes3::EditorID>{});
        r.info_indices = j.value("info_indices", std::vector<size_t>{});
        return true;
    } catch (...) { return false; }
}

template<>
inline json RecordSerializer::to_json<tes3::DialogueInfoRecord>(const tes3::DialogueInfoRecord& r) {
    json parsed_conditions = json::array();
    for (const auto& condition : r.parsed_conditions) {
        parsed_conditions.push_back({
            {"raw_scv", condition.raw_scv},
            {"index_code", static_cast<unsigned char>(condition.index_code)},
            {"type_code", static_cast<unsigned char>(condition.type_code)},
            {"function_code", condition.function_code},
            {"comparison_code", static_cast<unsigned char>(condition.comparison_code)},
            {"name", condition.name},
            {"has_int_value", condition.has_int_value},
            {"int_value", condition.int_value},
            {"has_float_value", condition.has_float_value},
            {"float_value", condition.float_value}
        });
    }
    return json{{"info_id", r.info_id}, {"topic_id", r.topic_id}, {"speaker", r.speaker}, {"previous_info", r.previous_info},
        {"next_info", r.next_info}, {"result_script", r.result_script}, {"cell", r.cell},
        {"faction", r.faction}, {"actor", r.actor}, {"race", r.race},
        {"class_id", r.class_id}, {"player_faction", r.player_faction},
        {"topic", r.topic}, {"sound", r.sound},
        {"response_text", r.response_text}, {"previous_text", r.previous_text}, {"flags", r.flags},
        {"type", r.type}, {"data_type", r.data_type}, {"disposition", r.disposition},
        {"speaker_rank", r.speaker_rank}, {"speaker_gender", r.speaker_gender},
        {"player_rank", r.player_rank}, {"data_unknown", r.data_unknown},
        {"condition_value", r.condition_value},
        {"condition_function", r.condition_function}, {"conditions", r.conditions},
        {"parsed_conditions", std::move(parsed_conditions)},
        {"quest_stage_flags", r.quest_stage_flags}, {"quest_result", r.quest_result}};
}
template<>
inline bool RecordSerializer::from_json<tes3::DialogueInfoRecord>(const json& j, tes3::DialogueInfoRecord& r) {
    try {
        r.info_id = j.value("info_id", ""); r.topic_id = j.value("topic_id", ""); r.speaker = j.value("speaker", "");
        r.previous_info = j.value("previous_info", ""); r.next_info = j.value("next_info", 0u);
        r.result_script = j.value("result_script", ""); r.cell = j.value("cell", "");
        r.faction = j.value("faction", ""); r.actor = j.value("actor", "");
        r.race = j.value("race", ""); r.class_id = j.value("class_id", "");
        r.player_faction = j.value("player_faction", "");
        r.topic = j.value("topic", ""); r.sound = j.value("sound", "");
        r.response_text = j.value("response_text", ""); r.previous_text = j.value("previous_text", "");
        r.flags = j.value("flags", 0); r.type = j.value("type", 0);
        r.condition_value = j.value("condition_value", 0.0f);
        r.data_type = j.value("data_type", r.type);
        r.disposition = j.value("disposition", static_cast<int32_t>(r.condition_value));
        r.speaker_rank = j.value("speaker_rank", -1);
        r.speaker_gender = j.value("speaker_gender", -1);
        r.player_rank = j.value("player_rank", -1);
        r.data_unknown = j.value("data_unknown", uint8_t{0});
        r.condition_function = j.value("condition_function", 0);
        r.conditions = j.value("conditions", std::vector<std::string>{});
        r.parsed_conditions.clear();
        if (j.contains("parsed_conditions") && j["parsed_conditions"].is_array()) {
            for (const auto& entry : j["parsed_conditions"]) {
                tes3::DialogueCondition condition;
                condition.raw_scv = entry.value("raw_scv", std::vector<uint8_t>{});
                condition.index_code = static_cast<char>(entry.value("index_code", 0u));
                condition.type_code = static_cast<char>(entry.value("type_code", 0u));
                condition.function_code = entry.value("function_code", std::string{});
                condition.comparison_code = static_cast<char>(entry.value("comparison_code", 0u));
                condition.name = entry.value("name", std::string{});
                condition.has_int_value = entry.value("has_int_value", false);
                condition.int_value = entry.value("int_value", 0);
                condition.has_float_value = entry.value("has_float_value", false);
                condition.float_value = entry.value("float_value", 0.0f);
                r.parsed_conditions.push_back(std::move(condition));
            }
        }
        r.quest_stage_flags = j.value("quest_stage_flags", uint8_t{0});
        r.quest_result = j.value("quest_result", "");
        return true;
    } catch (...) { return false; }
}

template<>
inline json RecordSerializer::to_json<tes3::JournalRecord>(const tes3::JournalRecord& r) {
    return json{{"info_id", r.info_id}, {"index", r.index}, {"text", r.text}, {"sound", r.sound},
        {"quest_name", r.quest_name}, {"quest_text", r.quest_text}, {"quest_index", r.quest_index},
        {"previous_info", r.previous_info}, {"next_info", r.next_info}};
}
template<>
inline bool RecordSerializer::from_json<tes3::JournalRecord>(const json& j, tes3::JournalRecord& r) {
    try {
        r.info_id = j.value("info_id", ""); r.index = j.value("index", 0); r.text = j.value("text", ""); r.sound = j.value("sound", "");
        r.quest_name = j.value("quest_name", ""); r.quest_text = j.value("quest_text", "");
        r.quest_index = j.value("quest_index", 0); r.previous_info = j.value("previous_info", "");
        r.next_info = j.value("next_info", 0u);
        return true;
    } catch (...) { return false; }
}

template<>
inline json RecordSerializer::to_json<tes3::QuestRecord>(const tes3::QuestRecord& r) {
    json journals = json::array();
    for (const auto& entry : r.journals) journals.push_back(to_json(entry));
    return json{{"editor_id", r.editor_id}, {"display_name", r.display_name}, {"flags", r.flags},
        {"priority", r.priority}, {"journals", journals}, {"journal_indices", r.journal_indices},
        {"quest_text", r.quest_text}};
}
template<>
inline bool RecordSerializer::from_json<tes3::QuestRecord>(const json& j, tes3::QuestRecord& r) {
    try {
        r.editor_id = j.value("editor_id", ""); r.display_name = j.value("display_name", "");
        r.flags = j.value("flags", 0); r.priority = j.value("priority", 0);
        r.quest_text = j.value("quest_text", "");
        r.journal_indices = j.value("journal_indices", std::vector<size_t>{});
        r.journals.clear();
        for (const auto& entry : j.value("journals", json::array())) {
            tes3::JournalRecord journal;
            if (!from_json(entry, journal)) return false;
            r.journals.push_back(std::move(journal));
        }
        return true;
    } catch (...) { return false; }
}

} // namespace keening
