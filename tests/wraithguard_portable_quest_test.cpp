#include <wraithguard/core/quest.hpp>

#include <cassert>

int main() {
    keening::tes3::WorldData tes3;
    tes3.quests.push_back({});
    auto& morrowind_quest = tes3.quests.back();
    morrowind_quest.editor_id = "Tax_Collector";
    morrowind_quest.display_name = "Tax Collector";
    morrowind_quest.quest_text = "Find the missing tax collector.";
    keening::tes3::JournalRecord first_entry;
    first_entry.info_id = "Tax_Collector_10";
    first_entry.index = 10;
    first_entry.text = "The tax collector is dead.";
    morrowind_quest.journals.push_back(first_entry);
    auto tes3_definitions = wraithguard::core::build_quest_definitions(tes3);
    assert(tes3_definitions.size() == 1);
    assert(tes3_definitions.front().family == wraithguard::core::QuestFamily::Tes3);
    assert(tes3_definitions.front().stages.size() == 1);
    assert(tes3_definitions.front().stages.front().id == 10);
    assert(tes3_definitions.front().stages.front().entries.front().id == "Tax_Collector_10");

    keening::tes4::WorldData tes4;
    tes4.quests.push_back({});
    auto& oblivion_quest = tes4.quests.back();
    oblivion_quest.form_id = 0x123;
    oblivion_quest.editor_id = "MQ01";
    oblivion_quest.display_name = "Deliver the Amulet";
    oblivion_quest.stages.push_back({10, {{1, "Meet Jauffre."}, {0, "Report to Jauffre."}}});
    oblivion_quest.objectives.push_back({20, "Find the heir.", {0x456, 0x789}});
    auto tes4_definitions = wraithguard::core::build_quest_definitions(tes4);
    assert(tes4_definitions.size() == 1);
    assert(tes4_definitions.front().family == wraithguard::core::QuestFamily::Tes4);
    assert(tes4_definitions.front().stages.front().entries.size() == 2);
    assert(tes4_definitions.front().stages.front().entries[0].flags == 1);
    assert(tes4_definitions.front().objectives.front().id == "20");
    assert(tes4_definitions.front().objectives.front().targets[1] == "1929");
    return 0;
}
