#include "wraithguard/core/tes3_dialogue.hpp"

#include <cassert>
#include <unordered_map>

int main() {
    keening::tes3::WorldData world;
    auto& topic = world.dialogues.emplace_back();
    topic.editor_id = "Greetings";
    topic.topic_id = "Greetings";
    auto& matching = world.dialogue_infos.emplace_back();
    matching.topic_id = "greetings";
    matching.actor = "Generic_NPC";
    matching.race = "Dark Elf";
    matching.class_id = "Warrior";
    matching.cell = "Balmora";
    matching.response_text = "Welcome, traveler.";
    auto& mismatched = world.dialogue_infos.emplace_back();
    mismatched.topic_id = "Greetings";
    mismatched.race = "Nord";
    mismatched.response_text = "Wrong race response.";
    auto& ranked = world.dialogue_infos.emplace_back();
    ranked.topic_id = "Greetings";
    ranked.speaker_rank = 4;
    ranked.speaker_gender = 1;
    ranked.player_rank = 2;
    ranked.disposition = 50;
    ranked.response_text = "Ranked response.";
    keening::tes3::DialogueCondition item_condition;
    item_condition.type_code = '5';
    item_condition.name = "ring_keley";
    item_condition.comparison_code = '3';
    item_condition.has_int_value = true;
    item_condition.int_value = 1;
    world.dialogue_infos[0].parsed_conditions.push_back(item_condition);
    keening::tes3::DialogueCondition journal_condition;
    journal_condition.type_code = '4';
    journal_condition.name = "main_quest";
    journal_condition.comparison_code = '3';
    journal_condition.has_int_value = true;
    journal_condition.int_value = 10;
    ranked.parsed_conditions.push_back(journal_condition);
    keening::tes3::DialogueCondition function_condition;
    function_condition.type_code = '1';
    function_condition.function_code = "46";
    function_condition.comparison_code = '2';
    function_condition.has_float_value = true;
    function_condition.float_value = 40.0f;
    ranked.parsed_conditions.push_back(function_condition);
    auto& faction_ranked = world.dialogue_infos.emplace_back();
    faction_ranked.topic_id = "Greetings";
    faction_ranked.player_faction = "Fighters Guild";
    faction_ranked.player_rank = 1;
    faction_ranked.response_text = "Guild response.";
    topic.info_indices = {0, 1, 2, 3};

    wraithguard::tes3::DialogueCatalog catalog;
    catalog.rebuild(world);
    wraithguard::tes3::DialogueSpeakerContext context;
    context.actor_id = "generic_npc";
    context.race_id = "dark elf";
    context.class_id = "warrior";
    context.cell_id = "BALMORA";
    assert(catalog.responses_for_speaker("Greetings", context).empty());
    context.player_item_counts["ring_keley"] = 1;
    const auto candidates = catalog.responses_for_speaker("GREETINGS", context);
    assert(candidates.size() == 1);
    assert(candidates.front() == &world.dialogue_infos[0]);
    assert(candidates.front()->response_text == "Welcome, traveler.");
    context.player_item_counts["ring_keley"] = 0;
    assert(catalog.responses_for_speaker("Greetings", context).empty());
    context.player_item_counts["ring_keley"] = 1;
    context.actor_rank = 4;
    context.actor_gender = 1;
    context.player_rank = 2;
    context.disposition = 60;
    context.journal_indices["main_quest"] = 9;
    context.function_values["46"] = 45.0;
    assert(catalog.responses_for_speaker("Greetings", context).size() == 1);
    context.journal_indices["main_quest"] = 10;
    const auto ranked_candidates = catalog.responses_for_speaker("Greetings", context);
    assert(ranked_candidates.size() == 2);
    assert(ranked_candidates[1] == &world.dialogue_infos[2]);
    assert(catalog.first_response_for_speaker("Greetings", context) == ranked_candidates.front());
    context.disposition = 49;
    const auto low_disposition_candidates = catalog.responses_for_speaker("Greetings", context);
    assert(low_disposition_candidates.size() == 1);
    assert(catalog.first_response_for_speaker("Greetings", context) == low_disposition_candidates.front());
    assert(catalog.first_response_for_speaker("Missing topic", context) == nullptr);

    // Parsed DIAL records can lack linked INFO indices. The catalog fallback
    // must still retain matching INFO records in source order.
    topic.info_indices.clear();
    context.disposition = 60;
    catalog.rebuild(world);
    const auto fallback_candidates = catalog.responses_for_speaker("Greetings", context);
    assert(fallback_candidates.size() == 2);
    assert(fallback_candidates[0] == &world.dialogue_infos[0]);
    assert(fallback_candidates[1] == &world.dialogue_infos[2]);
    context.player_faction_ranks["fighters guild"] = 0;
    assert(catalog.responses_for_speaker("Greetings", context).size() == 2);
    context.player_faction_ranks["fighters guild"] = 1;
    const auto faction_candidates = catalog.responses_for_speaker("Greetings", context);
    assert(faction_candidates.size() == 3);
    assert(faction_candidates.back() == &world.dialogue_infos[3]);

    keening::tes3::DialogueInfoRecord result_response;
    result_response.info_id = "response_gives_key";
    result_response.result_script = "Journal \"main_quest\" 20\n"
        "Player->AddItem quest_key 1\n"
        "MessageBox \"The key is yours.\"\n";
    std::unordered_map<std::string, double> result_locals;
    std::unordered_map<std::string, int32_t> result_journals;
    const auto result_actions = wraithguard::tes3::execute_dialogue_result_script(
        result_response, {}, result_locals, &result_journals);
    assert(result_actions.size() == 3);
    assert(result_actions[0].kind == wraithguard::tes3::ScriptAction::Kind::JournalUpdate);
    assert(result_actions[1].kind == wraithguard::tes3::ScriptAction::Kind::AddItem);
    assert(result_actions[1].item_id == "quest_key");
    assert(result_actions[2].kind == wraithguard::tes3::ScriptAction::Kind::MessageBox);
    assert(result_actions[2].text == "The key is yours.");
    assert(result_journals.at("main_quest") == 20);
    return 0;
}
