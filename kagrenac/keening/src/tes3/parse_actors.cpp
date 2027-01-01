/**
 * @file keening/src/tes3/parse_actors.cpp
 * @brief parse actors.
 */

// TES3 domain parser (split from record_parser.cpp)
#include "keening/tes3/record_parser.hpp"
#include <algorithm>
#include <cstring>

namespace keening::tes3 {

void RecordParser::parse_ai_data(const ESMRecord& rec, NPCRecord& actor) {
    actor.ai_packages.clear();
    for (const auto& sub : rec.subrecords) {
        if (sub.type == "AIDT" && sub.data.size() >= 12) {
            actor.ai_hello = read_uint16(&sub, 0);
            actor.ai_fight = read_uint8(&sub, 2);
            actor.ai_flee = read_uint8(&sub, 3);
            actor.ai_alarm = read_uint8(&sub, 4);
            actor.ai_services = read_uint32(&sub, 8);
            actor.ai_flags = 0;
        } else if (sub.type == "AI_W" && sub.data.size() >= 14) {
            AIPackage package;
            package.type = AIPackage::Wander;
            package.distance = static_cast<float>(read_int16(&sub, 0));
            package.duration = static_cast<float>(read_int16(&sub, 2));
            package.time_of_day = read_uint8(&sub, 4);
            for (size_t i = 0; i < package.idle_chances.size(); ++i)
                package.idle_chances[i] = read_uint8(&sub, 5 + i);
            package.repeat = read_uint8(&sub, 13) != 0;
            package.flags = read_uint8(&sub, 13);
            actor.ai_packages.push_back(std::move(package));
        } else if (sub.type == "AI_T" && sub.data.size() >= 13) {
            AIPackage package;
            package.type = AIPackage::Travel;
            package.target_position = read_vector3(&sub, 0);
            package.repeat = read_uint8(&sub, 12) != 0;
            package.flags = read_uint8(&sub, 12);
            actor.ai_packages.push_back(std::move(package));
        } else if ((sub.type == "AI_F" || sub.type == "AI_E") && sub.data.size() >= 47) {
            AIPackage package;
            package.type = sub.type == "AI_F" ? AIPackage::Follow : AIPackage::Escort;
            package.target_position = read_vector3(&sub, 0);
            package.duration = static_cast<float>(read_int16(&sub, 12));
            const char* id_begin = reinterpret_cast<const char*>(sub.data.data() + 14);
            const auto* id_end = std::find(id_begin, id_begin + 32, '\0');
            package.target_id.assign(id_begin, id_end);
            package.repeat = read_uint8(&sub, 46) != 0;
            package.flags = read_uint8(&sub, 46);
            actor.ai_packages.push_back(std::move(package));
        } else if (sub.type == "AI_A" && sub.data.size() >= 33) {
            AIPackage package;
            package.type = AIPackage::Activate;
            const char* id_begin = reinterpret_cast<const char*>(sub.data.data());
            const auto* id_end = std::find(id_begin, id_begin + 32, '\0');
            package.target_id.assign(id_begin, id_end);
            package.repeat = read_uint8(&sub, 32) != 0;
            package.flags = read_uint8(&sub, 32);
            actor.ai_packages.push_back(std::move(package));
        } else if (sub.type == "CNDT" && !actor.ai_packages.empty()) {
            actor.ai_packages.back().cell_name = sub.as_string();
        }
    }
}

bool RecordParser::ingest_npc(const ESMRecord& rec, std::vector<NPCRecord>& out) {
        NPCRecord n;
        n.editor_id = rec.get_string("NAME");
        n.display_name = rec.get_string("FNAM");
        n.model_path = rec.get_string("MODL");
        n.script_id = rec.get_string("SCRI");
        n.death_item = rec.get_string("ANAM");
        n.head_id = rec.get_string("BNAM");
        n.hair_id = rec.get_string("KNAM");
        n.class_id = rec.get_string("CLAS");
        // TES3 NPC_ stores its race in RNAM; RACE is not the TES3 subrecord
        // here. Wraithguard uses this identifier with BODY and RNAM/FLAG
        // gender data to select the effective race-specific skin records.
        n.race_id = rec.get_string("RNAM");
        if (const auto* flags = rec.find("FLAG")) {
            n.flags = read_uint32(flags, 0);
            n.female = (n.flags & 0x1u) != 0;
        }
        n.faction_id = rec.get_string("FACT");
        if (const auto* npdt = rec.find("NPDT")) {
            if (npdt->data.size() >= 52) {
                n.attributes.level = read_int16(npdt, 0);
                n.attributes.strength = read_uint8(npdt, 2);
                n.attributes.intelligence = read_uint8(npdt, 3);
                n.attributes.willpower = read_uint8(npdt, 4);
                n.attributes.agility = read_uint8(npdt, 5);
                n.attributes.speed = read_uint8(npdt, 6);
                n.attributes.endurance = read_uint8(npdt, 7);
                n.attributes.personality = read_uint8(npdt, 8);
                n.attributes.luck = read_uint8(npdt, 9);
                for (int i = 0; i < 27 && static_cast<size_t>(10 + i) < npdt->data.size(); ++i)
                    n.skills[static_cast<size_t>(i)] = read_uint8(npdt, 10 + i);
                n.attributes.health = read_int16(npdt, 40);
                n.attributes.magicka = read_int16(npdt, 42);
                n.attributes.fatigue = read_int16(npdt, 44);
                n.attributes.reputation = read_int16(npdt, 46);
                n.attributes.disposition = read_int16(npdt, 48);
                n.attributes.gold = read_int16(npdt, 50);
            } else if (npdt->data.size() >= 12) {
                n.attributes.level = read_int16(npdt, 0);
                n.attributes.health = read_uint16(npdt, 2);
                n.attributes.magicka = read_uint16(npdt, 4);
                n.attributes.fatigue = read_uint16(npdt, 6);
                n.attributes.disposition = read_uint16(npdt, 8);
                n.attributes.reputation = read_uint16(npdt, 10);
            }
        }
        parse_ai_data(rec, n);
        parse_inventory(rec, n.inventory);
        out.push_back(std::move(n));
    return true;
}

bool RecordParser::parse_npcs(const ESMReader& reader, std::vector<NPCRecord>& out) {
    for (const auto* r : reader.records_of_type("NPC_")) {
        ingest_npc(*r, out);
    }
    return true;
}

bool RecordParser::ingest_creature(const ESMRecord& rec, std::vector<CreatureRecord>& out) {
        CreatureRecord c;
        c.editor_id = rec.get_string("NAME");
        c.display_name = rec.get_string("FNAM");
        c.model_path = rec.get_string("MODL");
        c.script_id = rec.get_string("SCRI");
        c.class_id = rec.get_string("CLAS");
        c.race_id = rec.get_string("RACE");
        if (const auto* ctdt = rec.find("NPDT")) {
            // Creature NPDT fields through combat angle occupy 48 bytes.
            // Do not read the trailing fields from a short or malformed record.
            if (ctdt->data.size() >= 48) {
                c.attributes.level = read_int32(ctdt, 8);
                c.attributes.health = read_int32(ctdt, 16);
                c.attributes.strength = read_int32(ctdt, 0);
                c.attributes.intelligence = read_int32(ctdt, 4);
                c.attributes.willpower = read_int32(ctdt, 12);
                c.attributes.agility = read_int32(ctdt, 20);
                c.attributes.speed = read_int32(ctdt, 24);
                c.attributes.endurance = read_int32(ctdt, 28);
                c.attributes.personality = read_int32(ctdt, 32);
                c.attributes.luck = read_int32(ctdt, 36);
                c.combat_reach = read_float(ctdt, 40);
                c.combat_angle = read_float(ctdt, 44);
            }
        }
        if (const auto* flag = rec.find("FLAG")) {
            if (flag->data.size() >= 8) {
                c.creature_flags = read_uint32(flag, 0);
                c.sound_flags = read_uint32(flag, 4);
            }
        }
        if (const auto* soul = rec.find("SOUL")) {
            c.soul = read_uint32(soul, 0);
        }
        if (const auto* xcls = rec.find("XSCL")) {
            c.scale = read_float(xcls, 0);
            c.has_scale = true;
        }
        parse_ai_data(rec, c);
        for (const auto& sub : rec.subrecords) {
            if (sub.type == "NPCS") c.spell_list.push_back(sub.as_string());
        }
        parse_inventory(rec, c.inventory);
        out.push_back(std::move(c));
    return true;
}

bool RecordParser::parse_creatures(const ESMReader& reader, std::vector<CreatureRecord>& out) {
    for (const auto* r : reader.records_of_type("CREA")) {
        ingest_creature(*r, out);
    }
    return true;
}

bool RecordParser::ingest_class(const ESMRecord& rec, std::vector<ClassRecord>& out) {
        ClassRecord c;
        c.editor_id = rec.get_string("NAME");
        c.display_name = rec.get_string("FNAM");
        c.description = rec.get_string("DESC");
        if (const auto* cldt = rec.find("CLDT")) {
            if (cldt->data.size() >= 60) {
                c.attribute_ids = {read_uint32(cldt, 0), read_uint32(cldt, 4)};
                c.specialization = read_uint32(cldt, 8);
                for (size_t i = 0; i < 5; ++i) {
                    c.minor_skill_ids[i] = read_uint32(cldt, 12 + i * 8);
                    c.major_skill_ids[i] = read_uint32(cldt, 16 + i * 8);
                }
                c.flags = read_uint32(cldt, 52);
                c.auto_calc_flags = read_uint32(cldt, 56);
                c.playable = c.flags & 1u;
                c.skill_count = 10;
                c.major_skills.assign(c.major_skill_ids.begin(), c.major_skill_ids.end());
                c.minor_skills.assign(c.minor_skill_ids.begin(), c.minor_skill_ids.end());
            }
        }
        out.push_back(std::move(c));
    return true;
}

bool RecordParser::parse_classes(const ESMReader& reader, std::vector<ClassRecord>& out) {
    for (const auto* r : reader.records_of_type("CLAS")) {
        ingest_class(*r, out);
    }
    return true;
}

bool RecordParser::ingest_race(const ESMRecord& rec, std::vector<RaceRecord>& out) {
        RaceRecord r;
        r.editor_id = rec.get_string("NAME");
        r.display_name = rec.get_string("FNAM");
        r.description = rec.get_string("DESC");
        if (const auto* radt = rec.find("RADT")) {
            // RADT: seven (skill ID, bonus) pairs; eight male/female
            // attribute pairs; male/female height and weight; flags.
            if (radt->data.size() >= 140) {
                for (uint32_t i = 0; i < 7; ++i)
                    r.skill_bonuses[read_uint32(radt, i * 8)] = read_int32(radt, i * 8 + 4);
                for (size_t i = 0; i < 8; ++i) {
                    r.gender_attributes.male[i] = read_int32(radt, 56 + i * 8);
                    r.gender_attributes.female[i] = read_int32(radt, 60 + i * 8);
                }
                r.attribute_bonuses = {r.gender_attributes.male[0], r.gender_attributes.male[1],
                    r.gender_attributes.male[2], r.gender_attributes.male[3],
                    r.gender_attributes.male[4], r.gender_attributes.male[5],
                    r.gender_attributes.male[6], r.gender_attributes.male[7]};
                r.heights = {read_float(radt, 120), read_float(radt, 124)};
                r.weights = {read_float(radt, 128), read_float(radt, 132)};
                r.flags = read_uint32(radt, 136);
            }
        }
        for (const auto& sub : rec.subrecords) {
            if (sub.type == "NPCS") r.powers.push_back(sub.as_string());
        }
        out.push_back(std::move(r));
    return true;
}

bool RecordParser::parse_races(const ESMReader& reader, std::vector<RaceRecord>& out) {
    for (const auto* r : reader.records_of_type("RACE")) {
        ingest_race(*r, out);
    }
    return true;
}

bool RecordParser::ingest_faction(const ESMRecord& rec, std::vector<FactionRecord>& out) {
    constexpr size_t faction_data_size = 240;
    constexpr size_t rank_data_offset = 8;
    constexpr size_t rank_data_size = 20;
    constexpr size_t skill_list_offset = rank_data_offset + 10 * rank_data_size;
    constexpr size_t hidden_offset = faction_data_size - sizeof(int32_t);

    FactionRecord faction;
    faction.editor_id = rec.get_string("NAME");
    faction.display_name = rec.get_string("FNAM");
    std::string pending_reaction_faction;
    for (const auto& sub : rec.subrecords) {
        if (sub.type == "RNAM") {
            FactionRank rank;
            rank.name = sub.as_string();
            faction.ranks.push_back(std::move(rank));
        } else if (sub.type == "FADT" && sub.data.size() >= faction_data_size) {
            faction.favored_attributes = {read_int32(&sub, 0), read_int32(&sub, 4)};
            if (faction.ranks.size() < 10) faction.ranks.resize(10);
            for (size_t index = 0; index < faction.ranks.size() && index < 10; ++index) {
                const size_t offset = rank_data_offset + index * rank_data_size;
                auto& rank = faction.ranks[index];
                rank.attribute_requirements = {read_int32(&sub, offset),
                                               read_int32(&sub, offset + 4)};
                rank.skill1_requirement = read_int32(&sub, offset + 8);
                rank.skill2_requirement = read_int32(&sub, offset + 12);
                rank.faction_reputation_requirement = read_int32(&sub, offset + 16);
                rank.skill_requirements = {rank.skill1_requirement, rank.skill2_requirement};
            }
            for (size_t index = 0; index < faction.faction_skills.size(); ++index)
                faction.faction_skills[index] = read_int32(&sub, skill_list_offset + index * 4);
            faction.flags = read_int32(&sub, hidden_offset);
            faction.hidden = faction.flags;
        } else if (sub.type == "ANAM") {
            pending_reaction_faction = sub.as_string();
        } else if (sub.type == "INTV" && !pending_reaction_faction.empty()
                   && sub.data.size() >= sizeof(int32_t)) {
            faction.faction_relations[pending_reaction_faction] = read_int32(&sub, 0);
            pending_reaction_faction.clear();
        }
    }
    out.push_back(std::move(faction));
    return true;
}

bool RecordParser::parse_factions(const ESMReader& reader, std::vector<FactionRecord>& out) {
    for (const auto* r : reader.records_of_type("FACT")) {
        ingest_faction(*r, out);
    }
    return true;
}

bool RecordParser::ingest_birthsign(const ESMRecord& rec, std::vector<BirthsignRecord>& out) {
        BirthsignRecord b;
        b.editor_id = rec.get_string("NAME");
        b.display_name = rec.get_string("FNAM");
        b.description = rec.get_string("DESC");
        if (const auto* data = rec.find("DATA")) {
            b.flags = read_int32(data, 0);
        }
        for (const auto& sub : rec.subrecords) {
            if (sub.type == "NPCS" || sub.type == "TNAM") {
                b.powers.push_back(sub.as_string());
            }
        }
        out.push_back(std::move(b));
    return true;
}

bool RecordParser::parse_birthsigns(const ESMReader& reader, std::vector<BirthsignRecord>& out) {
    for (const auto* r : reader.records_of_type("BSGN")) {
        ingest_birthsign(*r, out);
    }
    return true;
}

bool RecordParser::ingest_body_part(const ESMRecord& rec, std::vector<BodyPartRecord>& out) {
        BodyPartRecord b;
        b.editor_id = rec.get_string("NAME");
        b.model_path = rec.get_string("MODL");
        b.race_name = rec.get_string("FNAM");
        if (const auto* bydt = rec.find("BYDT")) {
            if (bydt->data.size() >= 4) {
                b.part = bydt->data[0];
                b.vampire = bydt->data[1];
                b.flags = bydt->data[2];
                b.part_type = bydt->data[3];
            }
        }
        out.push_back(std::move(b));
    return true;
}

bool RecordParser::parse_body_parts(const ESMReader& reader, std::vector<BodyPartRecord>& out) {
    for (const auto* r : reader.records_of_type("BODY")) {
        ingest_body_part(*r, out);
    }
    return true;
}

bool RecordParser::ingest_leveled_item(const ESMRecord& rec, std::vector<LeveledItemRecord>& out) {
        LeveledItemRecord l;
        l.editor_id = rec.get_string("NAME");
        if (const auto* data = rec.find("DATA")) {
            if (data->data.size() >= 4) l.flags = read_uint32(data, 0);
        }
        if (const auto* nnam = rec.find("NNAM")) {
            if (nnam->data.size() >= 1) l.chance_none = nnam->data[0];
        }
        EditorID pending;
        for (const auto& sub : rec.subrecords) {
            if (sub.type == "INAM") {
                pending = sub.as_string();
            } else if (sub.type == "INTV" && !pending.empty()) {
                LeveledItemRecord::Entry e;
                e.item_id = pending;
                if (sub.data.size() >= 2) e.level = read_uint16(&sub, 0);
                l.entries.push_back(std::move(e));
                pending.clear();
            }
        }
        out.push_back(std::move(l));
    return true;
}

bool RecordParser::parse_leveled_items(const ESMReader& reader, std::vector<LeveledItemRecord>& out) {
    for (const auto* r : reader.records_of_type("LEVI")) {
        ingest_leveled_item(*r, out);
    }
    return true;
}

bool RecordParser::ingest_leveled_creature(const ESMRecord& rec, std::vector<LeveledCreatureRecord>& out) {
        LeveledCreatureRecord l;
        l.editor_id = rec.get_string("NAME");
        if (const auto* data = rec.find("DATA")) {
            if (data->data.size() >= 4) l.flags = read_uint32(data, 0);
        }
        if (const auto* nnam = rec.find("NNAM")) {
            if (nnam->data.size() >= 1) l.chance_none = nnam->data[0];
        }
        EditorID pending;
        for (const auto& sub : rec.subrecords) {
            if (sub.type == "CNAM") {
                pending = sub.as_string();
            } else if (sub.type == "INTV" && !pending.empty()) {
                LeveledCreatureRecord::Entry e;
                e.creature_id = pending;
                if (sub.data.size() >= 2) e.level = read_uint16(&sub, 0);
                l.entries.push_back(std::move(e));
                pending.clear();
            }
        }
        out.push_back(std::move(l));
    return true;
}

bool RecordParser::parse_leveled_creatures(const ESMReader& reader, std::vector<LeveledCreatureRecord>& out) {
    for (const auto* r : reader.records_of_type("LEVC")) {
        ingest_leveled_creature(*r, out);
    }
    return true;
}

void RecordParser::parse_inventory(const ESMRecord& rec,
                                   std::vector<std::pair<EditorID, int32_t>>& inv) {
    // NPCO: int32 count + char[32] object id (null-padded)
    for (const auto& sub : rec.subrecords) {
        if (sub.type != "NPCO" || sub.data.size() < 5) continue;
        int32_t count = 0;
        std::memcpy(&count, sub.data.data(), 4);
        std::string id(reinterpret_cast<const char*>(sub.data.data() + 4),
                       sub.data.size() - 4);
        id = id.c_str();  // trim at first null
        if (!id.empty())
            inv.emplace_back(std::move(id), count);
    }
}

} // namespace keening::tes3
