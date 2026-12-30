#include <wraithguard/core/tes3_inventory.hpp>
#include <wraithguard/core/tes3_actor.hpp>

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

std::int32_t weapon_skill_index(std::int32_t weapon_type) {
    switch (weapon_type) {
        case 0: return static_cast<std::int32_t>(Skill::ShortBlade);
        case 1: case 2: return static_cast<std::int32_t>(Skill::LongBlade);
        case 3: case 4: case 5: return static_cast<std::int32_t>(Skill::BluntWeapon);
        case 6: return static_cast<std::int32_t>(Skill::Spear);
        case 7: case 8: return static_cast<std::int32_t>(Skill::Axe);
        case 9: case 10: case 11: return static_cast<std::int32_t>(Skill::Marksman);
        default: return -1;
    }
}

std::int32_t armor_skill_index(std::int32_t armor_type) {
    switch (armor_type) {
        case 0: return static_cast<std::int32_t>(Skill::LightArmor);
        case 1: return static_cast<std::int32_t>(Skill::MediumArmor);
        case 2: return static_cast<std::int32_t>(Skill::HeavyArmor);
        default: return static_cast<std::int32_t>(Skill::Unarmored);
    }
}

bool class_prefers(const keening::tes3::ClassRecord* class_record, std::int32_t skill) {
    if (!class_record || skill < 0) return false;
    const auto id = static_cast<std::uint32_t>(skill);
    return std::find(class_record->major_skills.begin(), class_record->major_skills.end(), id)
            != class_record->major_skills.end()
        || std::find(class_record->minor_skills.begin(), class_record->minor_skills.end(), id)
            != class_record->minor_skills.end();
}

std::int32_t race_skill_bonus(const keening::tes3::RaceRecord* race_record,
                              std::int32_t skill) {
    if (!race_record || skill < 0) return 0;
    const auto found = race_record->skill_bonuses.find(static_cast<std::uint32_t>(skill));
    return found == race_record->skill_bonuses.end() ? 0 : found->second;
}

std::int32_t available_count(const Inventory& inventory, const ItemCatalog& catalog,
                             std::int32_t weapon_type) {
    std::int64_t count = 0;
    for (const auto& stack : inventory.stacks()) {
        const auto* item = catalog.find(stack.item_id);
        if (item && item->kind == ItemKind::Weapon && item->weapon_type == weapon_type)
            count += std::max(0, stack.count);
    }
    return static_cast<std::int32_t>(std::min<std::int64_t>(count,
        std::numeric_limits<std::int32_t>::max()));
}

double condition_fraction(const ItemStack& stack, const ItemDefinition& item) {
    if (!stack.condition || item.condition_capacity <= 0) return 1.0;
    return std::clamp(static_cast<double>(*stack.condition) / item.condition_capacity, 0.0, 1.0);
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

NpcLoadoutPlan plan_npc_loadout(
    const ActorDefinition& actor, const keening::tes3::ClassRecord* class_record,
    const keening::tes3::RaceRecord* race_record,
    const Inventory& inventory, const ItemCatalog& catalog,
    const std::vector<keening::tes3::SpellRecord>& spells) {
    struct Candidate {
        const ItemStack* stack = nullptr;
        const ItemDefinition* item = nullptr;
        double score = 0.0;
        std::int32_t skill = -1;
    };

    NpcLoadoutPlan result;
    std::vector<Candidate> wearables;
    std::vector<Candidate> weapons;
    for (const auto& stack : inventory.stacks()) {
        const auto* item = catalog.find(stack.item_id);
        if (!item || stack.count <= 0) continue;
        if (item->kind == ItemKind::Armor || item->kind == ItemKind::Clothing) {
            if (item->equipped_body_parts.empty()) continue;
            const auto skill = item->kind == ItemKind::Armor
                ? armor_skill_index(item->armor_type) : -1;
            const auto skill_value = skill >= 0
                ? actor.skills.values.at(static_cast<std::size_t>(skill))
                    + race_skill_bonus(race_record, skill) : 0;
            const double protection = item->kind == ItemKind::Armor
                ? std::max(0, item->armor_rating) * (0.25 + std::clamp(skill_value, 0, 100) / 100.0)
                : 0.0;
            const double preference = class_prefers(class_record, skill) ? 12.0 : 0.0;
            const double score = protection + preference
                + condition_fraction(stack, *item) * 8.0
                - std::max(0.0f, item->weight) * 0.05;
            wearables.push_back({&stack, item, score, skill});
        } else if (item->kind == ItemKind::Weapon && item->weapon_type >= 0
                   && item->weapon_type < 12) {
            std::int32_t ammo_type = -1;
            if (item->weapon_type == 9) ammo_type = 12;
            if (item->weapon_type == 10) ammo_type = 13;
            if (ammo_type >= 0 && available_count(inventory, catalog, ammo_type) <= 0) {
                result.diagnostics.push_back(item->id + " not selected: matching ammunition is absent");
                continue;
            }
            const auto skill = weapon_skill_index(item->weapon_type);
            const auto skill_value = skill >= 0
                ? actor.skills.values.at(static_cast<std::size_t>(skill))
                    + race_skill_bonus(race_record, skill) : 0;
            const double damage = (item->chop_min + item->chop_max
                + item->slash_min + item->slash_max
                + item->thrust_min + item->thrust_max) / 6.0;
            const double preference = class_prefers(class_record, skill) ? 16.0 : 0.0;
            const auto ammo_count = ammo_type >= 0
                ? available_count(inventory, catalog, ammo_type) : 0;
            const double ammo_reserve = ammo_type >= 0
                ? std::min(12, ammo_count) * 0.5 : 0.0;
            double enchantment_bonus = 0.0;
            if (!item->enchantment_id.empty() && stack.enchantment_charge) {
                enchantment_bonus = *stack.enchantment_charge > 0
                    ? std::min(8.0, *stack.enchantment_charge / 10.0) : -8.0;
            }
            const double score = damage + std::clamp(skill_value, 0, 100) * 0.2
                + preference + condition_fraction(stack, *item) * 10.0
                + ammo_reserve + enchantment_bonus - std::max(0.0f, item->weight) * 0.03;
            weapons.push_back({&stack, item, score, skill});
        }
    }

    // Equip low scoring wearables first; slot conflicts then leave the strongest
    // compatible choice in each body slot. Stable ID ordering makes ties repeatable.
    std::stable_sort(wearables.begin(), wearables.end(), [](const Candidate& a, const Candidate& b) {
        if (a.score != b.score) return a.score < b.score;
        return a.item->id < b.item->id;
    });
    Equipment equipment;
    std::string error;
    for (const auto& candidate : wearables) {
        if (!equipment.set_item_equipped(candidate.item->id, true, inventory, catalog, error)) {
            result.diagnostics.push_back(candidate.item->id + " not equipped: " + error);
            continue;
        }
    }
    std::stable_sort(weapons.begin(), weapons.end(), [](const Candidate& a, const Candidate& b) {
        if (a.score != b.score) return a.score > b.score;
        return a.item->id < b.item->id;
    });
    if (!weapons.empty()) {
        const auto& candidate = weapons.front();
        if (equipment.set_item_equipped(candidate.item->id, true, inventory, catalog, error)) {
            result.reasons.push_back(candidate.item->id + " selected as preferred weapon (score "
                + std::to_string(candidate.score) + ")");
        } else {
            result.diagnostics.push_back(candidate.item->id + " not equipped: " + error);
        }
    }
    result.equipped_item_ids = equipment.item_ids();
    for (const auto& id : result.equipped_item_ids) {
        const auto found = std::find_if(wearables.begin(), wearables.end(), [&](const Candidate& candidate) {
            return candidate.item->id == id;
        });
        if (found != wearables.end())
            result.reasons.push_back(id + " selected for protection, skill preference and condition (score "
                + std::to_string(found->score) + ")");
    }
    if (weapons.empty()) result.diagnostics.push_back("No usable weapon is present in NPC inventory");

    std::vector<const keening::tes3::SpellRecord*> affordable;
    for (const auto& spell_id : actor.spells) {
        const auto found = std::find_if(spells.begin(), spells.end(), [&](const auto& spell) {
            return folded(spell.editor_id) == folded(spell_id);
        });
        if (found == spells.end()) {
            result.diagnostics.push_back("Unknown NPC spell: " + spell_id);
        } else if (found->cost >= 0 && found->cost <= actor.magicka) {
            affordable.push_back(&*found);
        } else {
            result.diagnostics.push_back(spell_id + " unavailable at current magicka");
        }
    }
    std::stable_sort(affordable.begin(), affordable.end(), [](const auto* a, const auto* b) {
        if (a->cost != b->cost) return a->cost > b->cost;
        return a->editor_id < b->editor_id;
    });
    for (const auto* spell : affordable) result.affordable_spell_ids.push_back(spell->editor_id);
    return result;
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
