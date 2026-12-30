#include <wraithguard/core/tes3_actor.hpp>
#include <wraithguard/core/tes3_content.hpp>
#include <wraithguard/core/tes3_inventory.hpp>
#include <keening/tes3/record_parser.hpp>

#include <array>
#include <cstdint>
#include <vector>

int main() {
    using namespace wraithguard::tes3;

    keening::tes3::NPCRecord npc;
    npc.editor_id = "fixture_npc";
    npc.display_name = "Fixture NPC";
    npc.model_path = "meshes\\actors\\fixture.nif";
    npc.race_id = "dark_elf";
    npc.class_id = "warrior";
    npc.faction_id = "fighters_guild";
    npc.female = true;
    npc.flags = 1;
    npc.attributes.level = 12;
    npc.attributes.health = 83;
    npc.attributes.magicka = 47;
    npc.attributes.fatigue = 106;
    npc.attributes.strength = 71;
    npc.attributes.intelligence = 62;
    npc.attributes.willpower = 59;
    npc.attributes.agility = 68;
    npc.attributes.speed = 54;
    npc.attributes.endurance = 73;
    npc.attributes.personality = 43;
    npc.attributes.luck = 39;
    for (std::size_t i = 0; i < npc.skills.size(); ++i)
        npc.skills[i] = static_cast<std::int32_t>(i * 3);

    const auto definition = actor_definition(npc);
    if (definition.id != "fixture_npc" || definition.name != "Fixture NPC"
        || definition.model_path != "meshes\\actors\\fixture.nif"
        || definition.race_id != "dark_elf" || definition.class_id != "warrior"
        || definition.faction_id != "fighters_guild" || definition.level != 12
        || !definition.female
        || definition.health != 83 || definition.magicka != 47 || definition.fatigue != 106)
        return 1;

    constexpr std::array<std::int32_t, 8> expected_attributes{71, 62, 59, 68, 54, 73, 43, 39};
    if (definition.attributes.values != expected_attributes
        || definition.attributes.get(Attribute::Endurance) != 73
        || definition.skills.get(Skill::Marksman) != 69
        || definition.skills.get(Skill::HandToHand) != 78)
        return 2;

    auto state = ActorState::instantiate(definition);
    if (state.current_health != 83 || state.current_magicka != 47 || state.current_fatigue != 106
        || state.attributes.get(Attribute::Strength) != 71
        || state.skills.get(Skill::LongBlade) != 15)
        return 3;

    state.attributes.set(Attribute::Strength, 74);
    state.skills.set(Skill::LongBlade, 22);
    state.current_health = 41;
    if (state.attributes.get(Attribute::Strength) != 74
        || state.skills.get(Skill::LongBlade) != 22 || state.current_health != 41
        || definition.attributes.get(Attribute::Strength) != 71
        || definition.skills.get(Skill::LongBlade) != 15 || definition.health != 83)
        return 4;

    keening::tes3::WorldData world;
    // Typical placed NPCs are assembled from BODY parts rather than an NPC MODL.
    npc.model_path.clear();
    world.npcs.push_back(npc);
    auto& base_race = world.races.emplace_back();
    base_race.editor_id = "dark_elf";
    base_race.display_name = "Dark Elf (old)";
    auto& override_race = world.races.emplace_back();
    override_race.editor_id = "DARK_ELF";
    override_race.display_name = "Dark Elf";
    auto& character_class = world.classes.emplace_back();
    character_class.editor_id = "warrior";
    character_class.display_name = "Warrior";
    auto& faction = world.factions.emplace_back();
    faction.editor_id = "fighters_guild";
    faction.display_name = "Fighters Guild";
    auto& birthsign = world.birthsigns.emplace_back();
    birthsign.editor_id = "the_warrior";
    birthsign.display_name = "The Warrior";
    birthsign.powers = {"warrior_ability"};
    birthsign.spells = {"warrior_spell"};
    override_race.gender_attributes.female = {30, 50, 40, 40, 40, 30, 40, 40};
    override_race.gender_attributes.male = {40, 40, 30, 40, 40, 40, 30, 40};
    override_race.heights = {1.0f, 0.9f};
    override_race.weights = {1.0f, 0.8f};
    override_race.skill_bonuses[static_cast<std::uint32_t>(Skill::Marksman)] = 5;
    auto& skill = world.skills.emplace_back();
    skill.index = static_cast<std::int32_t>(Skill::Marksman);
    skill.editor_id = "marksman";
    skill.description = "Skill fixture";
    auto& female_head = world.body_parts.emplace_back();
    female_head.editor_id = "b_n_dark_elf_f_head_01";
    female_head.race_name = "Dark Elf";
    female_head.part = 1;
    female_head.part_type = 0;
    female_head.model_path = R"(meshes\b_n_dark_elf_f_head_01.nif)";
    auto& female_body = world.body_parts.emplace_back();
    female_body.editor_id = "b_n_dark_elf_f_chest_01";
    female_body.race_name = "dark_elf";
    female_body.part = 4;
    female_body.part_type = 0;
    female_body.model_path = R"(meshes\b_n_dark_elf_f_chest_01.nif)";
    auto& male_head = world.body_parts.emplace_back();
    male_head.editor_id = "b_n_dark_elf_m_head_01";
    male_head.race_name = "Dark Elf";
    male_head.part = 1;
    male_head.model_path = R"(meshes\b_n_dark_elf_m_head_01.nif)";
    auto& clothed_head = world.body_parts.emplace_back();
    clothed_head.editor_id = "b_n_dark_elf_f_head_clothing_01";
    clothed_head.race_name = "Dark Elf";
    clothed_head.part = 1;
    clothed_head.part_type = 1;
    clothed_head.model_path = R"(meshes\clothed_head.nif)";

    CharacterCatalog catalog;
    catalog.rebuild(world);
    const auto resolved = catalog.npc_definition("FIXTURE_NPC");
    if (!resolved || resolved->race_name != "Dark Elf" || resolved->class_name != "Warrior"
        || resolved->faction_name != "Fighters Guild"
        || catalog.find_race("dark_elf") != &override_race
        || catalog.find_birthsign("THE_WARRIOR") != &birthsign
        || catalog.find_skill(static_cast<std::int32_t>(Skill::Marksman)) != &skill
        || catalog.find_npc("missing") != nullptr)
        return 5;
    const auto body_parts = catalog.npc_body_parts("FIXTURE_NPC");
    if (body_parts.size() != 2 || body_parts[0].part != 1
        || body_parts[0].model_path != "meshes\\b_n_dark_elf_f_head_01.nif"
        || body_parts[0].attachment_bone != "Head"
        || body_parts[1].part != 4
        || body_parts[1].model_path != "meshes\\b_n_dark_elf_f_chest_01.nif"
        || body_parts[1].attachment_bone != "Groin")
        return 6;
    const auto player_body_parts = catalog.player_body_parts("DARK_ELF", true);
    const auto male_body_parts = catalog.player_body_parts("dark_elf", false);
    if (player_body_parts.size() != 2 || player_body_parts[0].part != 1
        || player_body_parts[0].model_path != "meshes\\b_n_dark_elf_f_head_01.nif"
        || player_body_parts[1].part != 4
        || male_body_parts.size() != 1
        || male_body_parts[0].model_path != "meshes\\b_n_dark_elf_m_head_01.nif"
        || !catalog.player_body_parts("missing_race", false).empty())
        return 8;

    keening::ESMRecord creature_record;
    creature_record.type = "CREA";
    keening::SubRecord short_npdt;
    short_npdt.type = "NPDT";
    short_npdt.data.resize(24, 0xff);
    creature_record.subrecords.push_back(std::move(short_npdt));
    std::vector<keening::tes3::CreatureRecord> creatures;
    keening::tes3::RecordParser parser;
    if (!parser.ingest_creature(creature_record, creatures) || creatures.size() != 1
        || creatures.front().attributes.level != 1 || creatures.front().attributes.health != 100)
        return 7;

    keening::ESMRecord npc_record;
    npc_record.type = "NPC_";
    keening::SubRecord npc_name;
    npc_name.type = "NAME";
    npc_name.data = {'f', 'i', 'x', 't', 'u', 'r', 'e', 0};
    keening::SubRecord npc_race;
    npc_race.type = "RNAM";
    npc_race.data = {'I', 'm', 'p', 'e', 'r', 'i', 'a', 'l', 0};
    keening::SubRecord npc_head_id;
    npc_head_id.type = "BNAM";
    npc_head_id.data = {'i', 'm', 'p', 'e', 'r', 'i', 'a', 'l', '_', 'f', '_', 'h', 'e', 'a', 'd', 0};
    keening::SubRecord npc_hair_id;
    npc_hair_id.type = "KNAM";
    npc_hair_id.data = {'i', 'm', 'p', 'e', 'r', 'i', 'a', 'l', '_', 'f', '_', 'h', 'a', 'i', 'r', 0};
    keening::SubRecord npc_flags;
    npc_flags.type = "FLAG";
    npc_flags.data = {1, 0, 0, 0};
    npc_record.subrecords = {npc_name, npc_race, npc_head_id, npc_hair_id, npc_flags};
    std::vector<keening::tes3::NPCRecord> parsed_npcs;
    if (!parser.ingest_npc(npc_record, parsed_npcs) || parsed_npcs.size() != 1
        || parsed_npcs.front().race_id != "Imperial"
        || parsed_npcs.front().head_id != "imperial_f_head"
        || parsed_npcs.front().hair_id != "imperial_f_hair"
        || !parsed_npcs.front().female || parsed_npcs.front().flags != 1)
        return 9;

    // The parsed TES3 RNAM value must be sufficient for Wraithguard to choose
    // the NPC's gender/race-specific skin meshes.
    keening::tes3::WorldData parsed_actor_world;
    parsed_actor_world.npcs = parsed_npcs;
    auto& imperial_race = parsed_actor_world.races.emplace_back();
    imperial_race.editor_id = "Imperial";
    imperial_race.display_name = "Imperial";
    auto& imperial_head = parsed_actor_world.body_parts.emplace_back();
    imperial_head.editor_id = "b_n_imperial_f_head_01";
    imperial_head.race_name = "Imperial";
    imperial_head.part_type = 0;
    imperial_head.model_path = R"(meshes\b_n_imperial_f_head_01.nif)";
    auto& imperial_specific_head = parsed_actor_world.body_parts.emplace_back();
    imperial_specific_head.editor_id = "imperial_f_head";
    imperial_specific_head.race_name = "Imperial";
    imperial_specific_head.part = 0;
    imperial_specific_head.part_type = 0;
    imperial_specific_head.model_path = R"(meshes\b_n_imperial_f_specific_head.nif)";
    auto& imperial_specific_hair = parsed_actor_world.body_parts.emplace_back();
    imperial_specific_hair.editor_id = "imperial_f_hair";
    imperial_specific_hair.race_name = "Imperial";
    imperial_specific_hair.part = 1;
    imperial_specific_hair.part_type = 0;
    imperial_specific_hair.model_path = R"(meshes\b_n_imperial_f_specific_hair.nif)";
    auto& imperial_chest = parsed_actor_world.body_parts.emplace_back();
    imperial_chest.editor_id = "b_n_imperial_f_chest";
    imperial_chest.race_name = "Imperial";
    imperial_chest.part = 3;
    imperial_chest.part_type = 0;
    imperial_chest.model_path = R"(meshes\b_n_imperial_f_skins.nif)";
    CharacterCatalog parsed_catalog;
    parsed_catalog.rebuild(parsed_actor_world);
    const auto parsed_body = parsed_catalog.npc_body_parts("fixture");
    if (parsed_body.size() != 3
        || parsed_body[0].model_path != R"(meshes\b_n_imperial_f_specific_head.nif)"
        || parsed_body[1].model_path != R"(meshes\b_n_imperial_f_specific_hair.nif)"
        || parsed_body[2].model_path != R"(meshes\b_n_imperial_f_skins.nif)")
        return 10;

    // NPC_ NPCO records possessions without a worn/equipped bit. Keep those
    // items out of the visible body until runtime equipment state is explicit.
    parsed_actor_world.npcs.front().inventory.emplace_back("fixture_armor", 1);
    auto& fixture_armor = parsed_actor_world.armors.emplace_back();
    fixture_armor.editor_id = "fixture_armor";
    fixture_armor.body_parts.push_back({3, "meshes\\armor_male.nif", "meshes\\armor_female.nif"});
    parsed_actor_world.npcs.front().inventory.emplace_back("fixture_robe", 1);
    auto& fixture_clothing = parsed_actor_world.clothings.emplace_back();
    fixture_clothing.editor_id = "fixture_robe";
    fixture_clothing.body_parts.push_back({5, "meshes\\robe_male.nif", "meshes\\robe_female.nif"});
    ItemCatalog parsed_items;
    parsed_items.rebuild(parsed_actor_world);
    const auto equipped_body = parsed_catalog.npc_body_parts("fixture", &parsed_items);
    if (equipped_body.size() != 3
        || equipped_body[0].model_path != R"(meshes\b_n_imperial_f_specific_head.nif)"
        || equipped_body[1].model_path != R"(meshes\b_n_imperial_f_specific_hair.nif)"
        || equipped_body[2].model_path != R"(meshes\b_n_imperial_f_skins.nif)")
        return 12;
    const std::vector<std::string> explicitly_equipped{"fixture_robe"};
    const auto explicit_equipment_body = parsed_catalog.npc_body_parts(
        "fixture", &parsed_items, &explicitly_equipped);
    if (explicit_equipment_body.size() != 5
        || explicit_equipment_body[0].model_path != R"(meshes\b_n_imperial_f_specific_head.nif)"
        || explicit_equipment_body[1].model_path != R"(meshes\b_n_imperial_f_specific_hair.nif)"
        || explicit_equipment_body[2].model_path != R"(meshes\b_n_imperial_f_skins.nif)"
        || explicit_equipment_body[3].model_path != "meshes\\robe_female.nif"
        || explicit_equipment_body[3].attachment_bone != "Left Hand"
        || explicit_equipment_body[4].model_path != "meshes\\robe_female.nif"
        || explicit_equipment_body[4].attachment_bone != "Right Hand")
        return 13;

    auto& creature = world.creatures.emplace_back();
    creature.editor_id = "cliff_racer";
    creature.model_path = R"(meshes\c\cliff_racer.nif)";
    creature.scale = 1.25f;
    creature.has_scale = true;
    auto& actor_cell = world.cells.emplace_back();
    actor_cell.editor_id = "Actor Fixture";
    actor_cell.references.emplace_back().object_id = "fixture_npc_01";
    actor_cell.references.emplace_back().object_id = "cliff_racer_01";
    ModelIndex model_index;
    model_index.rebuild(world);
    const auto content = resolve_cell_content(world, model_index, actor_cell);
    if (content.references.size() != 2 || !content.references[0].model_path.empty()
        || content.references[0].actor_body_parts.size() != 2
        || content.references[0].actor_body_parts[0].model_path
            != R"(meshes\b_n_dark_elf_f_head_01.nif)"
        || content.references[1].model_path != R"(meshes\c\cliff_racer.nif)"
        || content.references[1].model_scale != 1.25f)
        return 8;

    // Plugin layers can replace a vanilla BODY record by reusing the same
    // body-part slot; the last matching record must supply the visible model.
    auto& better_bodies_head = world.body_parts.emplace_back();
    better_bodies_head.editor_id = "b_n_dark_elf_f_head_01";
    better_bodies_head.race_name = "Dark Elf";
    better_bodies_head.part = 1;
    better_bodies_head.part_type = 0;
    better_bodies_head.model_path = R"(meshes\better_bodies\bb_darkelf_head.nif)";
    catalog.rebuild(world);
    const auto overridden_parts = catalog.npc_body_parts("FIXTURE_NPC");
    if (overridden_parts.size() != 2 || overridden_parts[0].model_path
        != R"(meshes\better_bodies\bb_darkelf_head.nif)")
        return 11;

    // An optional total-conversion mod may point multiple BODY slots at one
    // complete skinned body. The effective load-order override should replace
    // vanilla per-slot meshes, then instantiate that full body exactly once.
    better_bodies_head.model_path = R"(meshes\better_bodies\bb_skin_f.nif)";
    auto& better_bodies_chest = world.body_parts.emplace_back();
    better_bodies_chest.editor_id = "b_n_dark_elf_f_chest_01";
    better_bodies_chest.race_name = "Dark Elf";
    better_bodies_chest.part = 4;
    better_bodies_chest.part_type = 0;
    better_bodies_chest.model_path = R"(meshes\better_bodies\bb_skin_f.nif)";
    catalog.rebuild(world);
    const auto full_skin_parts = catalog.npc_body_parts("FIXTURE_NPC");
    if (full_skin_parts.size() != 1
        || full_skin_parts[0].model_path != R"(meshes\better_bodies\bb_skin_f.nif)")
        return 14;

    const auto player = catalog.player_profile("dark_elf", "WARRIOR", "the_warrior", true);
    if (!player || !player->female || player->race_name != "Dark Elf"
        || player->class_name != "Warrior" || player->birthsign_name != "The Warrior"
        || player->attributes.get(Attribute::Intelligence) != 50
        || player->attributes.get(Attribute::Strength) != 30
        || player->skill_bonuses.get(Skill::Marksman) != 5
        || player->height != 0.9f || player->weight != 0.8f
        || player->birthsign_powers.size() != 1 || player->birthsign_powers.front() != "warrior_ability"
        || player->birthsign_spells.size() != 1 || player->birthsign_spells.front() != "warrior_spell")
        return 10;
    const auto male = catalog.player_profile("DARK_ELF", "warrior", "THE_WARRIOR", false);
    if (!male || male->female || male->attributes.get(Attribute::Strength) != 40
        || male->height != 1.0f || male->weight != 1.0f)
        return 11;
    if (catalog.player_profile("missing", "warrior", "the_warrior", true))
        return 12;

    return 0;
}
