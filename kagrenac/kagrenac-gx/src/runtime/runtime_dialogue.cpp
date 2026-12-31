#include "godowind/runtime.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <string>

namespace godowind {
namespace {

std::string to_std(const godot::String& value) {
    const godot::CharString utf8 = value.utf8();
    return std::string(utf8.get_data(), utf8.length());
}

godot::String to_godot(const std::string& value) {
    return godot::String::utf8(value.c_str());
}

std::string fold(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    return value;
}

void read_string(const godot::Dictionary& dictionary, const char* key, std::string& output) {
    const godot::String godot_key(key);
    if (dictionary.has(godot_key)) output = to_std(static_cast<godot::String>(dictionary[godot_key]));
}

void read_int(const godot::Dictionary& dictionary, const char* key, int32_t& output) {
    const godot::String godot_key(key);
    if (dictionary.has(godot_key)) output = static_cast<int32_t>(dictionary[godot_key]);
}

template <typename Value, typename Convert>
void read_map(const godot::Dictionary& context, const char* field,
              std::unordered_map<std::string, Value>& destination, Convert convert) {
    const godot::String godot_field(field);
    if (!context.has(godot_field)) return;
    const godot::Dictionary source = context[godot_field];
    const godot::Array keys = source.keys();
    for (int64_t index = 0; index < keys.size(); ++index) {
        const godot::String key = keys[index];
        destination[fold(to_std(key))] = convert(source[key]);
    }
}

} // namespace

godot::Array GodowindRuntime::get_tes3_dialogue_responses(
        const godot::String& topic_id, const godot::Dictionary& speaker_data) const {
    godot::Array result;
    if (m_game_id != "tes3" || !m_world_loaded) return result;

    wraithguard::tes3::DialogueSpeakerContext context;
    read_string(speaker_data, "actor_id", context.actor_id);
    read_string(speaker_data, "race_id", context.race_id);
    read_string(speaker_data, "class_id", context.class_id);
    read_string(speaker_data, "faction_id", context.faction_id);
    read_string(speaker_data, "cell_id", context.cell_id);
    read_string(speaker_data, "player_faction_id", context.player_faction_id);
    read_string(speaker_data, "player_cell_id", context.player_cell_id);
    read_int(speaker_data, "actor_rank", context.actor_rank);
    read_int(speaker_data, "actor_gender", context.actor_gender);
    read_int(speaker_data, "player_rank", context.player_rank);
    read_int(speaker_data, "disposition", context.disposition);
    read_map(speaker_data, "globals", context.global_values,
        [](const godot::Variant& value) { return static_cast<double>(value); });
    read_map(speaker_data, "speaker_locals", context.speaker_local_values,
        [](const godot::Variant& value) { return static_cast<double>(value); });
    read_map(speaker_data, "functions", context.function_values,
        [](const godot::Variant& value) { return static_cast<double>(value); });
    read_map(speaker_data, "journal_indices", context.journal_indices,
        [](const godot::Variant& value) { return static_cast<int32_t>(value); });
    read_map(speaker_data, "player_item_counts", context.player_item_counts,
        [](const godot::Variant& value) { return static_cast<int32_t>(value); });
    read_map(speaker_data, "dead_actor_counts", context.dead_actor_counts,
        [](const godot::Variant& value) { return static_cast<int32_t>(value); });

    const auto responses = m_tes3_dialogue_catalog.responses_for_speaker(to_std(topic_id), context);
    for (const auto* response : responses) {
        if (!response || m_world.dialogue_infos.empty()) continue;
        const auto offset = response - m_world.dialogue_infos.data();
        if (offset < 0 || static_cast<std::size_t>(offset) >= m_world.dialogue_infos.size()) continue;
        godot::Dictionary item;
        item["source_index"] = static_cast<int64_t>(offset);
        item["info_id"] = to_godot(response->info_id);
        item["topic_id"] = to_godot(response->topic_id);
        item["response_text"] = to_godot(response->response_text);
        item["result_script"] = to_godot(response->result_script);
        item["sound"] = to_godot(response->sound);
        item["quest_result"] = to_godot(response->quest_result);
        item["quest_stage_flags"] = response->quest_stage_flags;
        result.push_back(item);
    }
    return result;
}

} // namespace godowind
