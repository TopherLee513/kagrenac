#include <wraithguard/core/tes4_actor.hpp>
#include <keening/tes4/record_parser.hpp>

#include <cassert>
#include <cstddef>
#include <iostream>
#include <set>
#include <string>
#include <variant>

int main(int argc, char** argv) {
    using namespace keening::tes4;

    NPCRecord npc;
    npc.form_id = 0x01001234;
    npc.editor_id = "TestNpc";
    npc.display_name = "Test NPC";
    npc.model_path = "Characters/Test.nif";
    npc.script_id = 0x01000001;
    npc.race_id = 0x00000019;
    npc.class_id = 0x0000002A;
    npc.death_item = 0x01000002;
    npc.template_id = 0x01000003;
    npc.combat_style = 0x01000004;
    npc.configuration_flags = 0x00000021;
    npc.height = 1.25f;
    npc.ai_flags = 0x00000008;
    npc.ai_services = 0x00000010;
    npc.inventory.emplace_back(0x01000005, 2);
    npc.spells.push_back(0x01000006);
    npc.factions.push_back({0x01000007, 3});
    npc.head_parts.push_back(0x01000008);
    npc.hair_id = 0x01000009;
    npc.eye_ids.push_back(0x0100000A);

    const auto npc_definition = wraithguard::tes4::actor_definition(npc);
    assert(npc_definition.kind == wraithguard::tes4::ActorKind::Npc);
    assert(npc_definition.form_id == npc.form_id);
    assert(npc_definition.model_path == npc.model_path);
    assert(npc_definition.race_id == npc.race_id);
    assert(npc_definition.class_id == npc.class_id);
    assert(npc_definition.base_scale == npc.height && npc_definition.has_base_scale);
    assert(npc_definition.inventory == npc.inventory);
    assert(npc_definition.spells == npc.spells);
    assert(npc_definition.factions.size() == 1);
    assert(npc_definition.head_parts == npc.head_parts);
    assert(npc_definition.hair_id == npc.hair_id);
    assert(npc_definition.eye_ids == npc.eye_ids);
    assert(std::get<NPCRecord>(npc_definition.source_record).ai_services == npc.ai_services);

    CreatureRecord creature;
    creature.form_id = 0x01002000;
    creature.editor_id = "TestCreature";
    creature.display_name = "Test Creature";
    creature.model_path = "Creatures/Test.nif";
    creature.script_id = 0x0100000B;
    creature.scale = 1.5f;
    creature.has_scale = true;
    creature.death_item_id = 0x0100000C;
    creature.body_part_data_id = 0x0100000D;
    creature.configuration_flags = 0x00000012;
    creature.inventory_items.emplace_back(0x0100000E, 4);
    creature.spells.push_back(0x0100000F);

    const auto creature_definition = wraithguard::tes4::actor_definition(creature);
    assert(creature_definition.kind == wraithguard::tes4::ActorKind::Creature);
    assert(creature_definition.form_id == creature.form_id);
    assert(creature_definition.model_path == creature.model_path);
    assert(creature_definition.base_scale == creature.scale);
    assert(creature_definition.has_base_scale);
    assert(creature_definition.body_part_data_id == creature.body_part_data_id);
    assert(creature_definition.inventory.size() == 1);
    assert(creature_definition.inventory.front().first == 0x0100000E);
    assert(creature_definition.inventory.front().second == 4);
    assert(creature_definition.spells == creature.spells);
    assert(std::get<CreatureRecord>(creature_definition.source_record).sound_groups.size() ==
           creature.sound_groups.size());

    WorldData world;
    RaceRecord race;
    race.form_id = 0x01001000;
    race.female_body_parts.push_back({0, "Meshes/FemaleBody.nif", {}, {}, {}});
    race.male_body_parts.push_back({0, "Meshes/MaleBody.nif", {}, {}, {}});
    race.female_head_parts.push_back({0, "Meshes/FemaleHead.nif", {}, {}, {}});
    race.male_head_parts.push_back({0, "Meshes/MaleHead.nif", {}, {}, {}});
    race.male_default_hair_id = 0x01001020;
    race.female_default_hair_id = 0x01001021;
    race.eye_ids.push_back(0x01001030);
    world.races.push_back(race);

    HeadPartRecord head;
    head.form_id = 0x01001010;
    head.model_path = "Meshes/Head.nif";
    head.extra_parts.push_back(0x01001011);
    world.head_parts.push_back(head);
    HeadPartRecord extra_head;
    extra_head.form_id = 0x01001011;
    extra_head.model_path = "Meshes/Mouth.nif";
    extra_head.extra_parts.push_back(0x01001010); // Cycles must not duplicate parts.
    world.head_parts.push_back(extra_head);

    HairRecord hair;
    hair.form_id = 0x01001021;
    hair.model_path = "Meshes/Hair.nif";
    world.hairs.push_back(hair);
    HairRecord male_hair;
    male_hair.form_id = 0x01001020;
    male_hair.model_path = "Meshes/MaleHair.nif";
    world.hairs.push_back(male_hair);
    EyesRecord eyes;
    eyes.form_id = 0x01001030;
    eyes.texture_path = "Textures/Eyes.dds";
    world.eyes.push_back(eyes);

    ArmorRecord armor;
    armor.form_id = 0x01001040;
    armor.biped_model_list_id = 0x01001041;
    armor.biped_flags = 0x00000002;
    world.armors.push_back(armor);
    FormListRecord armor_parts;
    armor_parts.form_id = armor.biped_model_list_id;
    armor_parts.entries.push_back(0x01001042);
    world.form_lists.push_back(armor_parts);
    ArmorAddonRecord armor_addon;
    armor_addon.form_id = 0x01001042;
    armor_addon.biped_flags = 0x00000004;
    armor_addon.male_biped_model_path = "Meshes/ArmorMale.nif";
    armor_addon.female_biped_model_path = "Meshes/ArmorFemale.nif";
    world.armor_addons.push_back(armor_addon);
    RecordParser::build_indexes(world);

    NPCRecord female_npc;
    female_npc.race_id = race.form_id;
    female_npc.configuration_flags = 1;
    female_npc.head_parts.push_back(head.form_id);
    female_npc.eye_ids.push_back(eyes.form_id);
    female_npc.inventory.emplace_back(armor.form_id, 1);
    const auto female_appearance = wraithguard::tes4::resolve_npc_appearance(world, female_npc);
    assert(female_appearance.female);
    assert(female_appearance.model_parts.size() == 4);
    assert(female_appearance.model_parts[0].model_path == "Meshes/FemaleBody.nif");
    assert(female_appearance.model_parts[1].model_path == "Meshes/Head.nif");
    assert(female_appearance.model_parts[2].model_path == "Meshes/Mouth.nif");
    assert(female_appearance.model_parts[3].model_path == "Meshes/Hair.nif");
    assert(female_appearance.eye_texture_paths.size() == 1);
    assert(female_appearance.eye_texture_paths.front() == "Textures/Eyes.dds");
    assert(female_appearance.armor_candidates.size() == 1);
    assert(female_appearance.armor_candidates.front().model_path == "Meshes/ArmorFemale.nif");
    assert(female_appearance.armor_candidates.front().source_form_id == armor_addon.form_id);
    assert(female_appearance.armor_candidates.front().inventory_item_form_id == armor.form_id);
    assert(female_appearance.armor_candidates.front().biped_flags == armor_addon.biped_flags);
    assert(female_appearance.unresolved_form_ids.empty());

    NPCRecord male_npc;
    male_npc.race_id = race.form_id;
    const auto male_appearance = wraithguard::tes4::resolve_npc_appearance(world, male_npc);
    assert(!male_appearance.female);
    assert(male_appearance.model_parts.size() == 3);
    assert(male_appearance.model_parts[0].model_path == "Meshes/MaleBody.nif");
    assert(male_appearance.model_parts[1].model_path == "Meshes/MaleHead.nif");
    assert(male_appearance.model_parts[2].model_path == "Meshes/MaleHair.nif");
    male_npc.inventory.emplace_back(armor.form_id, 1);
    const auto male_armor_appearance = wraithguard::tes4::resolve_npc_appearance(world, male_npc);
    assert(male_armor_appearance.armor_candidates.size() == 1);
    assert(male_armor_appearance.armor_candidates.front().model_path == "Meshes/ArmorMale.nif");

    NPCRecord partial_npc;
    partial_npc.race_id = 0x0100FFFF;
    partial_npc.head_parts.push_back(head.form_id);
    partial_npc.hair_id = hair.form_id;
    partial_npc.eye_ids.push_back(eyes.form_id);
    const auto partial_appearance = wraithguard::tes4::resolve_npc_appearance(world, partial_npc);
    assert(partial_appearance.model_parts.size() == 3);
    assert(partial_appearance.eye_texture_paths.size() == 1);
    assert(partial_appearance.unresolved_form_ids.size() == 1);
    assert(partial_appearance.unresolved_form_ids.front() == partial_npc.race_id);

    if (argc == 3 && std::string(argv[1]) == "--retail-fo3") {
        keening::ESMReader reader;
        const std::set<std::string> types{
            "NPC_", "RACE", "ARMO", "ARMA", "FLST", "HDPT", "HAIR", "EYES"};
        if (!reader.load_types(argv[2], types, keening::GameId::Fo3)) {
            std::cerr << "Failed to read Fallout 3 plugin: " << reader.last_error() << '\n';
            return 1;
        }
        keening::tes4::RecordParser parser;
        keening::tes4::WorldData retail_world;
        if (!parser.parse_all(reader, retail_world)) {
            std::cerr << "Failed to parse selected Fallout 3 actor records\n";
            return 2;
        }
        if (reader.count_of("NPC_") != retail_world.npcs.size() ||
            reader.count_of("RACE") != retail_world.races.size() ||
            reader.count_of("ARMO") != retail_world.armors.size() ||
            reader.count_of("ARMA") != retail_world.armor_addons.size() ||
            reader.count_of("FLST") != retail_world.form_lists.size()) {
            std::cerr << "Selected record counts do not match typed records\n";
            return 3;
        }

        size_t npcs_with_armor = 0;
        size_t armor_candidates = 0;
        size_t candidates_with_models = 0;
        size_t unresolved_ids = 0;
        for (const auto& retail_npc : retail_world.npcs) {
            if (retail_npc.inventory.empty()) continue;
            const auto appearance = wraithguard::tes4::resolve_npc_appearance(retail_world, retail_npc);
            if (!appearance.armor_candidates.empty()) ++npcs_with_armor;
            armor_candidates += appearance.armor_candidates.size();
            for (const auto& candidate : appearance.armor_candidates) {
                if (!candidate.model_path.empty()) ++candidates_with_models;
            }
            unresolved_ids += appearance.unresolved_form_ids.size();
        }
        std::cout << "Fallout 3 retail actor resolver: " << retail_world.npcs.size()
                  << " NPCs, " << npcs_with_armor << " with resolved armor candidates, "
                  << candidates_with_models << '/' << armor_candidates
                  << " candidates with model paths, " << unresolved_ids
                  << " unresolved appearance links\n";
        return 0;
    }
    if (argc != 1) {
        std::cerr << "Usage: wraithguard_tes4_actor_test [--retail-fo3 Fallout3.esm]\n";
        return 4;
    }
}
