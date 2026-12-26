#include "wraithguard/core/tes4_quest.hpp"

#include <cassert>

int main() {
    keening::tes4::WorldData world;
    world.quests.push_back({});
    auto& quest = world.quests.back();
    quest.form_id = 0x100;
    quest.editor_id = "StartupQuestFixture";
    quest.script_id = 0x200;
    quest.flags = 1;

    world.scripts.push_back({});
    auto& script = world.scripts.back();
    script.form_id = 0x200;
    script.editor_id = "StartupQuestScriptFixture";
    script.source_code = "; quest script fixture";
    world.scripts_by_id.emplace(script.form_id, &script);

    const auto bindings = wraithguard::tes4::resolve_quest_scripts(world);
    assert(bindings.size() == 1);
    assert(bindings.front().quest == &quest);
    assert(bindings.front().script == &script);
    assert(bindings.front().starts_enabled);
    assert(bindings.front().script->source_code == "; quest script fixture");

    world.scripts_by_id.clear();
    world.scripts.clear();
    const auto missing = wraithguard::tes4::resolve_quest_scripts(world);
    assert(missing.size() == 1);
    assert(missing.front().quest == &quest);
    assert(missing.front().script == nullptr);
    return 0;
}
