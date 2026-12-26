#include "wraithguard/core/tes4_quest.hpp"

#include <algorithm>

namespace wraithguard::tes4 {

std::vector<QuestScriptBinding> resolve_quest_scripts(
    const keening::tes4::WorldData& world) {
    std::vector<QuestScriptBinding> result;
    result.reserve(world.quests.size());
    for (const auto& quest : world.quests) {
        if (quest.script_id == 0) continue;
        const auto found = world.scripts_by_id.find(quest.script_id);
        const auto script = found == world.scripts_by_id.end()
            ? std::find_if(world.scripts.begin(), world.scripts.end(), [&](const auto& candidate) {
                  return candidate.form_id == quest.script_id;
              })
            : world.scripts.end();
        const auto* resolved = found != world.scripts_by_id.end()
            ? found->second
            : (script != world.scripts.end() ? &*script : nullptr);
        result.push_back({&quest, resolved, (quest.flags & 0x1) != 0});
    }
    return result;
}

} // namespace wraithguard::tes4
