#include <wraithguard/core/tes3_inventory.hpp>

#include <cmath>
#include <limits>

int main() {
    using namespace wraithguard::tes3;
    keening::tes3::WorldData world;
    auto& potion = world.alchemies.emplace_back();
    potion.editor_id = "potion_restore_health";
    potion.display_name = "Restore Health Potion";
    potion.model_path = "meshes/potion.nif";
    potion.texture_path = "icons/potion.dds";
    potion.weight = 0.5f;
    potion.value = 25.0f;
    auto& sword = world.weapons.emplace_back();
    sword.editor_id = "iron_sword";
    sword.display_name = "Iron Sword";
    sword.model_path = "meshes/w/iron_sword.nif";
    sword.icon_path = "textures/icons/iron_sword.dds";
    sword.weight = 8.0f;
    sword.health = 100;
    sword.enchantment_id = "fire_damage";
    sword.weapon_type = 1;
    sword.chop_min = 2;
    sword.chop_max = 12;
    sword.slash_min = 3;
    sword.slash_max = 15;
    sword.thrust_min = 4;
    sword.thrust_max = 10;
    sword.speed = 1.25f;
    sword.reach = 1.0f;
    auto& cuirass = world.armors.emplace_back();
    cuirass.editor_id = "iron_cuirass";
    cuirass.display_name = "Iron Cuirass";
    cuirass.model_path = "meshes/a/iron_cuirass.nif";
    cuirass.icon_path = "textures/icons/iron_cuirass.dds";
    cuirass.weight = 20.0f;
    cuirass.armor_type = 1;
    cuirass.armor_value = 18;
    cuirass.body_parts.push_back({3, "meshes/b/iron_cuirass_m.nif", "meshes/b/iron_cuirass_f.nif"});
    auto& shirt = world.clothings.emplace_back();
    shirt.editor_id = "linen_shirt";
    shirt.body_parts.push_back({3, "meshes/b/linen_shirt_m.nif", "meshes/b/linen_shirt_f.nif"});

    ItemCatalog catalog;
    catalog.rebuild(world);
    const auto* definition = catalog.find("POTION_RESTORE_HEALTH");
    if (!definition || definition->name != "Restore Health Potion"
        || definition->icon_path != "icons/potion.dds" || catalog.find("missing")) return 1;
    const auto* sword_definition = catalog.find("IRON_SWORD");
    const auto* cuirass_definition = catalog.find("iron_cuirass");
    if (!sword_definition || sword_definition->weapon_speed != 1.25f
        || sword_definition->weapon_reach != 1.0f || sword_definition->chop_max != 12
        || sword_definition->slash_min != 3 || sword_definition->thrust_max != 10
        || sword_definition->model_path != "meshes/w/iron_sword.nif"
        || sword_definition->icon_path != "textures/icons/iron_sword.dds"
        || !cuirass_definition || cuirass_definition->armor_rating != 18
        || cuirass_definition->armor_type != 1
        || cuirass_definition->model_path != "meshes/a/iron_cuirass.nif"
        || cuirass_definition->icon_path != "textures/icons/iron_cuirass.dds"
        || cuirass_definition->equipped_body_parts.size() != 1
        || cuirass_definition->equipped_body_parts.front().body_part_index != 3
        || cuirass_definition->equipped_body_parts.front().male_model != "meshes/b/iron_cuirass_m.nif"
        || cuirass_definition->equipped_body_parts.front().female_model != "meshes/b/iron_cuirass_f.nif") return 7;

    Inventory player;
    Inventory chest;
    std::string error;
    if (!player.add({"potion_restore_health", 5}, catalog, error)
        || !player.add({"IRON_SWORD", 1, 75, std::nullopt, "guard"}, catalog, error)
        || !player.add({"iron_sword", 1, 60, std::nullopt, "guard"}, catalog, error)
        || player.stacks().size() != 3 || player.total_weight(catalog) != 18.5f) return 2;

    const auto base_load = calculate_encumbrance(player, catalog, 3);
    if (base_load.current_weight != 18.5 || base_load.capacity != 15.0
        || !base_load.overburdened || base_load.capacity_fraction <= 1.0) return 8;
    const auto feathered_load = calculate_encumbrance(player, catalog, 3, 0.0, 5.0);
    if (feathered_load.capacity != 20.0 || feathered_load.overburdened) return 9;
    const auto exact_capacity = calculate_encumbrance(player, catalog, 3, 0.0, 3.5);
    if (exact_capacity.capacity != 18.5 || exact_capacity.overburdened
        || exact_capacity.capacity_fraction != 1.0) return 10;
    const auto burdened_load = calculate_encumbrance(player, catalog, 3, 5.0, 0.0);
    if (burdened_load.capacity != 10.0 || !burdened_load.overburdened) return 11;
    const auto no_capacity = calculate_encumbrance(player, catalog, 0);
    if (no_capacity.capacity != 0.0 || !no_capacity.overburdened
        || !std::isinf(no_capacity.capacity_fraction)) return 12;

    if (transfer_items(player, chest, "POTION_RESTORE_HEALTH", 2, catalog, 0.5f, error)
        || error.empty() || player.stacks().front().count != 5 || !chest.empty()) return 3;
    if (!transfer_items(player, chest, "POTION_RESTORE_HEALTH", 2, catalog, 1.0f, error)
        || player.stacks().front().count != 3 || chest.stacks().size() != 1
        || chest.stacks().front().count != 2) return 4;

    std::vector<ItemStack> removed;
    if (!player.remove("iron_sword", 1, catalog, removed, error)
        || removed.size() != 1 || removed.front().condition != 75
        || player.stacks().size() != 2) return 5;

    keening::tes3::NPCRecord actor;
    actor.inventory = {{"potion_restore_health", 2}, {"missing_item", 1}, {"iron_sword", 0}};
    std::vector<std::string> actor_diagnostics;
    const auto actor_inventory = build_actor_inventory(actor, catalog, actor_diagnostics);
    if (actor_inventory.stacks().size() != 1 || actor_inventory.stacks().front().count != 2
        || actor_diagnostics.size() != 2) return 13;

    Inventory equipment_inventory;
    if (!equipment_inventory.add({"iron_cuirass", 1}, catalog, error)
        || !equipment_inventory.add({"linen_shirt", 1}, catalog, error)
        || !equipment_inventory.add({"iron_sword", 1}, catalog, error)
        || !equipment_inventory.add({"potion_restore_health", 1}, catalog, error)) return 16;
    Equipment equipment;
    if (!equipment.set_item_equipped("IRON_CUIRASS", true, equipment_inventory, catalog, error)
        || !equipment.is_equipped("iron_cuirass")) return 17;
    if (!equipment.set_item_equipped("linen_shirt", true, equipment_inventory, catalog, error)
        || equipment.is_equipped("iron_cuirass") || !equipment.is_equipped("linen_shirt")) return 18;
    if (!equipment.set_item_equipped("iron_sword", true, equipment_inventory, catalog, error)
        || !equipment.is_equipped("iron_sword")) return 19;
    if (equipment.set_item_equipped("potion_restore_health", true,
            equipment_inventory, catalog, error) || error.empty()) return 20;
    Inventory empty_inventory;
    if (equipment.set_item_equipped("iron_cuirass", true, empty_inventory, catalog, error)
        || error.empty()) return 21;
    if (!equipment.set_item_equipped("linen_shirt", false, equipment_inventory, catalog, error)
        || equipment.is_equipped("linen_shirt") || !equipment.is_equipped("iron_sword")) return 22;

    keening::tes3::ContainerRecord container;
    container.organic = 1;
    container.items = {
        {"potion_restore_health", 2, true, false},
        {"potion_restore_health", 1, false, true},
        {"missing_item", 3, false, false},
        {"iron_sword", 0, false, false}
    };
    const auto container_inventory = build_container_inventory(container, catalog);
    if (!container_inventory.organic || container_inventory.inventory.stacks().size() != 2
        || container_inventory.diagnostics.size() != 2) return 14;
    const auto& restocking = container_inventory.inventory.stacks()[0];
    const auto& organic_item = container_inventory.inventory.stacks()[1];
    if (!restocking.restocking || restocking.organic || restocking.count != 2
        || organic_item.restocking || !organic_item.organic || organic_item.count != 1) return 15;

    if (player.add({"missing", 1}, catalog, error)
        || player.add({"iron_sword", 0}, catalog, error)
        || player.add({"potion_restore_health", std::numeric_limits<int>::max()}, catalog, error))
        return 6;
    return 0;
}
