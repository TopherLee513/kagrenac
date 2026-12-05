#pragma once

#include <keening/tes3/records.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace wraithguard::tes3 {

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
    std::string class_id;
    std::string faction_id;
    std::int32_t level = 1;
    AttributeValues attributes;
    SkillValues skills;
    std::int32_t health = 100;
    std::int32_t magicka = 100;
    std::int32_t fatigue = 100;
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

} // namespace wraithguard::tes3
