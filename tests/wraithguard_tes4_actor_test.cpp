#include <wraithguard/core/tes4_actor.hpp>

#include <cassert>
#include <variant>

int main() {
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
}
