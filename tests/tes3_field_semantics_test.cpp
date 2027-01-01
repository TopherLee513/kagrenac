#include "keening/core/esm_reader.hpp"
#include "keening/core/esm_writer.hpp"
#include "keening/tes3/record_parser.hpp"
#include "keening/tes3/record_serializer.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <filesystem>
#include <iostream>

namespace {
template <typename T>
void put(std::vector<uint8_t>& bytes, size_t offset, T value) {
    std::memcpy(bytes.data() + offset, &value, sizeof(T));
}

keening::SubRecord sub(std::string type, size_t size) {
    return {std::move(type), std::vector<uint8_t>(size)};
}
}

int main() {
    using namespace keening;
    ESMRecord header{"TES3"};
    auto hedr = sub("HEDR", 300);
    put<float>(hedr.data, 0, 1.3f);
    header.subrecords.push_back(std::move(hedr));

    std::vector<ESMRecord> records;
    ESMRecord weapon{"WEAP"};
    weapon.subrecords.push_back({"NAME", {'w','_','f','i','x','t','u','r','e',0}});
    auto wpdt = sub("WPDT", 32);
    put<float>(wpdt.data, 0, 2.5f);
    put<int32_t>(wpdt.data, 4, 125);
    put<uint16_t>(wpdt.data, 8, 0x1234);
    put<int16_t>(wpdt.data, 10, -12);
    put<float>(wpdt.data, 12, 1.75f);
    put<float>(wpdt.data, 16, 1.25f);
    put<uint16_t>(wpdt.data, 20, 60);
    wpdt.data[22] = 1; wpdt.data[23] = 2; wpdt.data[24] = 3;
    wpdt.data[25] = 4; wpdt.data[26] = 5; wpdt.data[27] = 6;
    put<uint32_t>(wpdt.data, 28, 0xaabbccdd);
    weapon.subrecords.push_back(std::move(wpdt));
    weapon.subrecords.push_back({"UNKN", {9, 8, 7}});
    records.push_back(std::move(weapon));

    ESMRecord cls{"CLAS"};
    auto cldt = sub("CLDT", 60);
    put<uint32_t>(cldt.data, 0, 1); put<uint32_t>(cldt.data, 4, 7);
    put<uint32_t>(cldt.data, 8, 2);
    for (uint32_t i = 0; i < 5; ++i) {
        put<uint32_t>(cldt.data, 12 + i * 8, 10 + i);
        put<uint32_t>(cldt.data, 16 + i * 8, 20 + i);
    }
    put<uint32_t>(cldt.data, 52, 1); put<uint32_t>(cldt.data, 56, 0x55);
    cls.subrecords.push_back({"NAME", {'c','_','f','i','x',0}});
    cls.subrecords.push_back(std::move(cldt));
    records.push_back(std::move(cls));

    ESMRecord faction{"FACT"};
    faction.subrecords.push_back({"NAME", {'f','_','f','i','x',0}});
    faction.subrecords.push_back({"FNAM", {'F','i','x','t','u','r','e',' ','F','a','c','t',0}});
    for (int32_t index = 0; index < 10; ++index) {
        const std::string rank_name = "Rank " + std::to_string(index);
        faction.subrecords.push_back({"RNAM", std::vector<uint8_t>(rank_name.begin(), rank_name.end())});
    }
    auto fadt = sub("FADT", 240);
    put<int32_t>(fadt.data, 0, 1); put<int32_t>(fadt.data, 4, 7);
    for (int32_t rank = 0; rank < 10; ++rank) {
        const size_t offset = 8 + static_cast<size_t>(rank) * 20;
        put<int32_t>(fadt.data, offset, 10 + rank);
        put<int32_t>(fadt.data, offset + 4, 20 + rank);
        put<int32_t>(fadt.data, offset + 8, 30 + rank);
        put<int32_t>(fadt.data, offset + 12, 40 + rank);
        put<int32_t>(fadt.data, offset + 16, 50 + rank);
    }
    for (int32_t index = 0; index < 7; ++index)
        put<int32_t>(fadt.data, 208 + static_cast<size_t>(index) * 4, index - 1);
    put<int32_t>(fadt.data, 236, 1);
    faction.subrecords.push_back(std::move(fadt));
    faction.subrecords.push_back({"ANAM", {'M','a','g','e','s',' ','G','u','i','l','d',0}});
    auto faction_reaction = sub("INTV", 4);
    put<int32_t>(faction_reaction.data, 0, 5);
    faction.subrecords.push_back(std::move(faction_reaction));
    records.push_back(std::move(faction));

    ESMRecord race{"RACE"};
    race.subrecords.push_back({"NAME", {'r','_','f','i','x',0}});
    auto radt = sub("RADT", 140);
    for (uint32_t i = 0; i < 7; ++i) {
        put<uint32_t>(radt.data, i * 8, 30 + i);
        put<int32_t>(radt.data, i * 8 + 4, 40 + i);
    }
    for (uint32_t i = 0; i < 8; ++i) {
        put<int32_t>(radt.data, 56 + i * 8, 50 + i);
        put<int32_t>(radt.data, 60 + i * 8, 60 + i);
    }
    put<float>(radt.data, 120, 1.1f); put<float>(radt.data, 124, 0.9f);
    put<float>(radt.data, 128, 0.8f); put<float>(radt.data, 132, 1.2f);
    put<uint32_t>(radt.data, 136, 3);
    race.subrecords.push_back(std::move(radt));
    records.push_back(std::move(race));

    ESMRecord sound{"SOUN"};
    sound.subrecords.push_back({"NAME", {'s','_','f','i','x',0}});
    sound.subrecords.push_back({"FNAM", {'s','o','u','n','d','.','w','a','v',0}});
    sound.subrecords.push_back({"DATA", {128, 4, 20}});
    records.push_back(std::move(sound));

    ESMRecord region{"REGN"};
    region.subrecords.push_back({"NAME", {'a','s','h','l','a','n','d',0}});
    region.subrecords.push_back({"FNAM", {'A','s','h','l','a','n','d',0}});
    auto region_sound = sub("SNAM", 33);
    std::memcpy(region_sound.data.data(), "ashstorm", 8);
    region_sound.data[32] = 37;
    region.subrecords.push_back(std::move(region_sound));
    records.push_back(std::move(region));

    ESMRecord enchantment{"ENCH"};
    enchantment.subrecords.push_back({"NAME", {'e','_','f','i','x',0}});
    auto endt = sub("ENDT", 16);
    put<int32_t>(endt.data, 0, 2); put<int32_t>(endt.data, 4, 30);
    put<int32_t>(endt.data, 8, 80); put<int32_t>(endt.data, 12, 1);
    enchantment.subrecords.push_back(std::move(endt));
    records.push_back(std::move(enchantment));

    ESMRecord global{"GLOB"};
    global.subrecords.push_back({"NAME", {'g','_','f','i','x',0}});
    global.subrecords.push_back({"FNAM", {'l'}});
    auto fltv = sub("FLTV", 4); put<int32_t>(fltv.data, 0, -7);
    global.subrecords.push_back(std::move(fltv));
    records.push_back(std::move(global));

    ESMRecord armor{"ARMO"};
    armor.subrecords.push_back({"NAME", {'a','_','f','i','x',0}});
    auto aodt = sub("AODT", 24);
    put<int32_t>(aodt.data, 0, 3); put<float>(aodt.data, 4, 4.5f);
    put<int32_t>(aodt.data, 8, 200); put<int32_t>(aodt.data, 12, 150);
    put<int32_t>(aodt.data, 16, 50); put<int32_t>(aodt.data, 20, 25);
    armor.subrecords.push_back(std::move(aodt));
    auto part_index = sub("INDX", 4); put<uint32_t>(part_index.data, 0, 6);
    armor.subrecords.push_back(std::move(part_index));
    armor.subrecords.push_back({"BNAM", {'m','a','l','e','.','n','i','f',0}});
    armor.subrecords.push_back({"CNAM", {'f','e','m','a','l','e','.','n','i','f',0}});
    records.push_back(std::move(armor));

    ESMRecord clothing{"CLOT"};
    clothing.subrecords.push_back({"NAME", {'c','l','o','t','h','_','f','i','x',0}});
    auto ctdt = sub("CTDT", 12);
    put<int32_t>(ctdt.data, 0, 4); put<float>(ctdt.data, 4, 1.25f);
    put<int16_t>(ctdt.data, 8, 35); put<int16_t>(ctdt.data, 10, 12);
    clothing.subrecords.push_back(std::move(ctdt));
    auto clothing_index = sub("INDX", 4); put<uint32_t>(clothing_index.data, 0, 2);
    clothing.subrecords.push_back(std::move(clothing_index));
    clothing.subrecords.push_back({"BNAM", {'c','l','o','t','h','.','n','i','f',0}});
    records.push_back(std::move(clothing));

    ESMRecord container{"CONT"};
    container.subrecords.push_back({"NAME", {'r','e','s','t','o','c','k','_','c','h','e','s','t',0}});
    auto restocking_item = sub("NPCO", 36);
    put<int32_t>(restocking_item.data, 0, -5);
    std::memcpy(restocking_item.data.data() + 4, "misc_test", 9);
    container.subrecords.push_back(std::move(restocking_item));
    records.push_back(std::move(container));

    ESMRecord scripted_npc{"NPC_"};
    scripted_npc.subrecords.push_back({"NAME", {'n', 'p', 'c', 0}});
    scripted_npc.subrecords.push_back({"SCRI", {'n', 'p', 'c', '_', 's', 0}});
    records.push_back(std::move(scripted_npc));

    ESMRecord scripted_creature{"CREA"};
    scripted_creature.subrecords.push_back({"NAME", {'c', 'r', 'e', 'a', 0}});
    scripted_creature.subrecords.push_back({"SCRI", {'c', 'r', 'e', 'a', '_', 's', 0}});
    records.push_back(std::move(scripted_creature));

    ESMRecord script{"SCPT"};
    auto schd = sub("SCHD", 52);
    std::memcpy(schd.data.data(), "typed_script", 12);
    put<uint32_t>(schd.data, 32, 1); put<uint32_t>(schd.data, 36, 1);
    put<uint32_t>(schd.data, 40, 1); put<uint32_t>(schd.data, 44, 24);
    put<uint32_t>(schd.data, 48, 12);
    script.subrecords.push_back(std::move(schd));
    script.subrecords.push_back({"SCVR", {'s','h','o','r','t','_','v',0,'l','o','n','g','_','v',0,'f','l','o','a','t','_','v',0}});
    records.push_back(std::move(script));

    ESMRecord land{"LAND"};
    auto intv = sub("INTV", 8); put<int32_t>(intv.data, 0, 12); put<int32_t>(intv.data, 4, -4);
    land.subrecords.push_back(std::move(intv));
    auto vhgt = sub("VHGT", 4232);
    put<float>(vhgt.data, 0, 2.0f); vhgt.data[4] = 1;
    vhgt.data[5] = 1; vhgt.data[4229] = 0xa5; vhgt.data[4230] = 0x5a;
    vhgt.data[4231] = 0xc3;
    land.subrecords.push_back(std::move(vhgt));
    records.push_back(std::move(land));

    ESMRecord pathgrid{"PGRD"};
    pathgrid.subrecords.push_back({"NAME", {'t','e','s','t','_','g','r','i','d',0}});
    auto grid_data = sub("DATA", 8);
    put<int32_t>(grid_data.data, 0, 2); put<int32_t>(grid_data.data, 4, 1);
    pathgrid.subrecords.push_back(std::move(grid_data));
    auto points = sub("PGRP", 32);
    put<int32_t>(points.data, 0, 100); put<int32_t>(points.data, 4, 200);
    put<int32_t>(points.data, 8, -300);
    points.data[12] = 1; points.data[13] = 2;
    points.data[14] = 0x34; points.data[15] = 0x12;
    put<int32_t>(points.data, 16, -400); put<int32_t>(points.data, 20, 500);
    put<int32_t>(points.data, 24, 600); points.data[29] = 1;
    pathgrid.subrecords.push_back(std::move(points));
    auto connections = sub("PGRC", 8);
    put<uint32_t>(connections.data, 0, 1); put<uint32_t>(connections.data, 4, 0);
    pathgrid.subrecords.push_back(std::move(connections));
    records.push_back(std::move(pathgrid));

    ESMRecord greeting{"DIAL"};
    greeting.subrecords.push_back({"NAME", {'G','r','e','e','t','i','n','g',' ','0',0}});
    greeting.subrecords.push_back({"DATA", {2}});
    records.push_back(std::move(greeting));
    ESMRecord greeting_info{"INFO"};
    greeting_info.subrecords.push_back({"INAM", {'g','r','e','e','t','i','n','g','_','i','n','f','o',0}});
    greeting_info.subrecords.push_back({"NAME", {'H','e','l','l','o',0}});
    greeting_info.subrecords.push_back({"DATA", std::vector<uint8_t>(12)});
    records.push_back(std::move(greeting_info));

    ESMRecord journal_topic{"DIAL"};
    journal_topic.subrecords.push_back({"NAME", {'m','a','i','n','_','q','u','e','s','t',0}});
    journal_topic.subrecords.push_back({"DATA", {4}});
    records.push_back(std::move(journal_topic));
    ESMRecord journal_info{"INFO"};
    journal_info.subrecords.push_back({"INAM", {'j','o','u','r','n','a','l','_','i','d',0}});
    journal_info.subrecords.push_back({"NAME", {'Q','u','e','s','t',' ','s','t','a','r','t','e','d',0}});
    auto journal_data = sub("DATA", 8);
    put<int32_t>(journal_data.data, 0, 10);
    put<int32_t>(journal_data.data, 4, 20);
    journal_info.subrecords.push_back(std::move(journal_data));
    records.push_back(std::move(journal_info));

    ESMRecord quest{"QUST"};
    quest.subrecords.push_back({"NAME", {'m','a','i','n','_','q','u','e','s','t',0}});
    records.push_back(std::move(quest));

    const auto path = (std::filesystem::temp_directory_path() / "kagrenac-field-semantics.esm").string();
    std::string error;
    if (!ESMWriter::write_tes3(path, header, records, error)) {
        std::cerr << "fixture write failed: " << error << '\n'; return 1;
    }
    ESMReader reader;
    if (!reader.load(path)) { std::cerr << reader.last_error() << '\n'; return 1; }
    tes3::WorldData world;
    tes3::RecordParser parser;
    if (!parser.parse_all(reader, world)) { std::cerr << "semantic parse failed\n"; return 1; }
    std::filesystem::remove(path);

    const auto& w = world.weapons.at(0);
    if (w.weapon_type != 0x1234 || w.health != -12 || w.speed != 1.75f
        || w.reach != 1.25f || w.flags != 0xaabbccdd || w.chop_max != 2) return 2;
    if (world.raw_records[0].find("UNKN") == nullptr) return 3;
    const auto& c = world.classes.at(0);
    if (c.attribute_ids != std::array<uint32_t, 2>{1, 7} || c.specialization != 2
        || c.minor_skill_ids[4] != 14 || c.major_skill_ids[4] != 24
        || c.flags != 1 || c.auto_calc_flags != 0x55 || !c.playable) return 4;
    const auto& faction_data = world.factions.at(0);
    if (faction_data.editor_id != "f_fix" || faction_data.ranks.size() != 10
        || faction_data.ranks[2].name != "Rank 2"
        || faction_data.favored_attributes != std::array<int32_t, 2>{1, 7}
        || faction_data.ranks[2].attribute_requirements != std::vector<int32_t>{12, 22}
        || faction_data.ranks[2].skill1_requirement != 32
        || faction_data.ranks[2].skill2_requirement != 42
        || faction_data.ranks[2].faction_reputation_requirement != 52
        || faction_data.faction_skills[0] != -1 || faction_data.faction_skills[6] != 5
        || faction_data.hidden != 1 || faction_data.flags != 1
        || faction_data.faction_relations.at("Mages Guild") != 5) return 26;
    tes3::FactionRecord restored_faction;
    if (!RecordSerializer::from_json(RecordSerializer::to_json(faction_data), restored_faction)
        || restored_faction.ranks.size() != faction_data.ranks.size()
        || restored_faction.ranks[2].faction_reputation_requirement != 52
        || restored_faction.faction_skills != faction_data.faction_skills
        || restored_faction.faction_relations != faction_data.faction_relations) return 27;
    tes3::FactionRecord legacy_faction;
    if (!RecordSerializer::from_json(json{{"editor_id", "legacy_faction"},
            {"ranks", json::array({json{{"name", "Legacy Rank"}, {"reaction", 17}}})}},
            legacy_faction)
        || legacy_faction.ranks.size() != 1
        || legacy_faction.ranks[0].faction_reputation_requirement != 17) return 28;
    const auto& r = world.races.at(0);
    if (r.skill_bonuses.at(36) != 46 || r.gender_attributes.male[7] != 57
        || r.gender_attributes.female[7] != 67 || r.heights[1] != 0.9f
        || r.weights[0] != 0.8f || r.flags != 3) return 5;
    const auto& s = world.sounds.at(0);
    if (s.volume_byte != 128 || s.min_range != 4 || s.max_range != 20
        || s.min_distance != 4 || s.max_distance != 20) return 6;
    const auto& region_data = world.regions.at(0);
    if (region_data.sounds != std::vector<std::string>{"ashstorm"} ||
        region_data.sound_chances != std::vector<uint8_t>{37}) return 18;
    const auto region_json = RecordSerializer::to_json<tes3::RegionRecord>(region_data);
    if (!region_json.contains("sound_chances") || region_json["sound_chances"] != std::vector<uint8_t>{37}) return 18;
    const auto& e = world.enchantments.at(0);
    if (e.type != 2 || e.cost != 30 || e.charge != 80 || e.auto_calc != 1) return 7;
    const auto& g = world.globals.at(0);
    if (g.type != 'l' || g.integer_value != -7) return 8;
    const auto& a = world.armors.at(0);
    if (a.armor_type != 3 || a.health != 150 || a.enchantment != 50
        || a.armor_value != 25 || a.body_parts.size() != 1
        || a.body_parts[0].index != 6 || a.body_parts[0].female_model != "female.nif") return 9;
    const auto& cloth = world.clothings.at(0);
    if (cloth.clothing_type != 4 || cloth.value != 35.0f || cloth.enchantment != 12
        || cloth.body_parts.size() != 1 || cloth.body_parts[0].male_model != "cloth.nif") return 10;
    const auto& chest = world.containers.at(0);
    if (chest.items.size() != 1 || chest.items[0].item_id != "misc_test" ||
        chest.items[0].count != 5 || !chest.items[0].restocking) return 22;
    const auto chest_json = RecordSerializer::to_json(chest);
    if (chest_json["items"][0]["count"] != 5 ||
        chest_json["items"][0]["restocking"] != true) return 23;
    const auto& sc = world.scripts.at(0);
    if (sc.editor_id != "typed_script" || sc.num_shorts != 1 || sc.num_longs != 1
        || sc.num_floats != 1 || sc.script_data_size != 24 || sc.local_variable_size != 12
        || sc.variables.size() != 3 || sc.variables[0].type != "short"
        || sc.variables[1].type != "long" || sc.variables[2].type != "float") {
        std::cerr << "script semantics: id=" << sc.editor_id << " counts=" << sc.num_shorts << ','
            << sc.num_longs << ',' << sc.num_floats << " sizes=" << sc.script_data_size << ','
            << sc.local_variable_size << " vars=" << sc.variables.size();
        for (const auto& v : sc.variables) std::cerr << " [" << v.name << ':' << v.type << ']';
        std::cerr << '\n';
        return 11;
    }
    const auto& l = world.lands.at(0);
    if (l.grid_x != 12 || l.grid_y != -4 || l.heights.size() != 4225
        || l.heights[0] != 1 || l.heights[1] != 1 || l.height_trailer[0] != 0xa5
        || l.height_trailer[1] != 0x5a || l.height_trailer[2] != 0xc3
        || l.heightmap.size() != 4225 || l.heightmap[0] != 24.0f
        || l.heightmap[1] != 32.0f || l.heightmap[65] != 24.0f) return 12;
    auto json_land = RecordSerializer::to_json(l);
    tes3::LandRecord restored;
    if (!RecordSerializer::from_json(json_land, restored) ||
        restored.height_trailer != l.height_trailer || restored.heights != l.heights) return 13;
    json_land.erase("height_trailer");
    if (!RecordSerializer::from_json(json_land, restored) ||
        restored.height_trailer != std::array<uint8_t, 3>{}) return 14;
    json_land["height_trailer"] = {1, 2, 256};
    if (RecordSerializer::from_json(json_land, restored)) return 15;
    if (world.npcs.size() != 1 || world.npcs.front().script_id != "npc_s" ||
        world.creatures.size() != 1 || world.creatures.front().script_id != "crea_s") return 16;
    const auto greeting_dialogue = std::find_if(world.dialogues.begin(), world.dialogues.end(),
        [](const auto& dialogue) { return dialogue.editor_id == "Greeting 0"; });
    if (world.dialogue_infos.size() != 1 || world.dialogue_infos[0].info_id != "greeting_info" ||
        world.dialogue_infos[0].topic_id != "Greeting 0" || greeting_dialogue == world.dialogues.end() ||
        greeting_dialogue->info_ids != std::vector<std::string>{"greeting_info"} ||
        greeting_dialogue->info_indices != std::vector<size_t>{0}) return 19;
    if (world.journals.size() != 1 || world.journals[0].info_id != "journal_id" ||
        world.journals[0].quest_name != "main_quest" || world.journals[0].index != 10 ||
        world.quests.size() != 1 || world.quests[0].journal_indices != std::vector<size_t>{0} ||
        world.quests[0].journals.size() != 1) return 20;
    tes3::DialogueInfoRecord restored_info;
    if (!RecordSerializer::from_json(RecordSerializer::to_json(world.dialogue_infos[0]), restored_info) ||
        restored_info.info_id != "greeting_info" || restored_info.topic_id != "Greeting 0") return 21;
    const auto& grid = world.pathgrids.at(0);
    if (grid.width != 2 || grid.height != 1 || grid.points.size() != 2 ||
        grid.points[0].position.x != 100.0f || grid.points[0].position.y != 200.0f ||
        grid.points[0].position.z != -300.0f || grid.points[0].connection_count != 2 ||
        grid.points[0].flags != 1 || grid.points[0].unknown != 0x1234 ||
        grid.points[0].connections != 0x12340201 || grid.edges != std::vector<uint32_t>{1, 0}) return 17;
    tes3::NPCRecord restored_npc;
    if (!RecordSerializer::from_json(RecordSerializer::to_json(world.npcs.front()), restored_npc) ||
        restored_npc.script_id != "npc_s") return 17;
    std::cout << "TES3 field-level semantics PASS\n";
    return 0;
}
