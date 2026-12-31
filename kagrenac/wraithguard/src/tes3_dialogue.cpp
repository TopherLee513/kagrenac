#include <wraithguard/core/tes3_dialogue.hpp>

#include <algorithm>
#include <cctype>
#include <optional>

namespace wraithguard::tes3 {
namespace {

std::string fold_id(std::string_view value) {
    std::string result(value);
    for (char& character : result) {
        if (character >= 'A' && character <= 'Z')
            character = static_cast<char>(character + ('a' - 'A'));
    }
    return result;
}

std::optional<double> compare_value(const keening::tes3::DialogueCondition& condition) {
    if (condition.has_float_value) return static_cast<double>(condition.float_value);
    if (condition.has_int_value) return static_cast<double>(condition.int_value);
    return std::nullopt;
}

bool compare_condition(double actual, double expected, char operation) {
    switch (operation) {
        case '0': return actual == expected;
        case '1': return actual != expected;
        case '2': return actual > expected;
        case '3': return actual >= expected;
        case '4': return actual < expected;
        case '5': return actual <= expected;
        default: return false;
    }
}

template <typename Value>
const Value* find_folded(const std::unordered_map<std::string, Value>& values,
                         std::string_view name) {
    const auto exact = values.find(std::string(name));
    if (exact != values.end()) return &exact->second;
    const auto folded_name = fold_id(name);
    const auto folded = values.find(folded_name);
    return folded == values.end() ? nullptr : &folded->second;
}

bool conditions_match(const keening::tes3::DialogueInfoRecord& response,
                      const DialogueSpeakerContext& context) {
    for (const auto& condition : response.parsed_conditions) {
        const char type = condition.type_code;
        if (type == '0' || type == 0) continue;
        if (condition.name.empty() && type != '1') return false;

        const auto not_matches = [&](std::string_view actual) {
            return !actual.empty() && fold_id(actual) != fold_id(condition.name);
        };
        if (type == '7') {
            if (!not_matches(context.actor_id)) return false;
            continue;
        }
        if (type == '8') {
            if (!not_matches(context.faction_id)) return false;
            continue;
        }
        if (type == '9') {
            if (!not_matches(context.class_id)) return false;
            continue;
        }
        if (type == 'A') {
            if (!not_matches(context.race_id)) return false;
            continue;
        }
        if (type == 'B') {
            if (!not_matches(context.player_cell_id)) return false;
            continue;
        }
        if (type == 'C') {
            const auto* actual = find_folded(context.speaker_local_values, condition.name);
            if (!actual) continue;
            const auto expected = compare_value(condition);
            if (!expected) return false;
            if (*actual == *expected) return false;
            continue;
        }

        const auto expected = compare_value(condition);
        if (!expected) return false;
        std::optional<double> actual;
        switch (type) {
            case '1':
                if (const auto* value = find_folded(context.function_values,
                                                     condition.function_code))
                    actual = *value;
                break;
            case '2':
                if (const auto* value = find_folded(context.global_values, condition.name))
                    actual = *value;
                break;
            case '3':
                if (const auto* value = find_folded(context.speaker_local_values, condition.name))
                    actual = *value;
                break;
            case '4':
                if (const auto* value = find_folded(context.journal_indices, condition.name))
                    actual = static_cast<double>(*value);
                break;
            case '5':
                if (const auto* value = find_folded(context.player_item_counts, condition.name))
                    actual = static_cast<double>(*value);
                break;
            case '6':
                if (const auto* value = find_folded(context.dead_actor_counts, condition.name))
                    actual = static_cast<double>(*value);
                break;
            default:
                return false; // Unknown SCVR type/function is not guessed.
        }
        if (!actual || !compare_condition(*actual, *expected, condition.comparison_code)) return false;
    }
    return true;
}

} // namespace

void DialogueCatalog::rebuild(const keening::tes3::WorldData& world) {
    m_topics.clear();
    m_responses.clear();
    m_topics.reserve(world.dialogues.size());
    m_responses.reserve(world.dialogues.size());

    // Build one source-order fallback index for unlinked DIAL records. The old
    // fallback scanned every INFO for every DIAL without info_indices, which
    // made retail catalog construction quadratic on topics with no link list.
    std::unordered_map<std::string,
        std::vector<const keening::tes3::DialogueInfoRecord*>> responses_by_topic;
    responses_by_topic.reserve(world.dialogues.size());
    for (const auto& info : world.dialogue_infos)
        responses_by_topic[fold_id(info.topic_id)].push_back(&info);

    for (const auto& dialogue : world.dialogues) {
        const std::string key = fold_id(dialogue.topic_id.empty()
            ? dialogue.editor_id : dialogue.topic_id);
        if (key.empty()) continue;
        m_topics[key] = &dialogue;

        auto& responses_for_topic = m_responses[key];
        responses_for_topic.clear();
        if (!dialogue.info_indices.empty()) {
            responses_for_topic.reserve(dialogue.info_indices.size());
            for (const std::size_t index : dialogue.info_indices) {
                if (index < world.dialogue_infos.size())
                    responses_for_topic.push_back(&world.dialogue_infos[index]);
            }
            continue;
        }

        // Selective parsing may not run the full parser's DIAL/INFO link pass.
        // Use the single-pass topic index while preserving original INFO order.
        const auto found = responses_by_topic.find(key);
        if (found != responses_by_topic.end()) responses_for_topic = found->second;
    }
}

const keening::tes3::DialogueRecord* DialogueCatalog::find_topic(std::string_view id) const {
    const auto found = m_topics.find(fold_id(id));
    return found == m_topics.end() ? nullptr : found->second;
}

const std::vector<const keening::tes3::DialogueInfoRecord*>&
DialogueCatalog::responses(std::string_view id) const {
    static const std::vector<const keening::tes3::DialogueInfoRecord*> empty;
    const auto found = m_responses.find(fold_id(id));
    return found == m_responses.end() ? empty : found->second;
}

std::vector<const keening::tes3::DialogueInfoRecord*>
DialogueCatalog::responses_for_speaker(std::string_view id,
                                       const DialogueSpeakerContext& context) const {
    std::vector<const keening::tes3::DialogueInfoRecord*> result;
    for (const auto* response : responses(id)) {
        if (!response) continue;
        const auto matches = [](const std::string& filter, const std::string& value) {
            return filter.empty() || (!value.empty() && fold_id(filter) == fold_id(value));
        };
        if (matches(response->actor, context.actor_id)
            && matches(response->race, context.race_id)
            && matches(response->class_id, context.class_id)
            && matches(response->faction, context.faction_id)
            && matches(response->cell, context.cell_id)
            && (response->player_faction.empty()
                || fold_id(response->player_faction) == fold_id(context.player_faction_id)
                || find_folded(context.player_faction_ranks, response->player_faction) != nullptr)) {
            int32_t player_rank = context.player_rank;
            if (!response->player_faction.empty()) {
                if (const auto* faction_rank = find_folded(
                        context.player_faction_ranks, response->player_faction)) {
                    player_rank = *faction_rank;
                } else if (fold_id(response->player_faction)
                        != fold_id(context.player_faction_id)) {
                    player_rank = -1;
                }
            }
            const auto exact_if_known = [](int32_t required, int32_t actual) {
                return required < 0 || (actual >= 0 && required == actual);
            };
            if (!exact_if_known(response->speaker_rank, context.actor_rank) ||
                !exact_if_known(response->speaker_gender, context.actor_gender) ||
                !exact_if_known(response->player_rank, player_rank)) continue;
            if (response->disposition > 0 && context.disposition >= 0 &&
                context.disposition < response->disposition) continue;
            if (!conditions_match(*response, context)) continue;
            result.push_back(response);
        }
    }
    return result;
}

const keening::tes3::DialogueInfoRecord*
DialogueCatalog::first_response_for_speaker(std::string_view id,
                                            const DialogueSpeakerContext& context) const {
    const auto candidates = responses_for_speaker(id, context);
    return candidates.empty() ? nullptr : candidates.front();
}

DialogueTopicView DialogueCatalog::topic(std::string_view id) const {
    return {find_topic(id), responses(id)};
}

std::vector<ScriptAction> execute_dialogue_result_script(
    const keening::tes3::DialogueInfoRecord& response, const ScriptContext& context,
    std::unordered_map<std::string, double>& local_state,
    std::unordered_map<std::string, int32_t>* journal_state,
    std::unordered_map<std::string, double>* global_state) {
    if (response.result_script.empty()) return {};
    keening::tes3::ScriptRecord script;
    script.editor_id = response.info_id;
    script.source_code = "begin __dialogue_info_result\n" + response.result_script;
    if (response.result_script.back() != '\n') script.source_code.push_back('\n');
    script.source_code += "end __dialogue_info_result\n";
    return execute_basic_script(script, context, local_state, journal_state, global_state);
}

} // namespace wraithguard::tes3
