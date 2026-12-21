#include <wraithguard/core/tes4_actor.hpp>

namespace wraithguard::tes4 {

ActorDefinition actor_definition(const keening::tes4::NPCRecord& record) {
    ActorDefinition result;
    result.kind = ActorKind::Npc;
    result.form_id = record.form_id;
    result.editor_id = record.editor_id;
    result.display_name = record.display_name;
    result.model_path = record.model_path;
    result.script_id = record.script_id;
    result.race_id = record.race_id;
    result.class_id = record.class_id;
    result.death_item_id = record.death_item;
    result.template_id = record.template_id;
    result.combat_style_id = record.combat_style;
    result.base_scale = record.height;
    result.configuration_flags = record.configuration_flags;
    result.ai_flags = record.ai_flags;
    result.ai_services = record.ai_services;
    result.inventory = record.inventory;
    result.spells = record.spells;
    result.ai_packages = record.ai_packages;
    result.factions = record.factions;
    result.head_parts = record.head_parts;
    result.hair_id = record.hair_id;
    result.eye_ids = record.eye_ids;
    result.source_record = record;
    return result;
}

ActorDefinition actor_definition(const keening::tes4::CreatureRecord& record) {
    ActorDefinition result;
    result.kind = ActorKind::Creature;
    result.form_id = record.form_id;
    result.editor_id = record.editor_id;
    result.display_name = record.display_name;
    result.model_path = record.model_path;
    result.script_id = record.script_id;
    result.death_item_id = record.death_item_id;
    result.template_id = record.template_id;
    result.combat_style_id = record.combat_style_id;
    result.body_part_data_id = record.body_part_data_id;
    result.base_scale = record.scale;
    result.has_base_scale = record.has_scale;
    result.configuration_flags = record.configuration_flags;
    result.inventory.reserve(record.inventory_items.size());
    for (const auto& item : record.inventory_items)
        result.inventory.emplace_back(item.first, item.second);
    result.spells = record.spells;
    result.factions = record.factions;
    result.source_record = record;
    return result;
}

} // namespace wraithguard::tes4
