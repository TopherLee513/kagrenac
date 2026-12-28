#include "wraithguard/core/tes3_dialogue.hpp"

#include <cassert>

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
    topic.info_indices = {0, 1, 2};

    wraithguard::tes3::DialogueCatalog catalog;
    catalog.rebuild(world);
    wraithguard::tes3::DialogueSpeakerContext context;
    context.actor_id = "generic_npc";
    context.race_id = "dark elf";
    context.class_id = "warrior";
    context.cell_id = "BALMORA";
    const auto candidates = catalog.responses_for_speaker("GREETINGS", context);
    assert(candidates.size() == 1);
    assert(candidates.front() == &world.dialogue_infos[0]);
    assert(candidates.front()->response_text == "Welcome, traveler.");
    context.actor_rank = 4;
    context.actor_gender = 1;
    context.player_rank = 2;
    context.disposition = 60;
    const auto ranked_candidates = catalog.responses_for_speaker("Greetings", context);
    assert(ranked_candidates.size() == 2);
    assert(ranked_candidates[1] == &world.dialogue_infos[2]);
    context.disposition = 49;
    const auto low_disposition_candidates = catalog.responses_for_speaker("Greetings", context);
    assert(low_disposition_candidates.size() == 1);
    return 0;
}
