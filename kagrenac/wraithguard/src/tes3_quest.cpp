#include "wraithguard/core/tes3_quest.hpp"

#include "wraithguard/core/tes3_script.hpp"

#include <algorithm>
#include <cctype>
#include <map>
#include <string>
#include <string_view>

namespace wraithguard::tes3 {
namespace {

std::string folded(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    return value;
}

} // namespace

std::vector<QuestScriptBinding> resolve_quest_scripts(
    const keening::tes3::WorldData& world) {
    std::vector<QuestScriptBinding> result;
    result.reserve(world.quests.size());
    std::map<std::string, std::size_t> quest_indices;
    for (std::size_t i = 0; i < world.quests.size(); ++i) {
        quest_indices.emplace(folded(world.quests[i].editor_id), i);
        result.push_back({&world.quests[i], {}});
    }

    for (const auto& script : world.scripts) {
        const auto analysis = analyze_script(script);
        for (const auto& quest_id : analysis.referenced_quests) {
            const auto found = quest_indices.find(folded(quest_id));
            if (found == quest_indices.end()) continue;
            auto& scripts = result[found->second].scripts;
            if (std::find(scripts.begin(), scripts.end(), &script) == scripts.end())
                scripts.push_back(&script);
        }
    }
    return result;
}

JournalEntryView resolve_journal_entry(const keening::tes3::WorldData& world,
                                       std::string_view quest_id, int32_t index) {
    const auto wanted = folded(std::string(quest_id));
    for (const auto& quest : world.quests) {
        if (folded(quest.editor_id) != wanted) continue;
        for (const auto& entry : quest.journals) {
            if (entry.index == index) return {&quest, &entry};
        }
        return {&quest, nullptr};
    }
    return {};
}

} // namespace wraithguard::tes3
