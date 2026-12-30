#include <wraithguard/core/tes3_inventory.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace wraithguard::tes3 {
namespace {

std::string folded(std::string_view value) {
    std::string result(value);
    for (char& c : result) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    return result;
}

bool same_stack(const ItemStack& a, const ItemStack& b) {
    return folded(a.item_id) == folded(b.item_id) && a.condition == b.condition
        && a.enchantment_charge == b.enchantment_charge && folded(a.owner_id) == folded(b.owner_id)
        && a.restocking == b.restocking && a.organic == b.organic;
}

template <typename Record>
void index_items(const std::vector<Record>& records, ItemKind kind,
                 std::unordered_map<std::string, ItemDefinition>& items) {
    for (const auto& record : records) {
        if (record.editor_id.empty()) continue;
        ItemDefinition item;
        item.id = record.editor_id;
        item.name = record.display_name.empty() ? item.id : record.display_name;
        item.kind = kind;
        item.model_path = record.model_path;
        item.weight = record.weight;
        item.value = record.value;
        if constexpr (requires { record.icon_path; record.texture_path; })
            item.icon_path = record.icon_path.empty() ? record.texture_path : record.icon_path;
        else if constexpr (requires { record.icon_path; }) item.icon_path = record.icon_path;
        else if constexpr (requires { record.texture_path; }) item.icon_path = record.texture_path;
        if constexpr (requires { record.body_parts; }) {
            for (const auto& part : record.body_parts)
                item.equipped_body_parts.push_back({part.index, part.male_model, part.female_model});
        }
        if constexpr (requires { record.health; })
            item.condition_capacity = std::max<std::int32_t>(0, static_cast<std::int32_t>(record.health));
        if constexpr (requires { record.enchantment_id; }) item.enchantment_id = record.enchantment_id;
        if constexpr (requires { record.script_id; }) item.script_id = record.script_id;
        if constexpr (requires { record.speed; }) item.weapon_speed = record.speed;
        if constexpr (requires { record.reach; }) item.weapon_reach = record.reach;
        if constexpr (requires { record.weapon_type; }) item.weapon_type = record.weapon_type;
        if constexpr (requires { record.chop_min; }) item.chop_min = record.chop_min;
        if constexpr (requires { record.chop_max; }) item.chop_max = record.chop_max;
        if constexpr (requires { record.slash_min; }) item.slash_min = record.slash_min;
        if constexpr (requires { record.slash_max; }) item.slash_max = record.slash_max;
        if constexpr (requires { record.thrust_min; }) item.thrust_min = record.thrust_min;
        if constexpr (requires { record.thrust_max; }) item.thrust_max = record.thrust_max;
        if constexpr (requires { record.armor_value; }) item.armor_rating = record.armor_value;
        if constexpr (requires { record.armor_type; }) item.armor_type = record.armor_type;
        if constexpr (requires { record.enchantment; })
            item.enchantment_capacity = static_cast<std::int32_t>(record.enchantment);
        items.insert_or_assign(folded(item.id), std::move(item));
    }
}

} // namespace

void ItemCatalog::rebuild(const keening::tes3::WorldData& world) {
    m_items.clear();
    index_items(world.weapons, ItemKind::Weapon, m_items);
    index_items(world.armors, ItemKind::Armor, m_items);
    index_items(world.clothings, ItemKind::Clothing, m_items);
    index_items(world.books, ItemKind::Book, m_items);
    index_items(world.alchemies, ItemKind::Alchemy, m_items);
    index_items(world.ingredients, ItemKind::Ingredient, m_items);
    index_items(world.misc_items, ItemKind::Miscellaneous, m_items);
    index_items(world.keys, ItemKind::Key, m_items);
    index_items(world.apparatuses, ItemKind::Apparatus, m_items);
    index_items(world.repair_items, ItemKind::Repair, m_items);
    index_items(world.lockpicks, ItemKind::Lockpick, m_items);
    index_items(world.probes, ItemKind::Probe, m_items);
}

const ItemDefinition* ItemCatalog::find(std::string_view id) const {
    const auto it = m_items.find(folded(id));
    return it == m_items.end() ? nullptr : &it->second;
}

Inventory build_actor_inventory(const keening::tes3::NPCRecord& actor,
                                const ItemCatalog& catalog,
                                std::vector<std::string>& diagnostics) {
    Inventory inventory;
    diagnostics.clear();
    for (const auto& [item_id, count] : actor.inventory) {
        if (count <= 0) {
            diagnostics.push_back("Ignored non-positive NPCO count for " + item_id);
            continue;
        }
        ItemStack stack;
        stack.item_id = item_id;
        stack.count = count;
        std::string error;
        if (!inventory.add(std::move(stack), catalog, error))
            diagnostics.push_back(std::move(error));
    }
    return inventory;
}

ContainerInventoryTemplate build_container_inventory(
    const keening::tes3::ContainerRecord& container, const ItemCatalog& catalog) {
    ContainerInventoryTemplate result;
    result.organic = container.organic != 0;
    for (const auto& entry : container.items) {
        if (entry.count == 0 || entry.count > static_cast<std::uint32_t>(
                std::numeric_limits<std::int32_t>::max())) {
            result.diagnostics.push_back("Ignored out-of-range NPCO count for " + entry.item_id);
            continue;
        }
        ItemStack stack;
        stack.item_id = entry.item_id;
        stack.count = static_cast<std::int32_t>(entry.count);
        stack.restocking = entry.restocking;
        stack.organic = entry.is_organic;
        std::string error;
        if (!result.inventory.add(std::move(stack), catalog, error))
            result.diagnostics.push_back(std::move(error));
    }
    return result;
}

bool Inventory::add(ItemStack stack, const ItemCatalog& catalog, std::string& error) {
    error.clear();
    if (stack.count <= 0) { error = "Item count must be positive"; return false; }
    const auto* definition = catalog.find(stack.item_id);
    if (!definition) { error = "Unknown TES3 item: " + stack.item_id; return false; }
    if (!std::isfinite(definition->weight) || definition->weight < 0.0f) {
        error = "Invalid item weight: " + stack.item_id;
        return false;
    }
    for (auto& current : m_stacks) {
        if (!same_stack(current, stack)) continue;
        if (stack.count > std::numeric_limits<std::int32_t>::max() - current.count) {
            error = "Item stack count overflow";
            return false;
        }
        current.count += stack.count;
        return true;
    }
    m_stacks.push_back(std::move(stack));
    return true;
}

bool Inventory::remove(std::string_view item_id, std::int32_t count,
                       const ItemCatalog& catalog, std::vector<ItemStack>& removed,
                       std::string& error) {
    error.clear();
    removed.clear();
    if (count <= 0) { error = "Removal count must be positive"; return false; }
    if (!catalog.find(item_id)) { error = "Unknown TES3 item: " + std::string(item_id); return false; }
    std::int64_t available = 0;
    for (const auto& stack : m_stacks)
        if (folded(stack.item_id) == folded(item_id)) available += stack.count;
    if (available < count) { error = "Insufficient item count"; return false; }

    auto candidate = m_stacks;
    auto remaining = count;
    for (auto it = candidate.begin(); it != candidate.end() && remaining > 0;) {
        if (folded(it->item_id) != folded(item_id)) { ++it; continue; }
        const auto taken = std::min(remaining, it->count);
        auto part = *it;
        part.count = taken;
        removed.push_back(std::move(part));
        remaining -= taken;
        it->count -= taken;
        if (it->count == 0) it = candidate.erase(it); else ++it;
    }
    m_stacks.swap(candidate);
    return true;
}

float Inventory::total_weight(const ItemCatalog& catalog) const {
    double total = 0.0;
    for (const auto& stack : m_stacks)
        if (const auto* item = catalog.find(stack.item_id)) total += item->weight * stack.count;
    return static_cast<float>(total);
}

bool Equipment::is_equipped(std::string_view item_id) const {
    const auto key = folded(item_id);
    return std::find(m_item_ids.begin(), m_item_ids.end(), key) != m_item_ids.end();
}

bool Equipment::set_item_equipped(std::string_view item_id, bool equipped,
                                  const Inventory& inventory, const ItemCatalog& catalog,
                                  std::string& error) {
    error.clear();
    const auto key = folded(item_id);
    const auto* definition = catalog.find(key);
    if (key.empty() || definition == nullptr) {
        error = "That item is not present in the loaded Morrowind catalog.";
        return false;
    }

    const auto current = std::find(m_item_ids.begin(), m_item_ids.end(), key);
    if (!equipped) {
        if (current != m_item_ids.end()) m_item_ids.erase(current);
        return true;
    }

    const bool owned = std::any_of(inventory.stacks().begin(), inventory.stacks().end(),
        [&](const ItemStack& stack) {
            return stack.count > 0 && folded(stack.item_id) == key;
        });
    if (!owned) {
        error = "Only items in the player inventory can be equipped.";
        return false;
    }
    const bool wearable = definition->kind == ItemKind::Armor
        || definition->kind == ItemKind::Clothing || definition->kind == ItemKind::Weapon;
    if (!wearable) {
        error = "Only weapons, armor, and clothing can be equipped.";
        return false;
    }
    if (current != m_item_ids.end()) return true;

    if (definition->kind == ItemKind::Armor || definition->kind == ItemKind::Clothing) {
        std::erase_if(m_item_ids, [&](const std::string& current_id) {
            const auto* current_definition = catalog.find(current_id);
            if (current_definition == nullptr
                || (current_definition->kind != ItemKind::Armor
                    && current_definition->kind != ItemKind::Clothing)) return false;
            return std::any_of(definition->equipped_body_parts.begin(),
                definition->equipped_body_parts.end(), [&](const ItemBodyPartModel& slot) {
                    return std::any_of(current_definition->equipped_body_parts.begin(),
                        current_definition->equipped_body_parts.end(),
                        [&](const ItemBodyPartModel& current_slot) {
                            return current_slot.body_part_index == slot.body_part_index;
                        });
                });
        });
    }
    m_item_ids.push_back(key);
    return true;
}

EncumbranceSummary calculate_encumbrance(const Inventory& inventory,
                                          const ItemCatalog& catalog,
                                          std::int32_t strength,
                                          double burden_magnitude,
                                          double feather_magnitude) {
    EncumbranceSummary summary;
    summary.current_weight = inventory.total_weight(catalog);
    const double modified_capacity = static_cast<double>(strength) * 5.0
        + feather_magnitude - burden_magnitude;
    summary.capacity = std::isfinite(modified_capacity)
        ? std::max(0.0, modified_capacity) : 0.0;
    summary.overburdened = summary.current_weight > summary.capacity;
    if (summary.capacity > 0.0) {
        summary.capacity_fraction = summary.current_weight / summary.capacity;
    } else if (summary.current_weight > 0.0) {
        summary.capacity_fraction = std::numeric_limits<double>::infinity();
    }
    return summary;
}

bool transfer_items(Inventory& source, Inventory& destination, std::string_view item_id,
                    std::int32_t count, const ItemCatalog& catalog,
                    float destination_capacity, std::string& error) {
    error.clear();
    if (&source == &destination) { error = "Source and destination are the same"; return false; }
    if ((!std::isfinite(destination_capacity) && destination_capacity != INFINITY)
        || destination_capacity < 0.0f) {
        error = "Invalid destination capacity";
        return false;
    }
    auto from = source;
    auto to = destination;
    std::vector<ItemStack> moved;
    if (!from.remove(item_id, count, catalog, moved, error)) return false;
    for (auto& stack : moved) if (!to.add(std::move(stack), catalog, error)) return false;
    if (to.total_weight(catalog) > destination_capacity + 0.0001f) {
        error = "Destination capacity exceeded";
        return false;
    }
    source.m_stacks.swap(from.m_stacks);
    destination.m_stacks.swap(to.m_stacks);
    return true;
}

} // namespace wraithguard::tes3
