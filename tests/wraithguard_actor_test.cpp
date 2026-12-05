#include <wraithguard/core/tes3_actor.hpp>

#include <array>
#include <cstdint>

int main() {
    using namespace wraithguard::tes3;

    keening::tes3::NPCRecord npc;
    npc.editor_id = "fixture_npc";
    npc.display_name = "Fixture NPC";
    npc.model_path = "meshes\\actors\\fixture.nif";
    npc.race_id = "dark_elf";
    npc.class_id = "warrior";
    npc.faction_id = "fighters_guild";
    npc.attributes.level = 12;
    npc.attributes.health = 83;
    npc.attributes.magicka = 47;
    npc.attributes.fatigue = 106;
    npc.attributes.strength = 71;
    npc.attributes.intelligence = 62;
    npc.attributes.willpower = 59;
    npc.attributes.agility = 68;
    npc.attributes.speed = 54;
    npc.attributes.endurance = 73;
    npc.attributes.personality = 43;
    npc.attributes.luck = 39;
    for (std::size_t i = 0; i < npc.skills.size(); ++i)
        npc.skills[i] = static_cast<std::int32_t>(i * 3);

    const auto definition = actor_definition(npc);
    if (definition.id != "fixture_npc" || definition.name != "Fixture NPC"
        || definition.model_path != "meshes\\actors\\fixture.nif"
        || definition.race_id != "dark_elf" || definition.class_id != "warrior"
        || definition.faction_id != "fighters_guild" || definition.level != 12
        || definition.health != 83 || definition.magicka != 47 || definition.fatigue != 106)
        return 1;

    constexpr std::array<std::int32_t, 8> expected_attributes{71, 62, 59, 68, 54, 73, 43, 39};
    if (definition.attributes.values != expected_attributes
        || definition.attributes.get(Attribute::Endurance) != 73
        || definition.skills.get(Skill::Marksman) != 69
        || definition.skills.get(Skill::HandToHand) != 78)
        return 2;

    auto state = ActorState::instantiate(definition);
    if (state.current_health != 83 || state.current_magicka != 47 || state.current_fatigue != 106
        || state.attributes.get(Attribute::Strength) != 71
        || state.skills.get(Skill::LongBlade) != 15)
        return 3;

    state.attributes.set(Attribute::Strength, 74);
    state.skills.set(Skill::LongBlade, 22);
    state.current_health = 41;
    if (state.attributes.get(Attribute::Strength) != 74
        || state.skills.get(Skill::LongBlade) != 22 || state.current_health != 41
        || definition.attributes.get(Attribute::Strength) != 71
        || definition.skills.get(Skill::LongBlade) != 15 || definition.health != 83)
        return 4;

    keening::tes3::WorldData world;
    world.npcs.push_back(npc);
    auto& base_race = world.races.emplace_back();
    base_race.editor_id = "dark_elf";
    base_race.display_name = "Dark Elf (old)";
    auto& override_race = world.races.emplace_back();
    override_race.editor_id = "DARK_ELF";
    override_race.display_name = "Dark Elf";
    auto& character_class = world.classes.emplace_back();
    character_class.editor_id = "warrior";
    character_class.display_name = "Warrior";
    auto& faction = world.factions.emplace_back();
    faction.editor_id = "fighters_guild";
    faction.display_name = "Fighters Guild";
    auto& birthsign = world.birthsigns.emplace_back();
    birthsign.editor_id = "the_warrior";
    birthsign.display_name = "The Warrior";
    auto& skill = world.skills.emplace_back();
    skill.index = static_cast<std::int32_t>(Skill::Marksman);
    skill.editor_id = "marksman";
    skill.description = "Skill fixture";

    CharacterCatalog catalog;
    catalog.rebuild(world);
    const auto resolved = catalog.npc_definition("FIXTURE_NPC");
    if (!resolved || resolved->race_name != "Dark Elf" || resolved->class_name != "Warrior"
        || resolved->faction_name != "Fighters Guild"
        || catalog.find_race("dark_elf") != &override_race
        || catalog.find_birthsign("THE_WARRIOR") != &birthsign
        || catalog.find_skill(static_cast<std::int32_t>(Skill::Marksman)) != &skill
        || catalog.find_npc("missing") != nullptr)
        return 5;

    return 0;
}
