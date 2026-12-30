#pragma once

#include <keening/tes3/world_data.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace wraithguard::tes3 {

struct ActorDefinition;

struct ItemBodyPartModel {
    std::uint32_t body_part_index = 0;
    std::string male_model;
    std::string female_model;
};

enum class ItemKind : std::uint8_t {
    Weapon, Armor, Clothing, Book, Alchemy, Ingredient, Miscellaneous,
    Key, Apparatus, Repair, Lockpick, Probe
};

struct ItemDefinition {
    std::string id;
    std::string name;
    ItemKind kind = ItemKind::Miscellaneous;
    std::string model_path;
    std::string icon_path;
    std::vector<ItemBodyPartModel> equipped_body_parts;
    std::string enchantment_id;
    std::string script_id;
    float weight = 0.0f;
    float value = 0.0f;
    std::int32_t condition_capacity = 0;
    float weapon_speed = 0.0f;
    float weapon_reach = 0.0f;
    std::int32_t weapon_type = -1;
    std::int32_t chop_min = 0;
    std::int32_t chop_max = 0;
    std::int32_t slash_min = 0;
    std::int32_t slash_max = 0;
    std::int32_t thrust_min = 0;
    std::int32_t thrust_max = 0;
    std::int32_t armor_rating = 0;
    std::int32_t armor_type = -1;
    std::int32_t enchantment_capacity = 0;
};

struct ItemStack {
    std::string item_id;
    std::int32_t count = 1;
    std::optional<std::int32_t> condition;
    std::optional<std::int32_t> enchantment_charge;
    std::string owner_id;
    bool restocking = false;
    bool organic = false;
};

class ItemCatalog {
public:
    void rebuild(const keening::tes3::WorldData& world);
    const ItemDefinition* find(std::string_view id) const;
    std::size_t size() const noexcept { return m_items.size(); }
private:
    std::unordered_map<std::string, ItemDefinition> m_items;
};

class Inventory {
public:
    const std::vector<ItemStack>& stacks() const noexcept { return m_stacks; }
    bool empty() const noexcept { return m_stacks.empty(); }
    bool add(ItemStack stack, const ItemCatalog& catalog, std::string& error);
    bool remove(std::string_view item_id, std::int32_t count, const ItemCatalog& catalog,
                std::vector<ItemStack>& removed, std::string& error);
    float total_weight(const ItemCatalog& catalog) const;
private:
    friend bool transfer_items(Inventory&, Inventory&, std::string_view, std::int32_t,
                               const ItemCatalog&, float, std::string&);
    std::vector<ItemStack> m_stacks;
};

/** Player equipment state with TES3 item-type and body-slot conflict rules. */
class Equipment {
public:
    [[nodiscard]] const std::vector<std::string>& item_ids() const noexcept { return m_item_ids; }
    [[nodiscard]] bool is_equipped(std::string_view item_id) const;
    void clear() noexcept { m_item_ids.clear(); }
    bool set_item_equipped(std::string_view item_id, bool equipped,
                           const Inventory& inventory, const ItemCatalog& catalog,
                           std::string& error);
private:
    std::vector<std::string> m_item_ids;
};

/** Deterministic, record-derived initial choices for an NPC loadout. */
struct NpcLoadoutPlan {
    std::vector<std::string> equipped_item_ids;
    std::vector<std::string> affordable_spell_ids;
    std::vector<std::string> reasons;
    std::vector<std::string> diagnostics;
};

/**
 * Rank an NPC's carried equipment using class major/minor skills, item
 * condition, protection/damage, available ammunition and enchantment charge.
 * Spells are retained as affordable candidates based on current magicka.
 */
[[nodiscard]] NpcLoadoutPlan plan_npc_loadout(
    const ActorDefinition& actor, const keening::tes3::ClassRecord* class_record,
    const keening::tes3::RaceRecord* race_record,
    const Inventory& inventory, const ItemCatalog& catalog,
    const std::vector<keening::tes3::SpellRecord>& spells);

/** Parsed TES3 container contents plus container-level organic behavior. */
struct ContainerInventoryTemplate {
    Inventory inventory;
    bool organic = false;
    std::vector<std::string> diagnostics;
};

/** Materialize NPC/creature NPCO template entries as validated runtime stacks. */
[[nodiscard]] Inventory build_actor_inventory(
    const keening::tes3::NPCRecord& actor, const ItemCatalog& catalog,
    std::vector<std::string>& diagnostics);

/** Materialize CNDT/NPCO container data while retaining restock and organic flags. */
[[nodiscard]] ContainerInventoryTemplate build_container_inventory(
    const keening::tes3::ContainerRecord& container, const ItemCatalog& catalog);

/** Current Morrowind carry load relative to Strength and active Burden/Feather effects. */
struct EncumbranceSummary {
    double current_weight = 0.0;
    double capacity = 0.0;
    double capacity_fraction = 0.0;
    bool overburdened = false;
};

/** Morrowind's base capacity is Strength * 5; active Feather raises it and Burden lowers it. */
[[nodiscard]] EncumbranceSummary calculate_encumbrance(
    const Inventory& inventory, const ItemCatalog& catalog, std::int32_t strength,
    double burden_magnitude = 0.0, double feather_magnitude = 0.0);

/** Transfer requested units atomically, rejecting invalid counts or over-capacity results. */
bool transfer_items(Inventory& source, Inventory& destination, std::string_view item_id,
                    std::int32_t count, const ItemCatalog& catalog,
                    float destination_capacity, std::string& error);

} // namespace wraithguard::tes3
