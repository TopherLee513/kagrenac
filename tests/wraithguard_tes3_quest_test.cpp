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

    keening::tes3::ScriptRecord loop_script;
    loop_script.editor_id = "LoopScript";
    loop_script.source_code = "begin LoopScript\n"
        "short stage\n"
        "Set stage to 0\n"
        "while stage < 3\n"
        "  MessageBox \"loop\"\n"
        "  Set stage to stage + 1\n"
        "endwhile\n"
        "end LoopScript\n";
    std::unordered_map<std::string, double> loop_locals;
    const auto loop_actions = wraithguard::tes3::execute_basic_script(
        loop_script, {}, loop_locals);
    assert(loop_actions.size() == 3);
    assert(loop_locals.at("stage") == 3.0);

    keening::tes3::ScriptRecord arithmetic_script;
    arithmetic_script.editor_id = "ArithmeticScript";
    arithmetic_script.source_code = "begin ArithmeticScript\n"
        "short value\n"
        "Set value to 7\n"
        "Mod value 4\n"
        "Inc value\n"
        "Dec value\n"
        "Set precedence to 2 + 3 * 4\n"
        "Set parenthesized to 2 * ( 3 + 4 )\n"
        "Set negative to -( 2 + 3 )\n"
        "if ( ( precedence - 2 ) / 2 == 6 )\n"
        "  MessageBox \"Expression condition\"\n"
        "endif\n"
        "end ArithmeticScript\n";
    std::unordered_map<std::string, double> arithmetic_locals;
    const auto arithmetic_actions = wraithguard::tes3::execute_basic_script(
        arithmetic_script, {}, arithmetic_locals);
    assert(arithmetic_locals.at("value") == 3.0);
    assert(arithmetic_locals.at("precedence") == 14.0);
    assert(arithmetic_locals.at("parenthesized") == 14.0);
    assert(arithmetic_locals.at("negative") == -5.0);
    assert(arithmetic_actions.size() == 1 && arithmetic_actions.front().text == "Expression condition");

    keening::tes3::ScriptRecord global_script;
    global_script.editor_id = "GlobalScript";
    global_script.source_code = "begin GlobalScript\n"
        "set quest_started to quest_started + 1\n"
        "Inc quest_started\n"
        "if ( quest_started == 2 )\n"
        "  MessageBox \"Quest global changed\"\n"
        "endif\n"
        "end GlobalScript\n";
    wraithguard::tes3::ScriptContext global_context;
    global_context.globals["quest_started"] = 0.0;
    std::unordered_map<std::string, double> global_locals;
    std::unordered_map<std::string, double> global_values;
    const auto first_global_actions = wraithguard::tes3::execute_basic_script(
        global_script, global_context, global_locals, nullptr, &global_values);
    assert(global_values.at("quest_started") == 2.0);
    assert(first_global_actions.size() == 1);
    assert(first_global_actions.front().text == "Quest global changed");
    const auto second_global_actions = wraithguard::tes3::execute_basic_script(
        global_script, global_context, global_locals, nullptr, &global_values);
    assert(global_values.at("quest_started") == 4.0);
    assert(second_global_actions.empty());

    keening::tes3::ScriptRecord item_condition_script;
    item_condition_script.editor_id = "ItemConditionScript";
    item_condition_script.source_code = "begin ItemConditionScript\n"
        "if ( GetItemCount \"ring_keley\" >= 1 )\n"
        "  MessageBox \"The ring is in your inventory.\"\n"
        "endif\n"
        "if ( ( GetItemCount ring_keley + 1 ) * 2 == 6 )\n"
        "  MessageBox \"Item query arithmetic\"\n"
        "endif\n"
        "if ( Player->GetItemCount \"ring_keley\" > 1 )\n"
        "  EnableMagicMenu\n"
        "endif\n"
        "end ItemConditionScript\n";
    wraithguard::tes3::ScriptContext item_context;
    item_context.item_counts["ring_keley"] = 2;
    std::unordered_map<std::string, double> item_locals;
    const auto item_actions = wraithguard::tes3::execute_basic_script(
        item_condition_script, item_context, item_locals);
    assert(item_actions.size() == 3);
    assert(item_actions[0].kind == wraithguard::tes3::ScriptAction::Kind::MessageBox);
    assert(item_actions[1].text == "Item query arithmetic");
    assert(item_actions[2].kind == wraithguard::tes3::ScriptAction::Kind::EnableMagicMenu);

    keening::tes3::ScriptRecord sequential_inventory_script;
    sequential_inventory_script.editor_id = "SequentialInventoryScript";
    sequential_inventory_script.source_code = "begin SequentialInventoryScript\n"
        "Player->AddItem ring_keley 1\n"
        "if ( GetItemCount ring_keley == 1 )\n"
        "  MessageBox \"Ring added\"\n"
        "endif\n"
        "Player->RemoveItem ring_keley 1\n"
        "if ( Player->GetItemCount ring_keley == 0 )\n"
        "  MessageBox \"Ring removed\"\n"
        "endif\n"
        "end SequentialInventoryScript\n";
    std::unordered_map<std::string, double> sequential_locals;
    const auto sequential_actions = wraithguard::tes3::execute_basic_script(
        sequential_inventory_script, {}, sequential_locals);
    assert(sequential_actions.size() == 4);
    assert(sequential_actions[0].kind == wraithguard::tes3::ScriptAction::Kind::AddItem);
    assert(sequential_actions[1].text == "Ring added");
    assert(sequential_actions[2].kind == wraithguard::tes3::ScriptAction::Kind::RemoveItem);
    assert(sequential_actions[3].text == "Ring removed");
    return 0;
}
