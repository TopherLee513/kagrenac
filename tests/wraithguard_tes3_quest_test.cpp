#include "wraithguard/core/tes3_quest.hpp"
#include "wraithguard/core/tes3_script.hpp"

#include <cassert>
#include <unordered_map>

int main() {
    keening::tes3::WorldData world;
    world.quests.push_back({});
    world.quests.back().editor_id = "Main_Quest";
    world.quests.back().display_name = "Main Quest";
    keening::tes3::JournalRecord journal;
    journal.index = 10;
    journal.text = "First journal entry";
    journal.quest_name = "Main_Quest";
    world.quests.back().journals.push_back(std::move(journal));

    world.scripts.push_back({});
    auto& script = world.scripts.back();
    script.editor_id = "MainQuestScript";
    script.source_code = "begin MainQuestScript\n"
        "Journal \"main_quest\" 10\n"
        "SetJournalIndex Main_Quest 20\n"
        "if ( GetJournalIndex \"MAIN_QUEST\" >= 20 )\n"
        "  MessageBox \"Quest stage is active\"\n"
        "endif\n"
        "Player->AddItem misc_ring_keley 1\n"
        "Player->RemoveItem misc_ring_keley 1\n"
        "end MainQuestScript\n";

    const auto analysis = wraithguard::tes3::analyze_script(script);
    assert(analysis.referenced_quests.size() == 1);
    assert(analysis.referenced_quests.front() == "main_quest");

    const auto bindings = wraithguard::tes3::resolve_quest_scripts(world);
    assert(bindings.size() == 1);
    assert(bindings.front().quest == &world.quests.front());
    assert(bindings.front().scripts.size() == 1);
    assert(bindings.front().scripts.front() == &script);
    assert(bindings.front().quest->journals.size() == 1);
    const auto journal_entry = wraithguard::tes3::resolve_journal_entry(world, "main_quest", 10);
    assert(journal_entry.quest == &world.quests.front());
    assert(journal_entry.entry == &world.quests.front().journals.front());

    std::unordered_map<std::string, double> locals;
    std::unordered_map<std::string, int32_t> journal_state;
    const auto actions = wraithguard::tes3::execute_basic_script(script, {}, locals, &journal_state);
    assert(actions.size() == 5);
    assert(actions[0].kind == wraithguard::tes3::ScriptAction::Kind::JournalUpdate);
    assert(actions[0].quest_id == "main_quest" && actions[0].journal_index == 10);
    assert(actions[0].adds_journal_entry);
    assert(actions[1].kind == wraithguard::tes3::ScriptAction::Kind::JournalUpdate);
    assert(actions[1].quest_id == "Main_Quest" && actions[1].journal_index == 20);
    assert(!actions[1].adds_journal_entry);
    assert(actions[2].kind == wraithguard::tes3::ScriptAction::Kind::MessageBox);
    assert(actions[2].text == "Quest stage is active");
    assert(actions[3].kind == wraithguard::tes3::ScriptAction::Kind::AddItem);
    assert(actions[3].receiver == "Player" && actions[3].item_id == "misc_ring_keley");
    assert(actions[3].item_count == 1);
    assert(actions[4].kind == wraithguard::tes3::ScriptAction::Kind::RemoveItem);
    assert(journal_state.at("main_quest") == 20);
    return 0;
}
