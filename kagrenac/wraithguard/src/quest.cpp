#include <wraithguard/core/quest.hpp>

#include <algorithm>
#include <iterator>
#include <utility>

namespace wraithguard::core {

std::vector<QuestDefinition> build_quest_definitions(
    const keening::tes3::WorldData& world) {
    std::vector<QuestDefinition> result;
    result.reserve(world.quests.size());
    for (const auto& source : world.quests) {
        QuestDefinition quest;
        quest.family = QuestFamily::Tes3;
        quest.id = source.editor_id;
        quest.title = source.display_name.empty() ? source.editor_id : source.display_name;
        quest.description = source.quest_text;
        quest.flags = static_cast<uint32_t>(source.flags);
        quest.priority = source.priority;
        for (const auto& journal : source.journals) {
            auto stage = std::find_if(quest.stages.begin(), quest.stages.end(),
                [&](const QuestStage& candidate) { return candidate.id == journal.index; });
            if (stage == quest.stages.end()) {
                quest.stages.push_back({journal.index, {}});
                stage = std::prev(quest.stages.end());
            }
            stage->entries.push_back({journal.info_id, journal.text, 0});
        }
        result.push_back(std::move(quest));
    }
    return result;
}

std::vector<QuestDefinition> build_quest_definitions(
    const keening::tes4::WorldData& world) {
    std::vector<QuestDefinition> result;
    result.reserve(world.quests.size());
    for (const auto& source : world.quests) {
        QuestDefinition quest;
        quest.family = QuestFamily::Tes4;
        quest.id = source.editor_id.empty() ? std::to_string(source.form_id) : source.editor_id;
        quest.title = source.display_name.empty() ? quest.id : source.display_name;
        quest.description = source.quest_text;
        quest.flags = static_cast<uint32_t>(source.flags);
        quest.priority = source.priority;
        quest.stages.reserve(source.stages.size());
        for (const auto& source_stage : source.stages) {
            QuestStage stage;
            stage.id = source_stage.index;
            stage.entries.reserve(source_stage.entries.size());
            for (std::size_t index = 0; index < source_stage.entries.size(); ++index) {
                const auto& entry = source_stage.entries[index];
                stage.entries.push_back({std::to_string(source_stage.index) + ":"
                    + std::to_string(index), entry.text, entry.flags});
            }
            quest.stages.push_back(std::move(stage));
        }
        quest.objectives.reserve(source.objectives.size());
        for (const auto& source_objective : source.objectives) {
            QuestObjective objective;
            objective.id = std::to_string(source_objective.index);
            objective.description = source_objective.description;
            objective.targets.reserve(source_objective.targets.size());
            for (const auto target : source_objective.targets)
                objective.targets.push_back(std::to_string(target));
            quest.objectives.push_back(std::move(objective));
        }
        result.push_back(std::move(quest));
    }
    return result;
}

} // namespace wraithguard::core
