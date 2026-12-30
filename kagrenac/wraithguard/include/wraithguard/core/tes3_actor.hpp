#pragma once

#include <keening/tes3/records.hpp>
#include <keening/tes3/world_data.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <unordered_map>
#include <vector>

namespace wraithguard::tes3 {

class ItemCatalog;

/** TES3's eight attributes in the order used by NPC records and gameplay. */
enum class Attribute : std::size_t {
    Strength, Intelligence, Willpower, Agility, Speed, Endurance, Personality, Luck, Count
};

/** TES3's 27 skills in the order used by NPC NPDT skill bytes. */
enum class Skill : std::size_t {
    Block, Armorer, MediumArmor, HeavyArmor, BluntWeapon, LongBlade, Axe, Spear, Athletics,
    Enchant, Destruction, Alteration, Illusion, Conjuration, Mysticism, Restoration, Alchemy,
    Unarmored, Security, Sneak, Acrobatics, LightArmor, ShortBlade, Marksman, Mercantile,
    Speechcraft, HandToHand, Count
};

struct AttributeValues {
    std::array<std::int32_t, static_cast<std::size_t>(Attribute::Count)> values{};

    std::int32_t get(Attribute attribute) const noexcept;
    void set(Attribute attribute, std::int32_t value) noexcept;
};

struct SkillValues {
    std::array<std::int32_t, static_cast<std::size_t>(Skill::Count)> values{};

    std::int32_t get(Skill skill) const noexcept;
    void set(Skill skill, std::int32_t value) noexcept;
};

/** Immutable record-derived values shared by actor instances. */
struct ActorDefinition {
    std::string id;
    std::string name;
    std::string model_path;
    std::string race_id;
    std::string race_name;
    std::string class_id;
    std::string class_name;
    std::string faction_id;
    std::string faction_name;
    bool female = false;
    std::int32_t level = 1;
    AttributeValues attributes;
    SkillValues skills;
    std::int32_t health = 100;
    std::int32_t magicka = 100;
    std::int32_t fatigue = 100;
    std::int32_t disposition = 0;
    std::int32_t gold = 0;
    std::string script_id;
    std::string death_item;
    std::vector<std::pair<std::string, std::int32_t>> inventory;
    std::vector<std::string> spells;
    std::uint32_t ai_services = 0;
    std::uint16_t ai_hello = 0;
    std::uint8_t ai_fight = 30;
    std::uint8_t ai_flee = 30;
    std::uint8_t ai_alarm = 0;
    std::vector<keening::tes3::AIPackage> ai_packages;
};

/** A race- and gender-selected TES3 skin mesh used to assemble a basic NPC. */
struct ActorBodyPart {
    std::uint8_t part = 0;
    std::string record_id;
    std::string model_path;
    std::string attachment_bone;
};

/**
 * Chargen selections resolved against the effective race, class, and birthsign.
 * Attributes and skill bonuses are the race's gender-specific bases. Birthsign
 * ability effects are not applied here; the profile keeps their record ids.
 */
struct PlayerProfile {
    std::string race_id;
    std::string race_name;
    std::string class_id;
    std::string class_name;
    std::string birthsign_id;
    std::string birthsign_name;
    bool female = false;
    AttributeValues attributes;
    SkillValues skill_bonuses;
    float height = 0.0f;
    float weight = 0.0f;
    std::vector<std::string> birthsign_powers;
    std::vector<std::string> birthsign_spells;
};

/** Per-instance state; mutable current values are deliberately separate from Keening records. */
struct ActorState {
    AttributeValues attributes;
    SkillValues skills;
    std::int32_t current_health = 0;
    std::int32_t current_magicka = 0;
    std::int32_t current_fatigue = 0;

    static ActorState instantiate(const ActorDefinition& definition);
};

/** Convert parsed NPC data into an engine-neutral definition for runtime systems. */
ActorDefinition actor_definition(const keening::tes3::NPCRecord& npc);

/**
 * Effective record lookup for character-facing data. The catalog borrows its
 * records; rebuild it after mutating WorldData and do not outlive that data.
 */
class CharacterCatalog {
public:
    void rebuild(const keening::tes3::WorldData& world);

    const keening::tes3::NPCRecord* find_npc(std::string_view id) const;
    const keening::tes3::RaceRecord* find_race(std::string_view id) const;
    const keening::tes3::ClassRecord* find_class(std::string_view id) const;
    const keening::tes3::FactionRecord* find_faction(std::string_view id) const;
    const keening::tes3::BirthsignRecord* find_birthsign(std::string_view id) const;
    const keening::tes3::SkillRecord* find_skill(std::int32_t index) const;
    std::optional<ActorDefinition> npc_definition(std::string_view id) const;
    std::vector<ActorBodyPart> npc_body_parts(std::string_view id,
                                             const ItemCatalog* items = nullptr,
                                             const std::vector<std::string>* equipped_item_ids = nullptr) const;
    std::vector<ActorBodyPart> player_body_parts(std::string_view race_id, bool female) const;
    std::optional<PlayerProfile> player_profile(std::string_view race_id,
                                                std::string_view class_id,
                                                std::string_view birthsign_id,
                                                bool female) const;

private:
    template <typename Record>
    using IdIndex = std::unordered_map<std::string, const Record*>;

    IdIndex<keening::tes3::NPCRecord> m_npcs;
    IdIndex<keening::tes3::RaceRecord> m_races;
    IdIndex<keening::tes3::ClassRecord> m_classes;
    IdIndex<keening::tes3::FactionRecord> m_factions;
    IdIndex<keening::tes3::BirthsignRecord> m_birthsigns;
    std::vector<const keening::tes3::BodyPartRecord*> m_body_parts;
    std::unordered_map<std::string, const keening::tes3::BodyPartRecord*> m_body_parts_by_id;
    using BodyPartsBySlot = std::map<std::uint8_t, ActorBodyPart>;
    std::unordered_map<std::string, BodyPartsBySlot> m_male_body_parts_by_race;
    std::unordered_map<std::string, BodyPartsBySlot> m_female_body_parts_by_race;
    std::unordered_map<std::int32_t, const keening::tes3::SkillRecord*> m_skills;
};

} // namespace wraithguard::tes3
