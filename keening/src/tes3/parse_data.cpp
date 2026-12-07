/**
 * @file keening/src/tes3/parse_data.cpp
 * @brief parse data.
 */

// TES3 domain parser (split from record_parser.cpp)
#include "keening/tes3/record_parser.hpp"
#include <cstring>

namespace keening::tes3 {

bool RecordParser::ingest_gmst(const ESMRecord& rec, std::vector<GMSTRecord>& out) {
        GMSTRecord g;
        g.editor_id = rec.get_string("NAME");
        if (!g.editor_id.empty()) {
            char kind = g.editor_id[0];
            if (kind == 's' || kind == 'S') {
                g.type = GMSTRecord::String;
                g.string_value = rec.get_string("STRV");
            } else if (kind == 'i' || kind == 'I') {
                g.type = GMSTRecord::Integer;
                if (const auto* intv = rec.find("INTV")) g.int_value = read_int32(intv, 0);
            } else {
                g.type = GMSTRecord::Float;
                if (const auto* fltv = rec.find("FLTV")) g.float_value = read_float(fltv, 0);
            }
        }
        out.push_back(std::move(g));
    return true;
}

bool RecordParser::parse_gmst(const ESMReader& reader, std::vector<GMSTRecord>& out) {
    for (const auto* r : reader.records_of_type("GMST")) {
        ingest_gmst(*r, out);
    }
    return true;
}

bool RecordParser::ingest_global(const ESMRecord& rec, std::vector<GlobalRecord>& out) {
        GlobalRecord g;
        g.editor_id = rec.get_string("NAME");
        if (const auto* type = rec.find("FNAM"); type && !type->data.empty())
            g.type = type->data.front();
        if (const auto* value = rec.find("FLTV"); value && value->data.size() >= 4) {
            if (g.type == 's') g.short_value = read_int16(value, 0);
            else if (g.type == 'l') g.integer_value = read_int32(value, 0);
            else g.value = read_float(value, 0);
        }
        out.push_back(std::move(g));
    return true;
}

bool RecordParser::parse_globals(const ESMReader& reader, std::vector<GlobalRecord>& out) {
    for (const auto* r : reader.records_of_type("GLOB")) {
        ingest_global(*r, out);
    }
    return true;
}

bool RecordParser::ingest_skill(const ESMRecord& rec, std::vector<SkillRecord>& out) {
        SkillRecord s;
        s.editor_id = rec.get_string("NAME");
        s.description = rec.get_string("DESC");
        if (const auto* ind = rec.find("INDX")) s.index = read_int32(ind, 0);
        if (const auto* skdt = rec.find("SKDT")) {
            if (skdt->data.size() >= 12) {
                s.attribute = read_int32(skdt, 0);
                s.specialization = read_int32(skdt, 4);
                s.progress = read_float(skdt, 8);
            }
        }
        out.push_back(std::move(s));
    return true;
}

bool RecordParser::parse_skills(const ESMReader& reader, std::vector<SkillRecord>& out) {
    for (const auto* r : reader.records_of_type("SKIL")) {
        ingest_skill(*r, out);
    }
    return true;
}

bool RecordParser::ingest_magic_effect(const ESMRecord& rec, std::vector<MagicEffectRecord>& out) {
        MagicEffectRecord m;
        m.editor_id = rec.get_string("NAME");
        m.display_name = rec.get_string("FNAM");
        m.description = rec.get_string("DESC");
        m.icon_path = rec.get_string("ITEX");
        m.particle_texture = rec.get_string("PTEX");
        m.cast_sound = rec.get_string("CSND"); m.bolt_sound = rec.get_string("BSND");
        m.hit_sound = rec.get_string("HSND"); m.area_sound = rec.get_string("ASND");
        m.casting_visual = rec.get_string("CVFX"); m.bolt_visual = rec.get_string("BVFX");
        m.hit_visual = rec.get_string("HVFX"); m.area_visual = rec.get_string("AVFX");
        if (const auto* ind = rec.find("INDX")) m.index = read_int32(ind, 0);
        if (const auto* medt = rec.find("MEDT")) {
            // TES3 MEDT is 36 bytes: school, base cost, flags, RGB, speed, size, size cap.
            if (medt->data.size() >= 36) {
                m.school = read_int32(medt, 0);
                m.base_cost = read_float(medt, 4);
                m.flags = read_int32(medt, 8);
                m.red = read_int32(medt, 12);
                m.green = read_int32(medt, 16);
                m.blue = read_int32(medt, 20);
                m.speed = read_float(medt, 24);
                m.size = read_float(medt, 28);
                m.size_cap = read_float(medt, 32);
            }
        }
        out.push_back(std::move(m));
    return true;
}

bool RecordParser::parse_magic_effects(const ESMReader& reader, std::vector<MagicEffectRecord>& out) {
    for (const auto* r : reader.records_of_type("MGEF")) {
        ingest_magic_effect(*r, out);
    }
    return true;
}

bool RecordParser::ingest_spell(const ESMRecord& rec, std::vector<SpellRecord>& out) {
        SpellRecord s;
        s.editor_id = rec.get_string("NAME");
        s.display_name = rec.get_string("FNAM");
        if (const auto* spdt = rec.find("SPDT")) {
            if (spdt->data.size() >= 12) {
                s.type = read_int32(spdt, 0);
                s.cost = read_int32(spdt, 4);
                s.flags = read_int32(spdt, 8);
            }
        }
        parse_spell_effects(rec, "ENAM", s.effects);
        out.push_back(std::move(s));
    return true;
}

bool RecordParser::parse_spells(const ESMReader& reader, std::vector<SpellRecord>& out) {
    for (const auto* r : reader.records_of_type("SPEL")) {
        ingest_spell(*r, out);
    }
    return true;
}

bool RecordParser::ingest_enchantment(const ESMRecord& rec, std::vector<EnchantmentRecord>& out) {
        EnchantmentRecord e;
        e.editor_id = rec.get_string("NAME");
        e.display_name = rec.get_string("FNAM");
        if (const auto* endt = rec.find("ENDT")) {
            if (endt->data.size() >= 16) {
                e.type = read_int32(endt, 0);
                e.cost = read_int32(endt, 4);
                e.charge = read_int32(endt, 8);
                e.flags = read_int32(endt, 12);
                e.auto_calc = read_int32(endt, 12);
                e.max_charge = 0;
            }
        }
        parse_spell_effects(rec, "ENAM", e.effects);
        out.push_back(std::move(e));
    return true;
}

bool RecordParser::parse_enchantments(const ESMReader& reader, std::vector<EnchantmentRecord>& out) {
    for (const auto* r : reader.records_of_type("ENCH")) {
        ingest_enchantment(*r, out);
    }
    return true;
}

void RecordParser::parse_spell_effects(const ESMRecord& rec, const char* sub_type,
                                       std::vector<SpellEffect>& effects) {
    // ENAM (SPEL/ENCH): 24 bytes
    //   uint16 effect_id, int8 skill, int8 attribute,
    //   uint32 range, area, duration, mag_min, mag_max
    for (const auto& sub : rec.subrecords) {
        if (sub.type != sub_type || sub.data.size() < 24) continue;
        SpellEffect e;
        e.effect_id      = static_cast<int32_t>(read_value<uint16_t>(&sub, 0));
        e.skill_id       = static_cast<int32_t>(static_cast<int8_t>(sub.data[2]));
        e.attribute_id   = static_cast<int32_t>(static_cast<int8_t>(sub.data[3]));
        e.range          = static_cast<int32_t>(read_value<uint32_t>(&sub, 4));
        e.area           = static_cast<int32_t>(read_value<uint32_t>(&sub, 8));
        e.duration       = static_cast<int32_t>(read_value<uint32_t>(&sub, 12));
        e.magnitude_min  = static_cast<int32_t>(read_value<uint32_t>(&sub, 16));
        e.magnitude_max  = static_cast<int32_t>(read_value<uint32_t>(&sub, 20));
        effects.push_back(e);
    }
}

} // namespace keening::tes3
