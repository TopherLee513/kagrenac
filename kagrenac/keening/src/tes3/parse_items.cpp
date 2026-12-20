/**
 * @file keening/src/tes3/parse_items.cpp
 * @brief parse items.
 */

// TES3 domain parser (split from record_parser.cpp)
#include "keening/tes3/record_parser.hpp"
#include <cstring>

namespace keening::tes3 {

bool RecordParser::ingest_weapon(const ESMRecord& rec, std::vector<WeaponRecord>& out) {
        WeaponRecord w;
        w.editor_id = rec.get_string("NAME");
        w.model_path = rec.get_string("MODL");
        w.texture_path = rec.get_string("ITEX");
        w.icon_path = rec.get_string("ITEX");
        w.enchantment_id = rec.get_string("ENAM");
        w.script_id = rec.get_string("SCRI");
        w.display_name = rec.get_string("FNAM");
        if (const auto* wpdt = rec.find("WPDT")) {
            if (wpdt->data.size() >= 32) {
                w.weight = read_float(wpdt, 0);
                w.value = static_cast<float>(read_int32(wpdt, 4));
                w.weapon_type = read_uint16(wpdt, 8);
                w.health = read_int16(wpdt, 10);
                w.speed = read_float(wpdt, 12);
                w.reach = read_float(wpdt, 16);
                w.enchantment = read_uint16(wpdt, 20);
                w.chop_min = read_uint8(wpdt, 22);
                w.chop_max = read_uint8(wpdt, 23);
                w.slash_min = read_uint8(wpdt, 24);
                w.slash_max = read_uint8(wpdt, 25);
                w.thrust_min = read_uint8(wpdt, 26);
                w.thrust_max = read_uint8(wpdt, 27);
                w.flags = read_uint32(wpdt, 28);
            }
        }
        out.push_back(std::move(w));
    return true;
}

bool RecordParser::parse_weapons(const ESMReader& reader, std::vector<WeaponRecord>& out) {
    for (const auto* r : reader.records_of_type("WEAP")) {
        ingest_weapon(*r, out);
    }
    return true;
}

bool RecordParser::ingest_armor(const ESMRecord& rec, std::vector<ArmorRecord>& out) {
        ArmorRecord a;
        a.editor_id = rec.get_string("NAME");
        a.model_path = rec.get_string("MODL");
        a.texture_path = rec.get_string("ITEX");
        a.icon_path = rec.get_string("ITEX");
        a.enchantment_id = rec.get_string("ENAM");
        a.script_id = rec.get_string("SCRI");
        a.display_name = rec.get_string("FNAM");
        if (const auto* aodt = rec.find("AODT")) {
            if (aodt->data.size() >= 24) {
                a.armor_type = read_int32(aodt, 0);
                a.weight = read_float(aodt, 4);
                a.value = static_cast<float>(read_int32(aodt, 8));
                a.health = read_int32(aodt, 12);
                a.enchantment = read_int32(aodt, 16);
                a.armor_value = read_int32(aodt, 20);
            }
        }
        ArmorRecord::BodyPart* armor_part = nullptr;
        for (const auto& sub : rec.subrecords) {
            if (sub.type == "INDX" && sub.data.size() >= 4) {
                a.body_parts.emplace_back();
                armor_part = &a.body_parts.back();
                armor_part->index = read_uint32(&sub, 0);
            } else if (armor_part && sub.type == "BNAM") {
                armor_part->male_model = sub.as_string();
            } else if (armor_part && sub.type == "CNAM") {
                armor_part->female_model = sub.as_string();
            }
        }
        if (!a.body_parts.empty()) a.body_part = static_cast<uint8_t>(a.body_parts.front().index);
        out.push_back(std::move(a));
    return true;
}

bool RecordParser::parse_armors(const ESMReader& reader, std::vector<ArmorRecord>& out) {
    for (const auto* r : reader.records_of_type("ARMO")) {
        ingest_armor(*r, out);
    }
    return true;
}

bool RecordParser::ingest_clothing(const ESMRecord& rec, std::vector<ClothingRecord>& out) {
        ClothingRecord c;
        c.editor_id = rec.get_string("NAME");
        c.model_path = rec.get_string("MODL");
        c.texture_path = rec.get_string("ITEX");
        c.icon_path = rec.get_string("ITEX");
        c.enchantment_id = rec.get_string("ENAM");
        c.script_id = rec.get_string("SCRI");
        c.display_name = rec.get_string("FNAM");
        if (const auto* ctdt = rec.find("CTDT")) {
            if (ctdt->data.size() >= 12) {
                c.clothing_type = read_int32(ctdt, 0);
                c.weight = read_float(ctdt, 4);
                c.value = static_cast<float>(read_int16(ctdt, 8));
                c.enchantment = read_int16(ctdt, 10);
            }
        }
        ClothingRecord::BodyPart* clothing_part = nullptr;
        for (const auto& sub : rec.subrecords) {
            if (sub.type == "INDX" && sub.data.size() >= 4) {
                c.body_parts.emplace_back();
                clothing_part = &c.body_parts.back();
                clothing_part->index = read_uint32(&sub, 0);
            } else if (clothing_part && sub.type == "BNAM") {
                clothing_part->male_model = sub.as_string();
            } else if (clothing_part && sub.type == "CNAM") {
                clothing_part->female_model = sub.as_string();
            }
        }
        if (!c.body_parts.empty()) c.body_part = static_cast<uint8_t>(c.body_parts.front().index);
        out.push_back(std::move(c));
    return true;
}

bool RecordParser::parse_clothings(const ESMReader& reader, std::vector<ClothingRecord>& out) {
    for (const auto* r : reader.records_of_type("CLOT")) {
        ingest_clothing(*r, out);
    }
    return true;
}

bool RecordParser::ingest_book(const ESMRecord& rec, std::vector<BookRecord>& out) {
        BookRecord b;
        b.editor_id = rec.get_string("NAME");
        b.model_path = rec.get_string("MODL");
        b.texture_path = rec.get_string("ITEX");
        b.enchantment_id = rec.get_string("ENAM");
        b.script_id = rec.get_string("SCRI");
        b.display_name = rec.get_string("FNAM");
        b.text = rec.get_string("TEXT");
        if (const auto* bkdt = rec.find("BKDT")) {
            if (bkdt->data.size() >= 20) {
                b.weight = read_float(bkdt, 0);
                b.value = static_cast<float>(read_int32(bkdt, 4));
                b.flags = read_uint32(bkdt, 8);
                b.skill_id = read_uint32(bkdt, 12);
                b.enchantment = read_uint32(bkdt, 16);
            }
        }
        out.push_back(std::move(b));
    return true;
}

bool RecordParser::parse_books(const ESMReader& reader, std::vector<BookRecord>& out) {
    for (const auto* r : reader.records_of_type("BOOK")) {
        ingest_book(*r, out);
    }
    return true;
}

bool RecordParser::ingest_alchemy(const ESMRecord& rec, std::vector<AlchemyRecord>& out) {
        AlchemyRecord a;
        a.editor_id = rec.get_string("NAME");
        a.model_path = rec.get_string("MODL");
        a.texture_path = rec.get_string("ITEX");
        a.script_id = rec.get_string("SCRI");
        a.display_name = rec.get_string("FNAM");
        if (const auto* aldt = rec.find("ALDT")) {
            if (aldt->data.size() >= 12) {
                a.weight = read_float(aldt, 0);
                a.value = static_cast<float>(read_int32(aldt, 4));
                a.flags = read_uint32(aldt, 8);
            }
        }
        for (const auto& sub : rec.subrecords) {
            if (sub.type != "ENAM" || sub.data.size() < 8) continue;
            AlchemyEffect e;
            e.effect_id = read_value<uint32_t>(&sub, 0);
            if (sub.data.size() >= 16) {
                e.magnitude = sub.data[14];
                e.duration = sub.data[15];
            }
            a.effects.push_back(e);
        }
        out.push_back(std::move(a));
    return true;
}

bool RecordParser::parse_alchemies(const ESMReader& reader, std::vector<AlchemyRecord>& out) {
    for (const auto* r : reader.records_of_type("ALCH")) {
        ingest_alchemy(*r, out);
    }
    return true;
}

bool RecordParser::ingest_ingredient(const ESMRecord& rec, std::vector<IngredientRecord>& out) {
        IngredientRecord a;
        a.editor_id = rec.get_string("NAME");
        a.model_path = rec.get_string("MODL");
        a.texture_path = rec.get_string("ITEX");
        a.script_id = rec.get_string("SCRI");
        a.display_name = rec.get_string("FNAM");
        if (const auto* irdt = rec.find("IRDT")) {
            if (irdt->data.size() >= 8) {
                a.weight = read_float(irdt, 0);
                a.value = static_cast<float>(read_int32(irdt, 4));
            }
        }
        for (const auto& sub : rec.subrecords) {
            if (sub.type != "ENAM" || sub.data.size() < 8) continue;
            AlchemyEffect e;
            e.effect_id = read_value<uint32_t>(&sub, 0);
            if (sub.data.size() >= 16) {
                e.magnitude = sub.data[14];
                e.duration = sub.data[15];
            }
            a.effects.push_back(e);
        }
        out.push_back(std::move(a));
    return true;
}

bool RecordParser::parse_ingredients(const ESMReader& reader, std::vector<IngredientRecord>& out) {
    for (const auto* r : reader.records_of_type("INGR")) {
        ingest_ingredient(*r, out);
    }
    return true;
}

bool RecordParser::ingest_misc(const ESMRecord& rec, std::vector<MiscRecord>& out) {
        MiscRecord m;
        m.editor_id = rec.get_string("NAME");
        m.model_path = rec.get_string("MODL");
        m.texture_path = rec.get_string("ITEX");
        m.script_id = rec.get_string("SCRI");
        m.display_name = rec.get_string("FNAM");
        if (const auto* mcdt = rec.find("MCDT")) {
            if (mcdt->data.size() >= 12) {
                m.weight = read_float(mcdt, 0);
                m.value = static_cast<float>(read_int32(mcdt, 4));
                m.flags = read_uint32(mcdt, 8);
            }
        }
        out.push_back(std::move(m));
    return true;
}

bool RecordParser::parse_misc(const ESMReader& reader, std::vector<MiscRecord>& out) {
    for (const auto* r : reader.records_of_type("MISC")) {
        ingest_misc(*r, out);
    }
    return true;
}

bool RecordParser::ingest_key(const ESMRecord& rec, std::vector<KeyRecord>& out) {
        KeyRecord k;
        k.editor_id = rec.get_string("NAME");
        k.model_path = rec.get_string("MODL");
        k.texture_path = rec.get_string("ITEX");
        k.script_id = rec.get_string("SCRI");
        k.display_name = rec.get_string("FNAM");
        if (const auto* data = rec.find("DATA")) {
            if (data->data.size() >= 12) {
                k.weight = read_float(data, 0);
                k.value = read_float(data, 4);
                k.flags = read_uint32(data, 8);
            }
        }
        out.push_back(std::move(k));
    return true;
}

bool RecordParser::parse_keys(const ESMReader& reader, std::vector<KeyRecord>& out) {
    for (const auto* r : reader.records_of_type("KEY")) {
        ingest_key(*r, out);
    }
    return true;
}

bool RecordParser::ingest_apparatus(const ESMRecord& rec, std::vector<ApparatusRecord>& out) {
        ApparatusRecord a;
        a.editor_id = rec.get_string("NAME");
        a.model_path = rec.get_string("MODL");
        a.icon_path = rec.get_string("ITEX");
        a.display_name = rec.get_string("FNAM");
        a.script_id = rec.get_string("SCRI");
        if (const auto* aadt = rec.find("AADT")) {
            if (aadt->data.size() >= 16) {
                a.type = read_uint32(aadt, 0);
                a.quality = read_float(aadt, 4);
                a.weight = read_float(aadt, 8);
                a.value = static_cast<float>(read_int32(aadt, 12));
            }
        }
        out.push_back(std::move(a));
    return true;
}

bool RecordParser::parse_apparatuses(const ESMReader& reader, std::vector<ApparatusRecord>& out) {
    for (const auto* r : reader.records_of_type("APPA")) {
        ingest_apparatus(*r, out);
    }
    return true;
}

bool RecordParser::ingest_repair(const ESMRecord& rec, std::vector<RepairItemRecord>& out) {
        RepairItemRecord a;
        a.editor_id = rec.get_string("NAME");
        a.model_path = rec.get_string("MODL");
        a.icon_path = rec.get_string("ITEX");
        a.display_name = rec.get_string("FNAM");
        a.script_id = rec.get_string("SCRI");
        if (const auto* ridt = rec.find("RIDT")) {
            if (ridt->data.size() >= 16) {
                a.weight = read_float(ridt, 0);
                a.value = static_cast<float>(read_int32(ridt, 4));
                a.uses = read_uint32(ridt, 8);
                a.quality = read_float(ridt, 12);
            }
        }
        out.push_back(std::move(a));
    return true;
}

bool RecordParser::parse_repair_items(const ESMReader& reader, std::vector<RepairItemRecord>& out) {
    for (const auto* r : reader.records_of_type("REPA")) {
        ingest_repair(*r, out);
    }
    return true;
}

bool RecordParser::ingest_lockpick(const ESMRecord& rec, std::vector<LockpickRecord>& out) {
        LockpickRecord a;
        a.editor_id = rec.get_string("NAME");
        a.model_path = rec.get_string("MODL");
        a.icon_path = rec.get_string("ITEX");
        a.display_name = rec.get_string("FNAM");
        a.script_id = rec.get_string("SCRI");
        if (const auto* lkdt = rec.find("LKDT")) {
            if (lkdt->data.size() >= 16) {
                a.weight = read_float(lkdt, 0);
                a.value = static_cast<float>(read_int32(lkdt, 4));
                a.quality = read_float(lkdt, 8);
                a.uses = read_uint32(lkdt, 12);
            }
        }
        out.push_back(std::move(a));
    return true;
}

bool RecordParser::parse_lockpicks(const ESMReader& reader, std::vector<LockpickRecord>& out) {
    for (const auto* r : reader.records_of_type("LOCK")) {
        ingest_lockpick(*r, out);
    }
    return true;
}

bool RecordParser::ingest_probe(const ESMRecord& rec, std::vector<ProbeRecord>& out) {
        ProbeRecord a;
        a.editor_id = rec.get_string("NAME");
        a.model_path = rec.get_string("MODL");
        a.icon_path = rec.get_string("ITEX");
        a.display_name = rec.get_string("FNAM");
        a.script_id = rec.get_string("SCRI");
        if (const auto* pbdt = rec.find("PBDT")) {
            if (pbdt->data.size() >= 16) {
                a.weight = read_float(pbdt, 0);
                a.value = static_cast<float>(read_int32(pbdt, 4));
                a.quality = read_float(pbdt, 8);
                a.uses = read_uint32(pbdt, 12);
            }
        }
        out.push_back(std::move(a));
    return true;
}

bool RecordParser::parse_probes(const ESMReader& reader, std::vector<ProbeRecord>& out) {
    for (const auto* r : reader.records_of_type("PROB")) {
        ingest_probe(*r, out);
    }
    return true;
}

} // namespace keening::tes3
