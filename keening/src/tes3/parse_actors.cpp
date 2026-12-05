/**
 * @file keening/src/tes3/parse_actors.cpp
 * @brief parse actors.
 */

// TES3 domain parser (split from record_parser.cpp)
#include "keening/tes3/record_parser.hpp"
#include <cstring>

namespace keening::tes3 {

bool RecordParser::ingest_npc(const ESMRecord& rec, std::vector<NPCRecord>& out) {
        NPCRecord n;
        n.editor_id = rec.get_string("NAME");
        n.display_name = rec.get_string("FNAM");
        n.model_path = rec.get_string("MODL");
        n.death_item = rec.get_string("ANAM");
        n.class_id = rec.get_string("CLAS");
        n.race_id = rec.get_string("RACE");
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
        if (const auto* aidt = rec.find("AIDT")) {
            if (aidt->data.size() >= 12) {
                n.ai_hello = read_uint8(aidt, 0);
                n.ai_flags = read_uint32(aidt, 8);
                n.ai_services = read_uint32(aidt, 4);
            }
        }
        // Parse AI packages
        for (const auto& sub : rec.subrecords) {
            if (sub.type == "AI_W") {
                AIPackage pkg;
                pkg.type = AIPackage::Wander;
                if (sub.data.size() >= 8) {
                    pkg.distance = read_float(&sub, 0);
                    pkg.duration = read_float(&sub, 4);
                    pkg.flags = read_uint32(&sub, 8);
                }
                n.ai_packages.push_back(pkg);
            } else if (sub.type == "AI_F") {
                AIPackage pkg;
                pkg.type = AIPackage::Fight;
                n.ai_packages.push_back(pkg);
            } else if (sub.type == "AI_T") {
                AIPackage pkg;
                pkg.type = AIPackage::Travel;
                if (sub.data.size() >= 12) {
                    pkg.target_position = read_vector3(&sub, 0);
                }
                n.ai_packages.push_back(pkg);
            }
        }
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
                c.primary_attributes.strength = read_int32(cldt, 0);
                c.primary_attributes.intelligence = read_int32(cldt, 4);
                c.primary_attributes.willpower = read_int32(cldt, 8);
                c.primary_attributes.agility = read_int32(cldt, 12);
                c.primary_attributes.speed = read_int32(cldt, 16);
                c.primary_attributes.endurance = read_int32(cldt, 20);
                c.primary_attributes.personality = read_int32(cldt, 24);
                c.primary_attributes.luck = read_int32(cldt, 28);
                c.specialization = read_uint32(cldt, 32);
                c.flags = read_uint32(cldt, 36);
                c.skill_count = read_uint32(cldt, 40);
                // Skill indices follow at offset 44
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
        r.male_body = rec.get_string("BNAM");
        r.female_body = rec.get_string("BNAM");
        r.male_hair = rec.get_string("MNAM");
        r.female_hair = rec.get_string("FNAM");
        if (const auto* racd = rec.find("RACD")) {
            if (racd->data.size() >= 48) {
                r.attribute_bonuses.strength = read_int32(racd, 0);
                r.attribute_bonuses.intelligence = read_int32(racd, 4);
                r.attribute_bonuses.willpower = read_int32(racd, 8);
                r.attribute_bonuses.agility = read_int32(racd, 12);
                r.attribute_bonuses.speed = read_int32(racd, 16);
                r.attribute_bonuses.endurance = read_int32(racd, 20);
                r.attribute_bonuses.personality = read_int32(racd, 24);
                r.attribute_bonuses.luck = read_int32(racd, 28);
                // Skill bonuses follow
            }
        }
        if (const auto* radt = rec.find("RADT")) {
            // TES3 RADT is 35 int32 values: 8 attribute bonuses followed by
            // the 27 hard-coded skill bonuses. Keep both semantic groups.
            if (radt->data.size() >= 140) {
                r.attribute_bonuses.strength = read_int32(radt, 0);
                r.attribute_bonuses.intelligence = read_int32(radt, 4);
                r.attribute_bonuses.willpower = read_int32(radt, 8);
                r.attribute_bonuses.agility = read_int32(radt, 12);
                r.attribute_bonuses.speed = read_int32(radt, 16);
                r.attribute_bonuses.endurance = read_int32(radt, 20);
                r.attribute_bonuses.personality = read_int32(radt, 24);
                r.attribute_bonuses.luck = read_int32(radt, 28);
                for (uint32_t skill = 0; skill < 27; ++skill)
                    r.skill_bonuses[skill] = read_int32(radt, 32 + skill * 4);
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
        FactionRecord f;
        f.editor_id = rec.get_string("NAME");
        f.display_name = rec.get_string("FNAM");
        for (const auto& sub : rec.subrecords) {
            if (sub.type == "RNAM") {
                FactionRank rank;
                rank.name = sub.as_string();
                f.ranks.push_back(std::move(rank));
            }
        }
        if (const auto* fadt = rec.find("FADT")) {
            if (fadt->data.size() >= 4) {
                f.flags = read_int32(fadt, 0);
                f.hidden = read_int32(fadt, 4);
            }
        }
        out.push_back(std::move(f));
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
