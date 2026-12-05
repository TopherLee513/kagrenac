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

std::string folded(std::string_view value) {
    std::string result(value);
    for (char& c : result) {
        if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    }
    return result;
}

template <typename Record>
void index_records(const std::vector<Record>& records,
                   std::unordered_map<std::string, const Record*>& index) {
    index.clear();
    for (const auto& record : records) {
        if (!record.editor_id.empty()) index[folded(record.editor_id)] = &record;
    }
}

template <typename Record>
const Record* find_indexed(const std::unordered_map<std::string, const Record*>& index,
                           std::string_view id) {
    const auto found = index.find(folded(id));
    return found == index.end() ? nullptr : found->second;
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

void CharacterCatalog::rebuild(const keening::tes3::WorldData& world) {
    index_records(world.npcs, m_npcs);
    index_records(world.races, m_races);
    index_records(world.classes, m_classes);
    index_records(world.factions, m_factions);
    index_records(world.birthsigns, m_birthsigns);
    m_skills.clear();
    for (const auto& skill : world.skills) m_skills[skill.index] = &skill;
}

const keening::tes3::NPCRecord* CharacterCatalog::find_npc(std::string_view id) const {
    return find_indexed(m_npcs, id);
}

const keening::tes3::RaceRecord* CharacterCatalog::find_race(std::string_view id) const {
    return find_indexed(m_races, id);
}

const keening::tes3::ClassRecord* CharacterCatalog::find_class(std::string_view id) const {
    return find_indexed(m_classes, id);
}

const keening::tes3::FactionRecord* CharacterCatalog::find_faction(std::string_view id) const {
    return find_indexed(m_factions, id);
}

const keening::tes3::BirthsignRecord* CharacterCatalog::find_birthsign(std::string_view id) const {
    return find_indexed(m_birthsigns, id);
}

const keening::tes3::SkillRecord* CharacterCatalog::find_skill(std::int32_t index) const {
    const auto found = m_skills.find(index);
    return found == m_skills.end() ? nullptr : found->second;
}

std::optional<ActorDefinition> CharacterCatalog::npc_definition(std::string_view id) const {
    const auto* npc = find_npc(id);
    if (!npc) return std::nullopt;
    auto result = actor_definition(*npc);
    if (const auto* race = find_race(npc->race_id)) result.race_name = race->display_name;
    if (const auto* class_record = find_class(npc->class_id))
        result.class_name = class_record->display_name;
    if (const auto* faction = find_faction(npc->faction_id))
        result.faction_name = faction->display_name;
    return result;
}

} // namespace wraithguard::tes3
