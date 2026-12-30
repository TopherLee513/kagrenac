#include <wraithguard/core/tes3_actor.hpp>
#include <wraithguard/core/tes3_inventory.hpp>

#include <limits>
#include <map>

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

std::string compact(std::string_view value) {
    std::string result;
    result.reserve(value.size());
    for (unsigned char c : value) {
        if (c >= 'A' && c <= 'Z') c = static_cast<unsigned char>(c + ('a' - 'A'));
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) result.push_back(static_cast<char>(c));
    }
    return result;
}

bool has_gender_token(std::string_view id, bool female) {
    const auto value = folded(id);
    const std::string token = female ? "_f_" : "_m_";
    return value.find(token) != std::string::npos;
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
    result.female = npc.female;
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
    result.disposition = npc.attributes.disposition;
    result.gold = npc.attributes.gold;
    result.script_id = npc.script_id;
    result.death_item = npc.death_item;
    result.inventory = npc.inventory;
    result.spells = npc.spells;
    result.ai_services = npc.ai_services;
    result.ai_hello = npc.ai_hello;
    result.ai_fight = npc.ai_fight;
    result.ai_flee = npc.ai_flee;
    result.ai_alarm = npc.ai_alarm;
    result.ai_packages = npc.ai_packages;
    return result;
}

void CharacterCatalog::rebuild(const keening::tes3::WorldData& world) {
    index_records(world.npcs, m_npcs);
    index_records(world.races, m_races);
    index_records(world.classes, m_classes);
    index_records(world.factions, m_factions);
    index_records(world.birthsigns, m_birthsigns);
    m_body_parts.clear();
    m_body_parts_by_id.clear();
    m_male_body_parts_by_race.clear();
    m_female_body_parts_by_race.clear();
    m_body_parts.reserve(world.body_parts.size());
    m_body_parts_by_id.reserve(world.body_parts.size());
    m_male_body_parts_by_race.reserve(world.races.size() * 2);
    m_female_body_parts_by_race.reserve(world.races.size() * 2);
    for (const auto& body_part : world.body_parts) {
        m_body_parts.push_back(&body_part);
        if (!body_part.editor_id.empty())
            m_body_parts_by_id[folded(body_part.editor_id)] = &body_part;
    }

    // Body-part selection is queried once for every placed NPC. Precompute
    // each race/gender's latest BODY record per slot so load-order resolution
    // does not rescan every BODY record for every actor.
    for (const auto& race : world.races) {
        const std::string race_id = compact(race.editor_id);
        const std::string race_name = compact(race.display_name);
        if (race_id.empty() && race_name.empty()) continue;
        auto& male = m_male_body_parts_by_race[race_id];
        auto& female = m_female_body_parts_by_race[race_id];
        auto& male_by_name = m_male_body_parts_by_race[race_name];
        auto& female_by_name = m_female_body_parts_by_race[race_name];
        for (const auto* body : m_body_parts) {
            if (!body || body->part_type != 0 || body->vampire != 0 || body->model_path.empty()) continue;
            const std::string part_race = compact(body->race_name);
            const std::string part_id = compact(body->editor_id);
            if (!((!part_race.empty() && (part_race == race_id || part_race == race_name))
                || (!race_id.empty() && part_id.find(race_id) != std::string::npos))) continue;
            const ActorBodyPart selected{body->part, body->editor_id, body->model_path};
            if (has_gender_token(body->editor_id, false)) {
                male[body->part] = selected;
                male_by_name[body->part] = selected;
            }
            if (has_gender_token(body->editor_id, true)) {
                female[body->part] = selected;
                female_by_name[body->part] = selected;
            }
        }
    }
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

std::vector<ActorBodyPart> CharacterCatalog::npc_body_parts(std::string_view id,
                                                            const ItemCatalog* items,
                                                            const std::vector<std::string>* equipped_item_ids) const {
    const auto* npc = find_npc(id);
    if (!npc) return {};

    std::map<std::uint8_t, ActorBodyPart> selected;
    for (auto& part : player_body_parts(npc->race_id, npc->female))
        selected[part.part] = std::move(part);

    const auto apply_body_record = [&](std::string_view body_id) {
        const auto found = m_body_parts_by_id.find(folded(body_id));
        if (found == m_body_parts_by_id.end()) return;
        const auto* body = found->second;
        if (body->part_type != 0 || body->vampire != 0 || body->model_path.empty()) return;
        selected[body->part] = {body->part, body->editor_id, body->model_path};
    };

    // NPC_ BNAM and KNAM point at the specific head and hair BODY records.
    // These must win over the race's generic head/hair meshes.
    apply_body_record(npc->head_id);
    apply_body_record(npc->hair_id);

    // NPC_ inventory lists possessions and does not identify worn items.
    // Never draw every carried armor/clothing mesh as if it were equipped.
    // Runtime composition may supply a resolved equipment list once the game
    // session has established which items are worn.
    if (items && equipped_item_ids) {
        const auto apply_item = [&](std::string_view item_id) {
            const auto* item = items->find(item_id);
            if (!item || (item->kind != ItemKind::Armor && item->kind != ItemKind::Clothing))
                return;
            for (const auto& body_part : item->equipped_body_parts) {
                if (body_part.body_part_index > std::numeric_limits<std::uint8_t>::max()) continue;
                const std::string& model = npc->female
                    ? body_part.female_model : body_part.male_model;
                if (model.empty()) continue;
                const auto slot = static_cast<std::uint8_t>(body_part.body_part_index);
                selected[slot] = {slot, item->id + "_slot_" + std::to_string(slot), model};
            }
        };
        for (const auto& item_id : *equipped_item_ids) apply_item(item_id);
    }

    std::vector<ActorBodyPart> result;
    std::map<std::string, bool> emitted_models;
    result.reserve(selected.size());
    for (auto& [slot, part] : selected) {
        (void)slot;
        // Total-conversion body replacers such as Better Bodies assign the
        // same complete, rigged skin NIF to every BODY slot. Keep one copy of
        // that asset; instancing it once per slot produces a stack of
        // coincident full-body meshes. Vanilla part NIFs remain distinct.
        std::string model_key = folded(part.model_path);
        for (char& c : model_key) if (c == '\\') c = '/';
        if (!emitted_models.emplace(std::move(model_key), true).second) continue;
        result.push_back(std::move(part));
    }
    return result;
}

std::vector<ActorBodyPart> CharacterCatalog::player_body_parts(std::string_view race_id_value,
                                                               bool female) const {
    const auto* race = find_race(race_id_value);
    const std::string race_id = compact(race_id_value);
    const std::string race_name = race ? compact(race->display_name) : std::string{};
    if (race_id.empty() && race_name.empty()) return {};

    std::map<std::uint8_t, ActorBodyPart> selected;
    if (race) {
        const auto& index = female ? m_female_body_parts_by_race : m_male_body_parts_by_race;
        const auto found = index.find(race_id);
        if (found != index.end()) selected = found->second;
    } else {
        // Preserve the previous fallback for callers that provide a race token
        // not represented by an effective RACE record.
        for (const auto* body : m_body_parts) {
            if (!body || body->part_type != 0 || body->vampire != 0 || body->model_path.empty()) continue;
            if (!has_gender_token(body->editor_id, female)) continue;

            const std::string part_race = compact(body->race_name);
            const std::string part_id = compact(body->editor_id);
            const bool race_matches = (!part_race.empty() && (part_race == race_id || part_race == race_name))
                || (!race_id.empty() && part_id.find(race_id) != std::string::npos);
            if (!race_matches) continue;
            selected[body->part] = {body->part, body->editor_id, body->model_path};
        }
    }

    std::vector<ActorBodyPart> result;
    std::map<std::string, bool> emitted_models;
    result.reserve(selected.size());
    for (auto& [part, body] : selected) {
        (void)part;
        std::string model_key = folded(body.model_path);
        for (char& c : model_key) if (c == '\\') c = '/';
        if (!emitted_models.emplace(std::move(model_key), true).second) continue;
        result.push_back(std::move(body));
    }
    return result;
}

std::optional<PlayerProfile> CharacterCatalog::player_profile(std::string_view race_id,
                                                              std::string_view class_id,
                                                              std::string_view birthsign_id,
                                                              bool female) const {
    const auto* race = find_race(race_id);
    const auto* class_record = find_class(class_id);
    const auto* birthsign = find_birthsign(birthsign_id);
    if (!race || !class_record || !birthsign) return std::nullopt;

    PlayerProfile result;
    result.race_id = race->editor_id;
    result.race_name = race->display_name;
    result.class_id = class_record->editor_id;
    result.class_name = class_record->display_name;
    result.birthsign_id = birthsign->editor_id;
    result.birthsign_name = birthsign->display_name;
    result.female = female;
    const auto& attributes = female ? race->gender_attributes.female : race->gender_attributes.male;
    for (std::size_t index = 0; index < attributes.size(); ++index)
        result.attributes.set(static_cast<Attribute>(index), attributes[index]);
    for (const auto& [skill, bonus] : race->skill_bonuses) {
        if (skill < static_cast<std::uint32_t>(Skill::Count))
            result.skill_bonuses.set(static_cast<Skill>(skill), bonus);
    }
    const std::size_t gender = female ? 1u : 0u;
    result.height = race->heights[gender];
    result.weight = race->weights[gender];
    result.birthsign_powers = birthsign->powers;
    result.birthsign_spells = birthsign->spells;
    return result;
}

} // namespace wraithguard::tes3
