#include <wraithguard/core/tes3_dialogue.hpp>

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

} // namespace

void DialogueCatalog::rebuild(const keening::tes3::WorldData& world) {
    m_topics.clear();
    m_responses.clear();
    m_topics.reserve(world.dialogues.size());
    m_responses.reserve(world.dialogues.size());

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
        // In that case, reconstruct the topic's response view from parsed INFO
        // topic IDs while preserving their original vector order.
        for (const auto& info : world.dialogue_infos) {
            if (fold_id(info.topic_id) == key) responses_for_topic.push_back(&info);
        }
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
            && matches(response->player_faction, context.player_faction_id)) {
            const auto exact_if_known = [](int32_t required, int32_t actual) {
                return required < 0 || (actual >= 0 && required == actual);
            };
            if (!exact_if_known(response->speaker_rank, context.actor_rank) ||
                !exact_if_known(response->speaker_gender, context.actor_gender) ||
                !exact_if_known(response->player_rank, context.player_rank)) continue;
            if (response->disposition > 0 && context.disposition >= 0 &&
                context.disposition < response->disposition) continue;
            result.push_back(response);
        }
    }
    return result;
}

DialogueTopicView DialogueCatalog::topic(std::string_view id) const {
    return {find_topic(id), responses(id)};
}

} // namespace wraithguard::tes3
