#include <wraithguard/core/tes3_actor.hpp>

namespace wraithguard::tes3 {

namespace {

template <typename Enum, std::size_t Size>
std::int32_t value_at(const std::array<std::int32_t, Size>& values, Enum key) noexcept {
    const auto index = static_cast<std::size_t>(key);
    return index < Size ? values[index] : 0;
}

template <typename Enum, std::size_t Size>
void set_value(std::array<std::int32_t, Size>& values, Enum key, std::int32_t value) noexcept {
    const auto index = static_cast<std::size_t>(key);
    if (index < Size) values[index] = value;
}

} // namespace

std::int32_t AttributeValues::get(Attribute attribute) const noexcept {
    return value_at(values, attribute);
}

void AttributeValues::set(Attribute attribute, std::int32_t value) noexcept {
    set_value(values, attribute, value);
}

std::int32_t SkillValues::get(Skill skill) const noexcept {
    return value_at(values, skill);
}

void SkillValues::set(Skill skill, std::int32_t value) noexcept {
    set_value(values, skill, value);
}

ActorState ActorState::instantiate(const ActorDefinition& definition) {
    ActorState state;
    state.attributes = definition.attributes;
    state.skills = definition.skills;
    state.current_health = definition.health;
    state.current_magicka = definition.magicka;
    state.current_fatigue = definition.fatigue;
    return state;
}

ActorDefinition actor_definition(const keening::tes3::NPCRecord& npc) {
    ActorDefinition result;
    result.id = npc.editor_id;
    result.name = npc.display_name;
    result.model_path = npc.model_path;
    result.race_id = npc.race_id;
    result.class_id = npc.class_id;
    result.faction_id = npc.faction_id;
    result.level = npc.attributes.level;
    result.attributes.values = {
        npc.attributes.strength,
        npc.attributes.intelligence,
        npc.attributes.willpower,
        npc.attributes.agility,
        npc.attributes.speed,
        npc.attributes.endurance,
        npc.attributes.personality,
        npc.attributes.luck,
    };
    result.skills.values = npc.skills;
    result.health = npc.attributes.health;
    result.magicka = npc.attributes.magicka;
    result.fatigue = npc.attributes.fatigue;
    return result;
}

} // namespace wraithguard::tes3
