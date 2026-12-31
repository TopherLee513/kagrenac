#pragma once

#include <keening/tes3/records.hpp>
#include <keening/tes3/world_data.hpp>
#include <wraithguard/core/tes3_script.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace wraithguard::tes3 {

/** Borrowed dialogue response view; source order is retained from Keening. */
struct DialogueTopicView {
    const keening::tes3::DialogueRecord* topic = nullptr;
    std::vector<const keening::tes3::DialogueInfoRecord*> responses;
};

/** Speaker/player context for applying the parsed TES3 INFO record filters. */
struct DialogueSpeakerContext {
    std::string actor_id;
    std::string race_id;
    std::string class_id;
    std::string faction_id;
    std::string cell_id;
    std::string player_faction_id;
    int32_t actor_rank = -1;
    int32_t actor_gender = -1;
    int32_t player_rank = -1;
    int32_t disposition = -1;
    std::string player_cell_id;
    /** Values keyed by case-insensitive script/global IDs; absent values fail closed. */
    std::unordered_map<std::string, double> global_values;
    std::unordered_map<std::string, double> speaker_local_values;
    /** Evaluated dialogue function results keyed by SCVR's two-byte function code. */
    std::unordered_map<std::string, double> function_values;
    std::unordered_map<std::string, int32_t> journal_indices;
    std::unordered_map<std::string, int32_t> player_item_counts;
    std::unordered_map<std::string, int32_t> dead_actor_counts;
    /** Active player faction memberships, keyed case-insensitively to rank. */
    std::unordered_map<std::string, int32_t> player_faction_ranks;
};

/**
 * Index parsed TES3 DIAL/INFO data for engine-neutral dialogue consumers.
 * Returned records borrow from the indexed WorldData and remain valid until
 * that world's dialogue vectors are modified or the catalog is rebuilt.
 */
class DialogueCatalog {
public:
    void rebuild(const keening::tes3::WorldData& world);

    const keening::tes3::DialogueRecord* find_topic(std::string_view id) const;
    DialogueTopicView topic(std::string_view id) const;
    const std::vector<const keening::tes3::DialogueInfoRecord*>&
    responses(std::string_view id) const;
    /** Apply INFO actor/race/class/faction/cell/player-faction filters. */
    [[nodiscard]] std::vector<const keening::tes3::DialogueInfoRecord*>
    responses_for_speaker(std::string_view id, const DialogueSpeakerContext& context) const;
    /** Return the first eligible INFO in the source order retained from its DIAL topic. */
    [[nodiscard]] const keening::tes3::DialogueInfoRecord*
    first_response_for_speaker(std::string_view id, const DialogueSpeakerContext& context) const;

private:
    std::unordered_map<std::string, const keening::tes3::DialogueRecord*> m_topics;
    std::unordered_map<std::string,
        std::vector<const keening::tes3::DialogueInfoRecord*>> m_responses;
};

/** Execute the supported MWScript subset embedded in an INFO BNAM result script. */
[[nodiscard]] std::vector<ScriptAction> execute_dialogue_result_script(
    const keening::tes3::DialogueInfoRecord& response, const ScriptContext& context,
    std::unordered_map<std::string, double>& local_state,
    std::unordered_map<std::string, int32_t>* journal_state = nullptr,
    std::unordered_map<std::string, double>* global_state = nullptr);

} // namespace wraithguard::tes3
