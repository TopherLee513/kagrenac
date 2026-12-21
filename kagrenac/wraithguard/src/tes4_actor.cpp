#include <wraithguard/core/tes4_actor.hpp>

#include <algorithm>
#include <cmath>
#include <set>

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
    result.has_base_scale = std::isfinite(record.height) && record.height > 0.0f;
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

ActorAppearance resolve_npc_appearance(const keening::tes4::WorldData& world,
                                       const keening::tes4::NPCRecord& record) {
    using ModelPart = keening::tes4::RaceRecord::ModelPart;
    using PartKind = ActorModelPart::Kind;

    ActorAppearance result;
    // In TES4-family NPC ACBS flags, bit 0 selects the female appearance.
    result.female = (record.configuration_flags & 0x00000001u) != 0;

    const keening::tes4::RaceRecord* race = nullptr;
    if (const auto found = world.races_by_id.find(record.race_id);
        found != world.races_by_id.end()) race = found->second;
    if (race == nullptr) {
        if (record.race_id != 0) result.unresolved_form_ids.push_back(record.race_id);
    } else {
        const auto& body_parts = result.female ? race->female_body_parts : race->male_body_parts;
        for (const ModelPart& part : body_parts) {
            if (!part.model_path.empty())
                result.model_parts.push_back({PartKind::Body, race->form_id, part.index, part.model_path});
        }
        if (body_parts.empty()) {
            const auto& legacy_body = result.female ? race->female_body : race->male_body;
            if (!legacy_body.empty())
                result.model_parts.push_back({PartKind::Body, race->form_id, 0, legacy_body});
        }
    }

    std::vector<keening::tes4::FormID> selected_head_parts = record.head_parts;
    if (selected_head_parts.empty()) {
        if (race != nullptr) {
            const auto& race_head_parts = result.female ? race->female_head_parts : race->male_head_parts;
            for (const auto& part : race_head_parts) {
                if (!part.model_path.empty())
                    result.model_parts.push_back({PartKind::Head, race->form_id, part.index, part.model_path});
            }
        }
    } else {
        std::set<keening::tes4::FormID> visited;
        std::vector<keening::tes4::FormID> pending(selected_head_parts.rbegin(), selected_head_parts.rend());
        while (!pending.empty()) {
            const auto id = pending.back();
            pending.pop_back();
            if (id == 0 || !visited.insert(id).second) continue;
            const auto found = world.head_parts_by_id.find(id);
            if (found == world.head_parts_by_id.end() || found->second == nullptr) {
                result.unresolved_form_ids.push_back(id);
                continue;
            }
            const auto& part = *found->second;
            if (!part.model_path.empty())
                result.model_parts.push_back({PartKind::Head, part.form_id, 0, part.model_path});
            for (auto extra = part.extra_parts.rbegin(); extra != part.extra_parts.rend(); ++extra)
                pending.push_back(*extra);
        }
    }

    auto hair_id = record.hair_id;
    if (hair_id == 0 && race != nullptr)
        hair_id = result.female ? race->female_default_hair_id : race->male_default_hair_id;
    if (hair_id != 0) {
        const auto found = world.hairs_by_id.find(hair_id);
        if (found == world.hairs_by_id.end() || found->second == nullptr)
            result.unresolved_form_ids.push_back(hair_id);
        else if (!found->second->model_path.empty())
            result.model_parts.push_back({PartKind::Hair, hair_id, 0, found->second->model_path});
    }

    const auto& eye_ids = record.eye_ids.empty() && race != nullptr ? race->eye_ids : record.eye_ids;
    for (const auto eye_id : eye_ids) {
        const auto found = world.eyes_by_id.find(eye_id);
        if (found == world.eyes_by_id.end() || found->second == nullptr)
            result.unresolved_form_ids.push_back(eye_id);
        else if (!found->second->texture_path.empty())
            result.eye_texture_paths.push_back(found->second->texture_path);
    }

    for (const auto& [item_id, count] : record.inventory) {
        if (item_id == 0 || count <= 0) continue;
        const auto armor_found = world.armors_by_id.find(item_id);
        if (armor_found == world.armors_by_id.end() || armor_found->second == nullptr) continue;
        const auto& armor = *armor_found->second;
        if (armor.biped_model_list_id == 0) {
            const auto& path = result.female && !armor.female_model_path.empty()
                ? armor.female_model_path : armor.model_path;
            if (!path.empty())
                result.armor_candidates.push_back({PartKind::Armor, armor.form_id, 0, path,
                                                   armor.form_id, armor.biped_flags});
            continue;
        }

        const auto list_found = world.form_lists_by_id.find(armor.biped_model_list_id);
        if (list_found == world.form_lists_by_id.end() || list_found->second == nullptr) {
            result.unresolved_form_ids.push_back(armor.biped_model_list_id);
            continue;
        }
        for (const auto addon_id : list_found->second->entries) {
            if (addon_id == 0) continue;
            const auto addon_found = world.armor_addons_by_id.find(addon_id);
            if (addon_found == world.armor_addons_by_id.end() || addon_found->second == nullptr) {
                result.unresolved_form_ids.push_back(addon_id);
                continue;
            }
            const auto& addon = *addon_found->second;
            const auto& path = result.female && !addon.female_biped_model_path.empty()
                ? addon.female_biped_model_path : addon.male_biped_model_path;
            if (!path.empty())
                result.armor_candidates.push_back({PartKind::Armor, addon.form_id, 0, path,
                                                   armor.form_id, addon.biped_flags});
        }
    }
    return result;
}

} // namespace wraithguard::tes4
