/**
 * @file keening/src/tes4/parse_extended.cpp
 * @brief parse extended.
 */

// keening/src/tes4/parse_extended.cpp
// Additional TES4 ingest handlers (actors, items, dialogue, scripts, audio, …)
#include "keening/tes4/record_parser.hpp"
#include <algorithm>
#include <cstring>
#include <limits>

namespace keening::tes4 {

namespace {

void read_cnto_pairs(const ESMRecord& rec, std::vector<std::pair<FormID, int32_t>>& out) {
    for (const auto& sub : rec.subrecords) {
        if (sub.type != "CNTO" || sub.data.size() < 8) continue;
        FormID id = RecordParser::read_formid(&sub, 0);
        int32_t count = RecordParser::read_int32(&sub, 4);
        out.emplace_back(id, count);
    }
}


// Best-effort NPDT-style attribute block (Oblivion varies; take what fits).
void read_attributes(const SubRecord* sub, Attributes& a) {
    if (!sub || sub->data.size() < 4) return;
    // Common layout: level, then stats as int32s where present
    a.level = RecordParser::read_int32(sub, 0);
    if (sub->data.size() >= 16) {
        a.strength = RecordParser::read_int32(sub, 4);
        a.intelligence = RecordParser::read_int32(sub, 8);
        a.willpower = RecordParser::read_int32(sub, 12);
    }
    if (sub->data.size() >= 32) {
        a.agility = RecordParser::read_int32(sub, 16);
        a.speed = RecordParser::read_int32(sub, 20);
        a.endurance = RecordParser::read_int32(sub, 24);
        a.personality = RecordParser::read_int32(sub, 28);
    }
    if (sub->data.size() >= 52) {
        a.luck = RecordParser::read_int32(sub, 32);
        a.health = RecordParser::read_int32(sub, 36);
        a.magicka = RecordParser::read_int32(sub, 40);
        a.fatigue = RecordParser::read_int32(sub, 44);
        a.gold = RecordParser::read_int32(sub, 48);
    }
}

} // namespace

// ─── Pathgrids / LTEX ───────────────────────────────────────────────────────

bool RecordParser::ingest_pathgrid(const ESMRecord& rec, std::vector<PathgridRecord>& out) {
    PathgridRecord p;
    p.form_id = rec.form_id;
    if (const auto* data = rec.find("DATA")) {
        if (data->data.size() >= 12) {
            p.grid_x = read_int16(data, 0);
            p.grid_y = read_int16(data, 2);
            p.width = read_int32(data, 4);
            p.height = read_int32(data, 8);
        }
    }
    for (const auto& sub : rec.subrecords) {
        if (sub.type == "PGRP" && sub.data.size() >= 16) {
            PathgridRecord::PathPoint pt;
            pt.position = read_vector3(&sub, 0);
            pt.connections = read_uint32(&sub, 12);
            if (sub.data.size() >= 18) pt.flags = read_uint16(&sub, 16);
            p.points.push_back(pt);
        } else if (sub.type == "PGRC" && sub.data.size() >= 4) {
            for (size_t off = 0; off + 4 <= sub.data.size(); off += 4)
                p.edges.push_back(read_uint32(&sub, off));
        }
    }
    out.push_back(std::move(p));
    return true;
}

bool RecordParser::parse_pathgrids(const ESMReader& reader, std::vector<PathgridRecord>& out) {
    for (const auto* r : reader.records_of_type("PGRD"))
        ingest_pathgrid(*r, out);
    return true;
}

bool RecordParser::ingest_navmesh(const ESMRecord& rec, std::vector<NavmeshRecord>& out) {
    NavmeshRecord navmesh;
    navmesh.form_id = rec.form_id;
    navmesh.editor_id = rec.get_string("EDID");
    if (const auto* data = rec.find("DATA"); data && data->data.size() >= 24) {
        navmesh.cell_id = read_formid(data, 0);
        navmesh.declared_vertex_count = read_uint32(data, 4);
        navmesh.declared_triangle_count = read_uint32(data, 8);
        navmesh.declared_external_connection_count = read_uint32(data, 12);
        navmesh.declared_cover_count = read_uint32(data, 16);
        navmesh.declared_door_count = read_uint32(data, 20);
    }

    for (const auto& sub : rec.subrecords) {
        if (sub.type == "NVVX") {
            const size_t count = std::min<size_t>(navmesh.declared_vertex_count, sub.data.size() / 12);
            navmesh.vertices.reserve(count);
            for (size_t i = 0; i < count; ++i)
                navmesh.vertices.push_back(read_vector3(&sub, i * 12));
        } else if (sub.type == "NVTR") {
            const size_t count = std::min<size_t>(navmesh.declared_triangle_count, sub.data.size() / 16);
            navmesh.triangles.reserve(count);
            for (size_t i = 0; i < count; ++i) {
                const size_t offset = i * 16;
                NavmeshRecord::Triangle triangle;
                for (size_t j = 0; j < 3; ++j)
                    triangle.vertices[j] = static_cast<int16_t>(read_uint16(&sub, offset + j * 2));
                for (size_t j = 0; j < 3; ++j)
                    triangle.edge_neighbors[j] = static_cast<int16_t>(read_uint16(&sub, offset + 6 + j * 2));
                triangle.flags = read_uint32(&sub, offset + 12);
                navmesh.triangles.push_back(triangle);
            }
        } else if (sub.type == "NVCA") {
            const size_t count = std::min<size_t>(navmesh.declared_cover_count, sub.data.size() / 2);
            navmesh.cover_data.reserve(count);
            for (size_t i = 0; i < count; ++i)
                navmesh.cover_data.push_back(static_cast<int16_t>(read_uint16(&sub, i * 2)));
        } else if (sub.type == "NVDP") {
            const size_t count = std::min<size_t>(navmesh.declared_door_count, sub.data.size() / 8);
            navmesh.doors.reserve(count);
            for (size_t i = 0; i < count; ++i) {
                const size_t offset = i * 8;
                NavmeshRecord::Door door;
                door.reference_id = read_formid(&sub, offset);
                door.data = read_uint16(&sub, offset + 4);
                door.unused = {sub.data[offset + 6], sub.data[offset + 7]};
                navmesh.doors.push_back(door);
            }
        } else if (sub.type == "NVEX") {
            const size_t count = std::min<size_t>(navmesh.declared_external_connection_count, sub.data.size() / 10);
            navmesh.external_connections.reserve(count);
            for (size_t i = 0; i < count; ++i) {
                const size_t offset = i * 10;
                NavmeshRecord::ExternalConnection connection;
                std::copy_n(sub.data.begin() + static_cast<std::ptrdiff_t>(offset), 4, connection.unknown.begin());
                connection.navmesh_id = read_formid(&sub, offset + 4);
                connection.triangle = read_uint16(&sub, offset + 8);
                navmesh.external_connections.push_back(connection);
            }
        } else if (sub.type == "NVGD") {
            navmesh.unknown_grid_data = sub.data;
        }
    }
    out.push_back(std::move(navmesh));
    return true;
}

bool RecordParser::ingest_idle_animation(const ESMRecord& rec,
                                         std::vector<IdleAnimationRecord>& out) {
    IdleAnimationRecord idle;
    idle.form_id = rec.form_id;
    idle.editor_id = rec.get_string("EDID");
    idle.model_path = rec.get_string("MODL");
    if (const auto* data = rec.find("DATA"); data && data->data.size() >= 7) {
        idle.animation_group = data->data[0];
        idle.looping_min = data->data[1];
        idle.looping_max = data->data[2];
        idle.replay_delay = static_cast<int16_t>(read_uint16(data, 4));
        idle.flags = data->data[6];
    }
    if (const auto* related = rec.find("ANAM"); related && related->data.size() >= 8) {
        idle.parent_idle_id = read_formid(related, 0);
        idle.previous_sibling_idle_id = read_formid(related, 4);
    }
    for (const auto& sub : rec.subrecords) {
        if (sub.type == "CTDA") idle.conditions.push_back(sub.data);
        else if (sub.type == "MODB" || sub.type == "MODT" || sub.type == "MODS" ||
                 sub.type == "MODD")
            idle.model_metadata[sub.type] = sub.data;
    }
    out.push_back(std::move(idle));
    return true;
}

bool RecordParser::ingest_note(const ESMRecord& rec, std::vector<NoteRecord>& out) {
    NoteRecord note;
    note.form_id = rec.form_id;
    note.editor_id = rec.get_string("EDID");
    note.display_name = rec.get_string("FULL");
    note.model_path = rec.get_string("MODL");
    note.icon_path = rec.get_string("ICON");
    note.small_icon_path = rec.get_string("MICO");
    if (const auto* data = rec.find("DATA"); data && !data->data.empty())
        note.note_type = data->data[0];
    for (const auto& sub : rec.subrecords) {
        if (sub.type == "ONAM" && sub.data.size() >= 4)
            note.quest_ids.push_back(read_formid(&sub));
        else if (sub.type == "XNAM")
            note.texture_path = read_string(&sub);
        else if (sub.type == "TNAM") {
            note.text_or_topic_data = sub.data;
        } else if (sub.type == "SNAM" && sub.data.size() >= 4)
            note.sound_or_npc_id = read_formid(&sub);
        else if (sub.type == "YNAM" && sub.data.size() >= 4)
            note.pickup_sound_id = read_formid(&sub);
        else if (sub.type == "ZNAM" && sub.data.size() >= 4)
            note.drop_sound_id = read_formid(&sub);
    }
    out.push_back(std::move(note));
    return true;
}

bool RecordParser::ingest_terminal(const ESMRecord& rec, std::vector<TerminalRecord>& out) {
    TerminalRecord terminal;
    terminal.form_id = rec.form_id;
    terminal.editor_id = rec.get_string("EDID");
    terminal.display_name = rec.get_string("FULL");
    terminal.description = rec.get_string("DESC");
    terminal.model_path = rec.get_string("MODL");
    TerminalMenuItem* current_menu = nullptr;
    const auto ensure_menu = [&]() -> TerminalMenuItem& {
        if (!current_menu) {
            terminal.menu_items.emplace_back();
            current_menu = &terminal.menu_items.back();
        }
        return *current_menu;
    };
    for (const auto& sub : rec.subrecords) {
        if (sub.type == "SCRI" && sub.data.size() >= 4)
            terminal.script_id = read_formid(&sub);
        else if (sub.type == "SNAM" && sub.data.size() >= 4)
            terminal.looping_sound_id = read_formid(&sub);
        else if (sub.type == "PNAM" && sub.data.size() >= 4)
            terminal.password_note_id = read_formid(&sub);
        else if (sub.type == "DNAM" && sub.data.size() >= 3) {
            terminal.hacking_difficulty = sub.data[0];
            terminal.flags = sub.data[1];
            terminal.server_type = sub.data[2];
        } else if (sub.type == "MODB" || sub.type == "MODT" || sub.type == "MODS" ||
                   sub.type == "MODD")
            terminal.model_metadata[sub.type] = sub.data;
        else if (sub.type == "ITXT") {
            terminal.menu_items.emplace_back();
            current_menu = &terminal.menu_items.back();
            current_menu->text = read_string(&sub);
        } else if (sub.type == "RNAM")
            ensure_menu().result_text = read_string(&sub);
        else if (sub.type == "ANAM") {
            auto& menu = ensure_menu();
            if (!sub.data.empty()) menu.flags = sub.data[0];
        } else if (sub.type == "INAM" && sub.data.size() >= 4)
            ensure_menu().display_note_id = read_formid(&sub);
        else if (sub.type == "TNAM" && sub.data.size() >= 4)
            ensure_menu().submenu_id = read_formid(&sub);
        else if (sub.type == "CTDA") {
            if (current_menu) current_menu->conditions.push_back(sub.data);
            else terminal.unassociated_conditions.push_back(sub.data);
        } else if (sub.type == "SCHR" || sub.type == "SCDA" || sub.type == "SCTX" ||
                   sub.type == "SLSD" || sub.type == "SCVR" || sub.type == "SCRO")
            ensure_menu().script_subrecords.emplace_back(sub.type, sub.data);
    }
    out.push_back(std::move(terminal));
    return true;
}

bool RecordParser::ingest_idle_marker(const ESMRecord& rec, std::vector<IdleMarkerRecord>& out) {
    IdleMarkerRecord marker;
    marker.form_id = rec.form_id;
    marker.editor_id = rec.get_string("EDID");
    for (const auto& sub : rec.subrecords) {
        if (sub.type == "OBND")
            marker.object_bounds_data = sub.data;
        else if (sub.type == "IDLF" && !sub.data.empty())
            marker.flags = sub.data[0];
        else if (sub.type == "IDLC") {
            marker.animation_count_data = sub.data;
            if (!sub.data.empty()) marker.declared_animation_count = sub.data[0];
        } else if (sub.type == "IDLT" && sub.data.size() >= 4) {
            marker.idle_timer_setting = read_float(&sub);
        } else if (sub.type == "IDLA") {
            marker.raw_animation_blocks.push_back(sub.data);
            for (size_t offset = 0; offset + 4 <= sub.data.size(); offset += 4)
                marker.animation_ids.push_back(read_formid(&sub, offset));
        }
    }
    out.push_back(std::move(marker));
    return true;
}

bool RecordParser::ingest_actor_value_info(const ESMRecord& rec,
                                           std::vector<ActorValueInfoRecord>& out) {
    ActorValueInfoRecord value;
    value.form_id = rec.form_id;
    value.editor_id = rec.get_string("EDID");
    value.display_name = rec.get_string("FULL");
    value.description = rec.get_string("DESC");
    value.icon_path = rec.get_string("ICON");
    value.small_icon_path = rec.get_string("MICO");
    value.short_name = rec.get_string("ANAM");
    out.push_back(std::move(value));
    return true;
}

bool RecordParser::ingest_voice_type(const ESMRecord& rec, std::vector<VoiceTypeRecord>& out) {
    VoiceTypeRecord voice;
    voice.form_id = rec.form_id;
    voice.editor_id = rec.get_string("EDID");
    if (const auto* flags = rec.find("DNAM"); flags && !flags->data.empty())
        voice.flags = flags->data[0];
    out.push_back(std::move(voice));
    return true;
}

bool RecordParser::ingest_animated_object(const ESMRecord& rec,
                                         std::vector<AnimatedObjectRecord>& out) {
    AnimatedObjectRecord object;
    object.form_id = rec.form_id;
    object.editor_id = rec.get_string("EDID");
    object.model_path = rec.get_string("MODL");
    if (const auto* data = rec.find("DATA"); data && data->data.size() >= 4)
        object.idle_animation_id = read_formid(data);
    for (const auto& sub : rec.subrecords) {
        if (sub.type == "MODB" || sub.type == "MODT" || sub.type == "MODS" ||
            sub.type == "MODD")
            object.model_metadata[sub.type] = sub.data;
    }
    out.push_back(std::move(object));
    return true;
}

bool RecordParser::ingest_ltex(const ESMRecord& rec, std::vector<LtexRecord>& out) {
    LtexRecord l;
    l.form_id = rec.form_id;
    l.editor_id = rec.get_string("EDID");
    l.texture_path = rec.get_string("ICON");
    if (const auto* texture_set = rec.find("TNAM"); texture_set && texture_set->data.size() >= 4)
        l.texture_set_id = read_formid(texture_set);
    if (const auto* data = rec.find("DATA")) {
        if (data->data.size() >= 4) l.flags = read_uint32(data, 0);
    }
    l.has_texture = l.texture_path.empty() && l.texture_set_id == 0 ? 0u : 1u;
    out.push_back(std::move(l));
    return true;
}

bool RecordParser::parse_ltex(const ESMReader& reader, std::vector<LtexRecord>& out) {
    for (const auto* r : reader.records_of_type("LTEX"))
        ingest_ltex(*r, out);
    return true;
}

// ─── Extra items ────────────────────────────────────────────────────────────

bool RecordParser::ingest_alchemy(const ESMRecord& rec, std::vector<AlchemyRecord>& out,
                                  GameId game_id) {
    AlchemyRecord a;
    a.form_id = rec.form_id;
    a.editor_id = rec.get_string("EDID");
    a.model_path = rec.get_string("MODL");
    a.display_name = rec.get_string("FULL");
    a.icon_path = rec.get_string("ICON");
    a.small_icon_path = rec.get_string("MICO");
    a.script_id = read_script_id(rec);
    if (const auto* data = rec.find("DATA")) {
        if (data->data.size() >= 4) a.weight = read_float(data, 0);
    }
    if (const auto* enit = rec.find("ENIT")) {
        if (enit->data.size() >= 4) a.value = read_int32(enit, 0);
        if (enit->data.size() >= 5) a.flags = enit->data[4];
        // Fallout extends ENIT after the shared value/flags prefix.
        if ((game_id == GameId::Fo3 || game_id == GameId::Fnv) && enit->data.size() >= 20) {
            a.withdrawal_effect_id = read_formid(enit, 8);
            a.addiction_chance = read_float(enit, 12);
            a.consume_sound_id = read_formid(enit, 16);
        }
    }
    for (const auto& sub : rec.subrecords) {
        if (sub.type == "ETYP" && sub.data.size() >= 4)
            a.equipment_type = read_uint32(&sub, 0);
        else if (sub.type == "YNAM" && sub.data.size() >= 4)
            a.pickup_sound_id = read_formid(&sub);
        else if (sub.type == "ZNAM" && sub.data.size() >= 4)
            a.drop_sound_id = read_formid(&sub);
        else if (sub.type == "EFID" && sub.data.size() >= 4)
            a.effects.push_back({read_formid(&sub), {}, {}});
        else if (sub.type == "EFIT" && !a.effects.empty())
            a.effects.back().data = sub.data;
        else if (sub.type == "CTDA" && !a.effects.empty())
            a.effects.back().conditions.push_back(sub.data);
    }
    out.push_back(std::move(a));
    return true;
}

bool RecordParser::parse_alchemies(const ESMReader& reader, std::vector<AlchemyRecord>& out) {
    for (const auto* r : reader.records_of_type("ALCH"))
        ingest_alchemy(*r, out, reader.game_id());
    return true;
}

bool RecordParser::ingest_ingredient(const ESMRecord& rec, std::vector<IngredientRecord>& out) {
    IngredientRecord a;
    a.form_id = rec.form_id;
    a.editor_id = rec.get_string("EDID");
    a.model_path = rec.get_string("MODL");
    a.display_name = rec.get_string("FULL");
    a.icon_path = rec.get_string("ICON");
    a.script_id = read_script_id(rec);
    if (const auto* data = rec.find("DATA")) {
        if (data->data.size() >= 4) a.weight = read_float(data, 0);
    }
    if (const auto* enit = rec.find("ENIT")) {
        if (enit->data.size() >= 4) a.value = read_int32(enit, 0);
        if (enit->data.size() >= 5) a.flags = enit->data[4];
        if (enit->data.size() > 8)
            a.extended_enit_data.assign(enit->data.begin() + 8, enit->data.end());
    }
    for (const auto& sub : rec.subrecords) {
        if (sub.type == "YNAM" && sub.data.size() >= 4)
            a.pickup_sound_id = read_formid(&sub);
        else if (sub.type == "ZNAM" && sub.data.size() >= 4)
            a.drop_sound_id = read_formid(&sub);
        else if (sub.type == "EFID" && sub.data.size() >= 4)
            a.effects.push_back({read_formid(&sub), {}, {}});
        else if (sub.type == "EFIT" && !a.effects.empty())
            a.effects.back().data = sub.data;
        else if (sub.type == "CTDA" && !a.effects.empty())
            a.effects.back().conditions.push_back(sub.data);
    }
    out.push_back(std::move(a));
    return true;
}

bool RecordParser::parse_ingredients(const ESMReader& reader, std::vector<IngredientRecord>& out) {
    for (const auto* r : reader.records_of_type("INGR"))
        ingest_ingredient(*r, out);
    return true;
}

bool RecordParser::ingest_misc(const ESMRecord& rec, std::vector<MiscRecord>& out) {
    MiscRecord m;
    m.form_id = rec.form_id;
    m.editor_id = rec.get_string("EDID");
    m.model_path = rec.get_string("MODL");
    m.display_name = rec.get_string("FULL");
    m.icon_path = rec.get_string("ICON");
    m.script_id = read_script_id(rec);
    if (const auto* data = rec.find("DATA")) {
        // TES4-family MISC uses value followed by weight. The older parser
        // treated this like a Morrowind item block, swapping the fields and
        // requiring four bytes that are not present in the TES4 payload.
        if (data->data.size() >= 8) {
            m.value = static_cast<float>(read_int32(data, 0));
            m.weight = read_float(data, 4);
        }
    }
    out.push_back(std::move(m));
    return true;
}

bool RecordParser::parse_misc(const ESMReader& reader, std::vector<MiscRecord>& out) {
    for (const auto* r : reader.records_of_type("MISC"))
        ingest_misc(*r, out);
    return true;
}

bool RecordParser::ingest_leveled_list(const ESMRecord& rec,
                                      std::vector<LeveledListRecord>& out,
                                      GameId game_id) {
    LeveledListRecord list;
    list.form_id = rec.form_id;
    list.record_type = rec.type;
    list.editor_id = rec.get_string("EDID");
    if (rec.type == "LVLC") list.kind = LeveledListRecord::Kind::Creature;
    else if (rec.type == "LVLN") list.kind = LeveledListRecord::Kind::Npc;
    else if (rec.type == "LVSP") list.kind = LeveledListRecord::Kind::Spell;
    else list.kind = LeveledListRecord::Kind::Item;

    if (const auto* chance = rec.find("LVLD"); chance && !chance->data.empty()) {
        list.chance_none = chance->data[0];
        // Oblivion's legacy encoding stores Calculate From All Levels in the
        // high bit of LVLD; later TES4-family files carry list flags in LVLF.
        if (game_id == GameId::Tes4 && (list.chance_none & 0x80u) != 0) {
            list.chance_none &= 0x7fu;
            list.flags |= 0x01u;
        }
    }
    if (const auto* flags = rec.find("LVLF"); flags && !flags->data.empty())
        list.flags = static_cast<uint8_t>(list.flags | flags->data[0]);
    if (const auto* global = rec.find("LVLG"); global && global->data.size() >= 4)
        list.chance_global_id = read_formid(global);
    if (const auto* script = rec.find("SCRI"); script && script->data.size() >= 4)
        list.script_id = read_formid(script);
    if (const auto* templ = rec.find("TNAM"); templ && templ->data.size() >= 4)
        list.template_id = read_formid(templ);

    for (const auto& sub : rec.subrecords) {
        if (sub.type != "LVLO" || sub.data.size() < 8) continue;
        LeveledListEntry entry;
        entry.level = read_int16(&sub, 0);
        entry.form_id = read_formid(&sub, 4);
        // Oblivion's legacy 8-byte LVLO omits count, which defaults to one.
        if (sub.data.size() >= 10)
            entry.count = read_int16(&sub, 8);
        list.entries.push_back(entry);
    }

    out.push_back(std::move(list));
    return true;
}

bool RecordParser::parse_leveled_lists(const ESMReader& reader,
                                      std::vector<LeveledListRecord>& out) {
    for (const auto& record : reader.get_records()) {
        if (record.type == "LVLC" || record.type == "LVLI" ||
            record.type == "LVLN" || record.type == "LVSP")
            ingest_leveled_list(record, out, reader.game_id());
    }
    return true;
}

// ─── Actors / character defs ────────────────────────────────────────────────

bool RecordParser::ingest_armor_addon(const ESMRecord& rec,
                                      std::vector<ArmorAddonRecord>& out) {
    ArmorAddonRecord addon;
    addon.form_id = rec.form_id;
    addon.editor_id = rec.get_string("EDID");
    addon.display_name = rec.get_string("FULL");
    addon.male_biped_model_path = rec.get_string("MODL");
    addon.male_world_model_path = rec.get_string("MOD2");
    addon.female_biped_model_path = rec.get_string("MOD3");
    addon.female_world_model_path = rec.get_string("MOD4");
    addon.male_icon_path = rec.get_string("ICON");
    addon.male_message_icon_path = rec.get_string("MICO");
    addon.female_icon_path = rec.get_string("ICO2");
    addon.female_message_icon_path = rec.get_string("MIC2");
    if (const auto* bmdt = rec.find("BMDT")) {
        if (bmdt->data.size() >= 4) addon.biped_flags = read_uint32(bmdt, 0);
        if (bmdt->data.size() >= 5) addon.general_flags = read_uint8(bmdt, 4);
    }
    if (const auto* etyp = rec.find("ETYP"); etyp && etyp->data.size() >= 4)
        addon.equipment_type = read_int32(etyp, 0);
    if (const auto* data = rec.find("DATA")) addon.data = data->data;
    if (const auto* dnam = rec.find("DNAM")) {
        if (dnam->data.size() >= 2)
            addon.armor_rating = static_cast<float>(read_int16(dnam, 0)) / 100.0f;
        if (dnam->data.size() >= 4) addon.flags = read_uint16(dnam, 2);
        if (dnam->data.size() > 4)
            addon.extended_dnam.assign(dnam->data.begin() + 4, dnam->data.end());
        else if (dnam->data.size() < 4)
            addon.extended_dnam = dnam->data;
    }
    out.push_back(std::move(addon));
    return true;
}

bool RecordParser::ingest_eyes(const ESMRecord& rec, std::vector<EyesRecord>& out) {
    EyesRecord eyes;
    eyes.form_id = rec.form_id;
    eyes.editor_id = rec.get_string("EDID");
    eyes.display_name = rec.get_string("FULL");
    eyes.texture_path = rec.get_string("ICON");
    if (const auto* data = rec.find("DATA"); data && !data->data.empty())
        eyes.flags = read_uint8(data, 0);
    out.push_back(std::move(eyes));
    return true;
}

bool RecordParser::ingest_head_part(const ESMRecord& rec, std::vector<HeadPartRecord>& out) {
    HeadPartRecord part;
    part.form_id = rec.form_id;
    part.editor_id = rec.get_string("EDID");
    part.display_name = rec.get_string("FULL");
    part.model_path = rec.get_string("MODL");
    if (const auto* data = rec.find("DATA"); data && !data->data.empty())
        part.flags = read_uint8(data, 0);
    for (const auto& sub : rec.subrecords) {
        if (sub.type == "HNAM" && sub.data.size() >= 4)
            part.extra_parts.push_back(read_formid(&sub));
        else if (sub.type == "MODB" || sub.type == "MODT" || sub.type == "MODS" ||
                 sub.type == "MODD")
            part.model_metadata[sub.type] = sub.data;
    }
    out.push_back(std::move(part));
    return true;
}

bool RecordParser::ingest_body_part_data(const ESMRecord& rec,
                                         std::vector<BodyPartDataRecord>& out) {
    constexpr size_t kBpnDataSize = 84;
    BodyPartDataRecord record;
    record.form_id = rec.form_id;
    record.editor_id = rec.get_string("EDID");
    record.model_path = rec.get_string("MODL");

    size_t current_part = std::numeric_limits<size_t>::max();
    bool current_has_bpn_data = false;
    auto ensure_current_part = [&]() -> BodyPartDefinition& {
        if (current_part == std::numeric_limits<size_t>::max()) {
            record.parts.emplace_back();
            current_part = record.parts.size() - 1;
        }
        return record.parts[current_part];
    };

    for (const auto& sub : rec.subrecords) {
        if (sub.type == "RAGA" && sub.data.size() >= 4) {
            record.ragdoll_id = read_formid(&sub);
        } else if (sub.type == "MODB" || sub.type == "MODT" || sub.type == "MODS" ||
                   sub.type == "MODD") {
            record.model_metadata[sub.type] = sub.data;
        } else if (sub.type == "BPTN") {
            record.parts.emplace_back();
            current_part = record.parts.size() - 1;
            current_has_bpn_data = false;
            record.parts[current_part].name = read_string(&sub);
        } else if (sub.type == "BPNN") {
            // In FNV, unnamed body-part rows omit BPTN and begin with BPNN.
            if (current_part == std::numeric_limits<size_t>::max() || current_has_bpn_data) {
                record.parts.emplace_back();
                current_part = record.parts.size() - 1;
                current_has_bpn_data = false;
            }
            record.parts[current_part].node_name = read_string(&sub);
        } else if (sub.type == "BPNT") {
            ensure_current_part().vats_target = read_string(&sub);
        } else if (sub.type == "BPNI") {
            ensure_current_part().ik_start_node = read_string(&sub);
        } else if (sub.type == "BPND") {
            auto& part = ensure_current_part();
            part.bpn_data_raw = sub.data;
            current_has_bpn_data = true;
            if (sub.data.size() < kBpnDataSize) continue;
            part.damage_multiplier = read_float(&sub, 0);
            part.flags = read_uint8(&sub, 4);
            part.part_type = read_uint8(&sub, 5);
            part.health_percent = read_uint8(&sub, 6);
            part.actor_value = static_cast<int8_t>(read_uint8(&sub, 7));
            part.to_hit_chance = read_uint8(&sub, 8);
            part.explosion_chance = read_uint8(&sub, 9);
            part.explosion_debris_count = read_uint16(&sub, 10);
            part.explosion_debris_id = read_formid(&sub, 12);
            part.explosion_id = read_formid(&sub, 16);
            part.tracking_max_angle = read_float(&sub, 20);
            part.explosion_debris_scale = read_float(&sub, 24);
            part.sever_debris_count = read_int32(&sub, 28);
            part.sever_debris_id = read_formid(&sub, 32);
            part.sever_explosion_id = read_formid(&sub, 36);
            part.sever_debris_scale = read_float(&sub, 40);
            part.gore_translation = read_vector3(&sub, 44);
            part.gore_rotation = read_vector3(&sub, 56);
            part.sever_impact_dataset_id = read_formid(&sub, 68);
            part.explosion_impact_dataset_id = read_formid(&sub, 72);
            part.sever_decal_count = read_uint8(&sub, 76);
            part.explosion_decal_count = read_uint8(&sub, 77);
            part.unused = {read_uint8(&sub, 78), read_uint8(&sub, 79)};
            part.limb_replacement_scale = read_float(&sub, 80);
            if (sub.data.size() > kBpnDataSize)
                part.extended_data.assign(sub.data.begin() + kBpnDataSize, sub.data.end());
        } else if (sub.type == "NAM1") {
            ensure_current_part().limb_replacement_model = read_string(&sub);
        } else if (sub.type == "NAM4") {
            ensure_current_part().gore_target_bone = read_string(&sub);
        } else if (sub.type == "NAM5") {
            ensure_current_part().texture_file_hashes = sub.data;
        }
    }
    out.push_back(std::move(record));
    return true;
}

bool RecordParser::ingest_impact_dataset(const ESMRecord& rec,
                                         std::vector<ImpactDatasetRecord>& out) {
    constexpr size_t kImpactCount = 12;
    constexpr size_t kDataSize = kImpactCount * sizeof(FormID);
    ImpactDatasetRecord dataset;
    dataset.form_id = rec.form_id;
    dataset.editor_id = rec.get_string("EDID");
    if (const auto* data = rec.find("DATA")) {
        dataset.raw_data = data->data;
        if (data->data.size() >= kDataSize) {
            for (size_t i = 0; i < dataset.impacts.size(); ++i)
                dataset.impacts[i] = read_formid(data, i * sizeof(FormID));
        }
    }
    out.push_back(std::move(dataset));
    return true;
}

bool RecordParser::ingest_impact(const ESMRecord& rec, std::vector<ImpactRecord>& out) {
    ImpactRecord impact;
    impact.form_id = rec.form_id;
    impact.editor_id = rec.get_string("EDID");
    impact.model_path = rec.get_string("MODL");
    if (const auto* data = rec.find("DATA")) {
        impact.raw_data = data->data;
        if (data->data.size() >= 24) {
            impact.effect_duration = read_float(data, 0);
            impact.effect_orientation = read_uint32(data, 4);
            impact.angle_threshold = read_float(data, 8);
            impact.placement_radius = read_float(data, 12);
            impact.sound_level = read_uint32(data, 16);
            impact.flags = read_uint32(data, 20);
        }
    }
    if (const auto* decal = rec.find("DODT")) {
        impact.decal_data_raw = decal->data;
        if (decal->data.size() >= 36) {
            impact.has_decal_data = true;
            impact.decal_min_width = read_float(decal, 0);
            impact.decal_max_width = read_float(decal, 4);
            impact.decal_min_height = read_float(decal, 8);
            impact.decal_max_height = read_float(decal, 12);
            impact.decal_depth = read_float(decal, 16);
            impact.decal_shininess = read_float(decal, 20);
            impact.decal_parallax_scale = read_float(decal, 24);
            impact.decal_parallax_passes = read_uint8(decal, 28);
            impact.decal_flags = read_uint8(decal, 29);
            impact.decal_unused = {read_uint8(decal, 30), read_uint8(decal, 31)};
            impact.decal_color = read_uint32(decal, 32);
        }
    }
    if (const auto* texture_set = rec.find("DNAM"); texture_set && texture_set->data.size() >= 4)
        impact.texture_set_id = read_formid(texture_set);
    if (const auto* sound = rec.find("SNAM"); sound && sound->data.size() >= 4)
        impact.sound_id = read_formid(sound);
    if (const auto* sound = rec.find("NAM1"); sound && sound->data.size() >= 4)
        impact.secondary_sound_id = read_formid(sound);
    for (const auto& sub : rec.subrecords) {
        if (sub.type == "MODB" || sub.type == "MODT" || sub.type == "MODS" ||
            sub.type == "MODD")
            impact.model_metadata[sub.type] = sub.data;
    }
    out.push_back(std::move(impact));
    return true;
}

bool RecordParser::ingest_hair(const ESMRecord& rec, std::vector<HairRecord>& out) {
    HairRecord hair;
    hair.form_id = rec.form_id;
    hair.editor_id = rec.get_string("EDID");
    hair.display_name = rec.get_string("FULL");
    hair.model_path = rec.get_string("MODL");
    hair.texture_path = rec.get_string("ICON");
    if (const auto* data = rec.find("DATA"); data && !data->data.empty())
        hair.flags = read_uint8(data, 0);
    out.push_back(std::move(hair));
    return true;
}

bool RecordParser::ingest_npc(const ESMRecord& rec, std::vector<NPCRecord>& out,
                              GameId game_id) {
    NPCRecord n;
    n.form_id = rec.form_id;
    n.editor_id = rec.get_string("EDID");
    n.display_name = rec.get_string("FULL");
    n.script_id = read_script_id(rec);
    n.model_path = rec.get_string("MODL");
    if (const auto* acbs = rec.find("ACBS")) {
        if (acbs->data.size() >= 4)
            n.configuration_flags = read_uint32(acbs, 0);
        if (game_id == GameId::Tes4) {
            if (acbs->data.size() >= 16) {
                n.attributes.magicka = read_uint16(acbs, 4);
                n.attributes.fatigue = read_uint16(acbs, 6);
                n.attributes.gold = read_uint16(acbs, 8);
                n.level_value = read_int16(acbs, 10);
                if ((n.configuration_flags & 0x80u) == 0 && n.level_value > 0)
                    n.attributes.level = n.level_value;
                n.minimum_level = read_uint16(acbs, 12);
                n.maximum_level = read_uint16(acbs, 14);
            }
        } else if (acbs->data.size() >= 24) {
            n.attributes.fatigue = read_uint16(acbs, 4);
            n.attributes.gold = read_uint16(acbs, 6);
            n.level_value = read_int16(acbs, 8);
            if ((n.configuration_flags & 0x80u) == 0 && n.level_value > 0)
                n.attributes.level = n.level_value;
            n.minimum_level = read_uint16(acbs, 10);
            n.maximum_level = read_uint16(acbs, 12);
            n.speed_multiplier = read_uint16(acbs, 14);
            n.karma = read_float(acbs, 16);
            n.disposition_base = read_int16(acbs, 20);
            n.template_flags = read_uint16(acbs, 22);
        }
    }

    if (const auto* data = rec.find("DATA")) {
        if (game_id == GameId::Tes4 && data->data.size() >= 33) {
            for (size_t i = 0; i < 21; ++i)
                n.skills[i] = read_uint8(data, i);
            n.attributes.health = read_uint16(data, 21);
            n.attributes.strength = read_uint8(data, 25);
            n.attributes.intelligence = read_uint8(data, 26);
            n.attributes.willpower = read_uint8(data, 27);
            n.attributes.agility = read_uint8(data, 28);
            n.attributes.speed = read_uint8(data, 29);
            n.attributes.endurance = read_uint8(data, 30);
            n.attributes.personality = read_uint8(data, 31);
            n.attributes.luck = read_uint8(data, 32);
        } else if (game_id != GameId::Tes4 && data->data.size() >= 11) {
            n.attributes.health = read_int32(data, 0);
            for (size_t i = 0; i < n.special_attributes.size(); ++i)
                n.special_attributes[i] = read_uint8(data, 4 + i);
            n.attributes.strength = n.special_attributes[0];
            n.attributes.endurance = n.special_attributes[2];
            n.attributes.intelligence = n.special_attributes[4];
            n.attributes.agility = n.special_attributes[5];
            n.attributes.luck = n.special_attributes[6];
        }
    }
    if (game_id != GameId::Tes4) {
        if (const auto* dnam = rec.find("DNAM")) {
            for (size_t i = 0; i < 14 && i < dnam->data.size(); ++i)
                n.skills[i] = read_uint8(dnam, i);
            for (size_t i = 0; i < n.skill_offsets.size() && 14 + i < dnam->data.size(); ++i)
                n.skill_offsets[i] = read_uint8(dnam, 14 + i);
        }
    }

    if (const auto* race = rec.find("RNAM"); race && race->data.size() >= 4)
        n.race_id = read_formid(race);
    if (const auto* class_id = rec.find("CNAM"); class_id && class_id->data.size() >= 4)
        n.class_id = read_formid(class_id);
    if (const auto* death_item = rec.find("INAM"); death_item && death_item->data.size() >= 4)
        n.death_item = read_formid(death_item);
    else if (const auto* death_item = rec.find("ANAM"); death_item && death_item->data.size() >= 4)
        n.death_item = read_formid(death_item);
    if (const auto* templ = rec.find("TPLT"); templ && templ->data.size() >= 4)
        n.template_id = read_formid(templ);
    if (const auto* combat_style = rec.find("ZNAM"); combat_style && combat_style->data.size() >= 4)
        n.combat_style = read_formid(combat_style);
    if (const auto* voice = rec.find("VTCK")) {
        if (voice->data.size() == 4) n.voice_type_id = read_formid(voice);
        else n.voice_type = read_string(voice);
    }
    if (const auto* hair = rec.find("HNAM"); hair && hair->data.size() >= 4) {
        n.hair_id = read_formid(hair);
        n.hair_texture = n.hair_id;
    }
    if (const auto* hair_length = rec.find("LNAM"); hair_length && hair_length->data.size() >= 4)
        n.hair_length = read_float(hair_length);
    if (const auto* hair_color = rec.find("HCLR"); hair_color && hair_color->data.size() >= 3)
        n.hair_color = static_cast<uint32_t>(read_uint8(hair_color, 0)) |
            (static_cast<uint32_t>(read_uint8(hair_color, 1)) << 8) |
            (static_cast<uint32_t>(read_uint8(hair_color, 2)) << 16);
    if (const auto* height = rec.find("NAM6"); height && height->data.size() >= 4)
        n.height = read_float(height);
    if (const auto* weight = rec.find("NAM7"); weight && weight->data.size() >= 4)
        n.weight = read_float(weight);

    if (const auto* aidt = rec.find("AIDT")) {
        if (aidt->data.size() >= 4) {
            n.ai_aggression = read_uint8(aidt, 0);
            n.ai_confidence = read_uint8(aidt, 1);
            n.ai_energy = read_uint8(aidt, 2);
            n.ai_responsibility = read_uint8(aidt, 3);
            n.ai_flags = read_uint32(aidt, 0); // Preserve the original packed values for callers.
        }
        if (game_id == GameId::Tes4 && aidt->data.size() >= 12) {
            n.ai_services = read_uint32(aidt, 4);
            n.ai_teaches = static_cast<int8_t>(read_uint8(aidt, 8));
            n.ai_max_training_level = read_uint8(aidt, 9);
        } else if (game_id != GameId::Tes4 && aidt->data.size() >= 20) {
            n.ai_mood = read_uint8(aidt, 4);
            n.ai_services = read_uint32(aidt, 8);
            n.ai_teaches = static_cast<int8_t>(read_uint8(aidt, 12));
            n.ai_max_training_level = read_uint8(aidt, 13);
            n.ai_assistance = static_cast<int8_t>(read_uint8(aidt, 14));
            n.ai_aggro_radius_behavior = read_uint8(aidt, 15);
            n.ai_aggro_radius = read_int32(aidt, 16);
        }
    }

    for (const auto& sub : rec.subrecords) {
        if (sub.type == "SNAM" && sub.data.size() >= 8) {
            NPCFactionMembership membership;
            membership.faction_id = read_formid(&sub, 0);
            membership.rank = static_cast<int8_t>(read_uint8(&sub, 4));
            n.factions.push_back(membership);
            if (n.factions.size() == 1) {
                n.faction_id = membership.faction_id;
                n.faction_rank = membership.rank;
            }
        } else if (sub.type == "PKID" && sub.data.size() >= 4) {
            n.package_ids.push_back(read_formid(&sub, 0));
        } else if (sub.type == "PNAM" && sub.data.size() >= 4) {
            const FormID part = read_formid(&sub, 0);
            n.head_parts.push_back(part);
            if (n.head_parts.size() == 1) n.head_texture = part;
        } else if (sub.type == "ENAM" && sub.data.size() >= 4) {
            const FormID eye = read_formid(&sub, 0);
            n.eye_ids.push_back(eye);
            if (n.eye_ids.size() == 1) n.eye_texture = eye;
        }
    }
    read_cnto_pairs(rec, n.inventory);
    for (const auto& sub : rec.subrecords) {
        if (sub.type == "SPLO" && sub.data.size() >= 4)
            n.spells.push_back(read_formid(&sub, 0));
        else if (sub.type == "SPEL" && sub.data.size() >= 4)
            n.spells.push_back(read_formid(&sub, 0));
    }

    out.push_back(std::move(n));
    return true;
}

bool RecordParser::parse_npcs(const ESMReader& reader, std::vector<NPCRecord>& out) {
    for (const auto* r : reader.records_of_type("NPC_"))
        ingest_npc(*r, out, reader.game_id());
    return true;
}

bool RecordParser::ingest_creature(const ESMRecord& rec, std::vector<CreatureRecord>& out,
                                   GameId game_id) {
    CreatureRecord c;
    c.form_id = rec.form_id;
    c.editor_id = rec.get_string("EDID");
    c.display_name = rec.get_string("FULL");
    c.script_id = read_script_id(rec);
    c.model_path = rec.get_string("MODL");

    if (game_id == GameId::Fo3 || game_id == GameId::Fnv) {
        if (const auto* acbs = rec.find("ACBS")) {
            if (acbs->data.size() >= 4) c.configuration_flags = read_uint32(acbs, 0);
            if (acbs->data.size() >= 24) {
                c.attributes.fatigue = read_uint16(acbs, 4);
                c.attributes.gold = read_uint16(acbs, 6);
                c.level_value = read_int16(acbs, 8);
                if ((c.configuration_flags & 0x80u) == 0 && c.level_value > 0)
                    c.attributes.level = c.level_value;
                c.minimum_level = read_uint16(acbs, 10);
                c.maximum_level = read_uint16(acbs, 12);
                c.speed_multiplier = read_uint16(acbs, 14);
                c.karma = read_float(acbs, 16);
                c.disposition_base = read_int16(acbs, 20);
                c.template_flags = read_uint16(acbs, 22);
            }
        }
        if (const auto* data = rec.find("DATA"); data && data->data.size() >= 17) {
            c.creature_type = read_uint8(data, 0);
            c.combat_skill = read_uint8(data, 1);
            c.magic_skill = read_uint8(data, 2);
            c.stealth_skill = read_uint8(data, 3);
            c.attributes.health = read_int16(data, 4);
            c.base_damage = read_int16(data, 8);
            for (size_t i = 0; i < c.special_attributes.size(); ++i)
                c.special_attributes[i] = read_uint8(data, 10 + i);
            c.attributes.strength = c.special_attributes[0];
            c.attributes.intelligence = c.special_attributes[4];
            c.attributes.agility = c.special_attributes[5];
            c.attributes.luck = c.special_attributes[6];
        }
        if (const auto* sub = rec.find("EITM")) c.unarmed_attack_effect_id = read_formid(sub);
        if (const auto* sub = rec.find("EAMT")) c.unarmed_attack_animation = read_uint16(sub);
        if (const auto* sub = rec.find("INAM")) c.death_item_id = read_formid(sub);
        if (const auto* sub = rec.find("VTCK")) c.voice_type_id = read_formid(sub);
        if (const auto* sub = rec.find("TPLT")) c.template_id = read_formid(sub);
        if (const auto* sub = rec.find("ZNAM")) c.combat_style_id = read_formid(sub);
        if (const auto* sub = rec.find("PNAM")) c.body_part_data_id = read_formid(sub);
        if (const auto* sub = rec.find("RNAM")) c.attack_reach = read_uint8(sub);
        if (const auto* sub = rec.find("TNAM")) c.turning_speed = read_float(sub);
        if (const auto* sub = rec.find("BNAM")) c.base_scale = read_float(sub);
        if (const auto* sub = rec.find("WNAM")) c.foot_weight = read_float(sub);
        if (const auto* sub = rec.find("NAM4")) c.impact_material = read_uint32(sub);
        if (const auto* sub = rec.find("NAM5")) c.sound_level = read_uint32(sub);
        if (const auto* sub = rec.find("CSCR")) c.inherits_sounds_from = read_formid(sub);
        if (const auto* sub = rec.find("CNAM")) c.impact_dataset_id = read_formid(sub);
        if (const auto* sub = rec.find("LNAM")) c.melee_weapon_list_id = read_formid(sub);
        for (const auto& sub : rec.subrecords) {
            if (sub.type == "SNAM" && sub.data.size() >= 8) {
                NPCFactionMembership faction;
                faction.faction_id = read_formid(&sub, 0);
                faction.rank = static_cast<int8_t>(read_uint8(&sub, 4));
                c.factions.push_back(faction);
            } else if (sub.type == "CNTO" && sub.data.size() >= 8) {
                const FormID item = read_formid(&sub, 0);
                const int32_t count = read_int32(&sub, 4);
                c.inventory.push_back(item);
                c.inventory_items.emplace_back(item, count);
            } else if (sub.type == "SPLO" && sub.data.size() >= 4) {
                c.spells.push_back(read_formid(&sub, 0));
            } else if (sub.type == "CSDT" && sub.data.size() >= 4) {
                c.sound_groups.push_back({read_uint32(&sub, 0), {}});
            } else if (sub.type == "CSDI" && sub.data.size() >= 4 &&
                       !c.sound_groups.empty()) {
                c.sound_groups.back().sounds.push_back({read_formid(&sub, 0), 0});
            } else if (sub.type == "CSDC" && !sub.data.empty() &&
                       !c.sound_groups.empty() && !c.sound_groups.back().sounds.empty()) {
                c.sound_groups.back().sounds.back().chance = read_uint8(&sub, 0);
            }
        }
    } else {
        if (const auto* npdt = rec.find("NPDT"))
            read_attributes(npdt, c.attributes);
        if (const auto* data = rec.find("DATA")) {
            if (data->data.size() >= 8) {
                c.creature_flags = read_uint32(data, 0);
                c.sound_flags = read_uint32(data, 4);
            }
            if (data->data.size() >= 16) {
                c.damage_multiplier = read_uint32(data, 8);
                c.armor_value = read_uint32(data, 12);
            }
        }
        for (const auto& sub : rec.subrecords) {
            if (sub.type == "CNTO" && sub.data.size() >= 4)
                c.inventory.push_back(read_formid(&sub, 0));
            else if ((sub.type == "SPLO" || sub.type == "SPEL") && sub.data.size() >= 4)
                c.spells.push_back(read_formid(&sub, 0));
        }
    }
    if (const auto* soul = rec.find("SOUL"))
        c.soul = read_uint32(soul, 0);
    if (const auto* bldt = rec.find("BLDT"))
        c.blood_type = read_uint32(bldt, 0);
    if (const auto* xscl = rec.find("XSCL")) {
        c.scale = read_float(xscl, 0);
        c.has_scale = true;
    }

    out.push_back(std::move(c));
    return true;
}

bool RecordParser::parse_creatures(const ESMReader& reader, std::vector<CreatureRecord>& out) {
    for (const auto* r : reader.records_of_type("CREA"))
        ingest_creature(*r, out, reader.game_id());
    return true;
}

bool RecordParser::ingest_class(const ESMRecord& rec, std::vector<ClassRecord>& out) {
    ClassRecord c;
    c.form_id = rec.form_id;
    c.editor_id = rec.get_string("EDID");
    c.display_name = rec.get_string("FULL");
    c.description = rec.get_string("DESC");
    if (const auto* data = rec.find("DATA")) {
        // Oblivion CLAS DATA is a packed blob; extract flags/specialization when present
        if (data->data.size() >= 4) c.flags = read_uint32(data, 0);
        if (data->data.size() >= 8) c.specialization = read_uint32(data, 4);
        if (data->data.size() >= 12) c.playable = read_uint32(data, 8);
        // Primary attributes often as 2× uint32 indices early in the blob — leave defaults if unsure
    }
    out.push_back(std::move(c));
    return true;
}

bool RecordParser::parse_classes(const ESMReader& reader, std::vector<ClassRecord>& out) {
    for (const auto* r : reader.records_of_type("CLAS"))
        ingest_class(*r, out);
    return true;
}

bool RecordParser::ingest_race(const ESMRecord& rec, std::vector<RaceRecord>& out, GameId game) {
    RaceRecord r;
    r.form_id = rec.form_id;
    r.editor_id = rec.get_string("EDID");
    r.display_name = rec.get_string("FULL");
    r.description = rec.get_string("DESC");
    const bool fallout_layout = game == GameId::Fo3 || game == GameId::Fnv;
    const SubRecord* data = rec.find("DATA");
    if (data) {
        r.raw_data = data->data;
        if (fallout_layout && data->data.size() >= 36) {
            // FO3/FNV RACE DATA contains seven (skill, bonus) byte pairs,
            // two unused bytes, four floats, then the race flags.
            for (size_t i = 0; i < 7; ++i) {
                const auto skill = static_cast<int8_t>(read_uint8(data, i * 2));
                const auto bonus = static_cast<int8_t>(read_uint8(data, i * 2 + 1));
                if (skill >= 0) r.skill_bonuses[static_cast<uint32_t>(skill)] = bonus;
            }
            r.male_height = read_float(data, 16);
            r.female_height = read_float(data, 20);
            r.male_weight = read_float(data, 24);
            r.female_weight = read_float(data, 28);
            r.race_flags = read_uint32(data, 32);
        } else if (!fallout_layout && data->data.size() >= 8) {
            // Keep the existing best-effort Oblivion attribute interpretation
            // separate from the documented Fallout byte-pair layout.
            r.attribute_bonuses.strength = static_cast<int32_t>(static_cast<int8_t>(data->data[0]));
            r.attribute_bonuses.intelligence = static_cast<int32_t>(static_cast<int8_t>(data->data[1]));
            r.attribute_bonuses.willpower = static_cast<int32_t>(static_cast<int8_t>(data->data[2]));
            r.attribute_bonuses.agility = static_cast<int32_t>(static_cast<int8_t>(data->data[3]));
            r.attribute_bonuses.speed = static_cast<int32_t>(static_cast<int8_t>(data->data[4]));
            r.attribute_bonuses.endurance = static_cast<int32_t>(static_cast<int8_t>(data->data[5]));
            r.attribute_bonuses.personality = static_cast<int32_t>(static_cast<int8_t>(data->data[6]));
            r.attribute_bonuses.luck = static_cast<int32_t>(static_cast<int8_t>(data->data[7]));
        }
    }

    enum class ModelSet { None, MaleHead, FemaleHead, MaleBody, FemaleBody };
    ModelSet model_set = ModelSet::None;
    RaceRecord::ModelPart* current_part = nullptr;
    for (const auto& sub : rec.subrecords) {
        if ((sub.type == "NAM0" || sub.type == "NAM1") && fallout_layout) {
            model_set = ModelSet::None;
            current_part = nullptr;
            if (sub.type == "NAM1") model_set = ModelSet::MaleBody;
            continue;
        }
        if (fallout_layout && sub.type == "MNAM") {
            model_set = model_set == ModelSet::MaleBody || model_set == ModelSet::FemaleBody
                ? ModelSet::MaleBody : ModelSet::MaleHead;
            current_part = nullptr;
            continue;
        }
        if (fallout_layout && sub.type == "FNAM") {
            model_set = model_set == ModelSet::MaleBody || model_set == ModelSet::FemaleBody
                ? ModelSet::FemaleBody : ModelSet::FemaleHead;
            current_part = nullptr;
            continue;
        }
        if (fallout_layout && sub.type == "INDX" && sub.data.size() >= 4) {
            std::vector<RaceRecord::ModelPart>* parts = nullptr;
            switch (model_set) {
            case ModelSet::MaleHead: parts = &r.male_head_parts; break;
            case ModelSet::FemaleHead: parts = &r.female_head_parts; break;
            case ModelSet::MaleBody: parts = &r.male_body_parts; break;
            case ModelSet::FemaleBody: parts = &r.female_body_parts; break;
            case ModelSet::None: break;
            }
            if (parts) {
                parts->emplace_back();
                parts->back().index = read_uint32(&sub);
                current_part = &parts->back();
            }
            continue;
        }
        if (fallout_layout && current_part != nullptr) {
            if (sub.type == "MODL") current_part->model_path = read_string(&sub);
            else if (sub.type == "ICON") current_part->icon_path = read_string(&sub);
            else if (sub.type == "MICO") current_part->message_icon_path = read_string(&sub);
            else if (sub.type == "MODB" || sub.type == "MODT" || sub.type == "MODS" ||
                     sub.type == "MODD") current_part->model_metadata[sub.type] = sub.data;
        }

        if ((sub.type == "SPLO" || sub.type == "SPEL") && sub.data.size() >= 4)
            r.powers.push_back(read_formid(&sub, 0));
        else if (fallout_layout && sub.type == "VTCK" && sub.data.size() >= 8) {
            r.male_voice_id = read_formid(&sub, 0);
            r.female_voice_id = read_formid(&sub, 4);
        } else if (fallout_layout && sub.type == "DNAM" && sub.data.size() >= 8) {
            r.male_default_hair_id = read_formid(&sub, 0);
            r.female_default_hair_id = read_formid(&sub, 4);
        } else if (fallout_layout && sub.type == "CNAM" && sub.data.size() >= 2) {
            r.male_hair_color = read_uint8(&sub, 0);
            r.female_hair_color = read_uint8(&sub, 1);
        } else if (fallout_layout && sub.type == "HNAM") {
            for (size_t offset = 0; offset + 4 <= sub.data.size(); offset += 4)
                r.hair_ids.push_back(read_formid(&sub, offset));
        } else if (fallout_layout && sub.type == "ENAM") {
            for (size_t offset = 0; offset + 4 <= sub.data.size(); offset += 4)
                r.eye_ids.push_back(read_formid(&sub, offset));
        }
    }
    out.push_back(std::move(r));
    return true;
}

bool RecordParser::parse_races(const ESMReader& reader, std::vector<RaceRecord>& out) {
    for (const auto* r : reader.records_of_type("RACE"))
        ingest_race(*r, out, reader.game_id());
    return true;
}

bool RecordParser::ingest_faction(const ESMRecord& rec, std::vector<FactionRecord>& out) {
    FactionRecord f;
    f.form_id = rec.form_id;
    f.editor_id = rec.get_string("EDID");
    f.display_name = rec.get_string("FULL");
    if (const auto* data = rec.find("DATA")) {
        if (data->data.size() >= 4) f.flags = read_int32(data, 0);
        if (data->data.size() >= 8) f.hidden = read_int32(data, 4);
    }
    for (const auto& sub : rec.subrecords) {
        if (sub.type == "RNAM")
            f.ranks.push_back(sub.as_string());
        else if (sub.type == "XNAM" && sub.data.size() >= 8) {
            FormID other = read_formid(&sub, 0);
            int32_t rel = read_int32(&sub, 4);
            f.relations[other] = rel;
        }
    }
    out.push_back(std::move(f));
    return true;
}

bool RecordParser::parse_factions(const ESMReader& reader, std::vector<FactionRecord>& out) {
    for (const auto* r : reader.records_of_type("FACT"))
        ingest_faction(*r, out);
    return true;
}

bool RecordParser::ingest_birthsign(const ESMRecord& rec, std::vector<BirthsignRecord>& out) {
    BirthsignRecord b;
    b.form_id = rec.form_id;
    b.editor_id = rec.get_string("EDID");
    b.display_name = rec.get_string("FULL");
    b.description = rec.get_string("DESC");
    b.texture = rec.get_string("ICON");
    if (b.texture.empty()) b.texture = rec.get_string("TNAM");
    if (const auto* data = rec.find("DATA")) {
        if (data->data.size() >= 4) b.flags = read_int32(data, 0);
    }
    for (const auto& sub : rec.subrecords) {
        if ((sub.type == "SPLO" || sub.type == "SPEL") && sub.data.size() >= 4)
            b.powers.push_back(read_formid(&sub, 0));
    }
    out.push_back(std::move(b));
    return true;
}

bool RecordParser::parse_birthsigns(const ESMReader& reader, std::vector<BirthsignRecord>& out) {
    for (const auto* r : reader.records_of_type("BSGN"))
        ingest_birthsign(*r, out);
    return true;
}

// ─── Skills / magic effects ─────────────────────────────────────────────────

bool RecordParser::ingest_skill(const ESMRecord& rec, std::vector<SkillRecord>& out) {
    SkillRecord s;
    s.form_id = rec.form_id;
    s.editor_id = rec.get_string("EDID");
    s.description = rec.get_string("DESC");
    if (const auto* data = rec.find("DATA")) {
        if (data->data.size() >= 12) {
            s.index = read_int32(data, 0);
            s.attribute = read_int32(data, 4);
            s.specialization = read_int32(data, 8);
        }
        if (data->data.size() >= 16)
            s.progress = read_float(data, 12);
    }
    out.push_back(std::move(s));
    return true;
}

bool RecordParser::parse_skills(const ESMReader& reader, std::vector<SkillRecord>& out) {
    for (const auto* r : reader.records_of_type("SKIL"))
        ingest_skill(*r, out);
    return true;
}

bool RecordParser::ingest_magic_effect(const ESMRecord& rec, std::vector<MagicEffectRecord>& out) {
    MagicEffectRecord m;
    m.form_id = rec.form_id;
    m.editor_id = rec.get_string("EDID");
    m.display_name = rec.get_string("FULL");
    m.description = rec.get_string("DESC");
    if (const auto* data = rec.find("DATA")) {
        if (data->data.size() >= 16) {
            m.flags = read_int32(data, 0);
            m.base_cost = read_int32(data, 4);
            m.school = read_int32(data, 8);
            m.associated_skill = read_int32(data, 12);
        }
        if (data->data.size() >= 24) {
            m.associated_attribute = read_int32(data, 16);
            m.index = read_int32(data, 20);
        }
    }
    out.push_back(std::move(m));
    return true;
}

bool RecordParser::parse_magic_effects(const ESMReader& reader, std::vector<MagicEffectRecord>& out) {
    for (const auto* r : reader.records_of_type("MGEF"))
        ingest_magic_effect(*r, out);
    return true;
}

// ─── Dialogue / quests ──────────────────────────────────────────────────────

bool RecordParser::ingest_dialogue(const ESMRecord& rec, std::vector<DialogueRecord>& out, GameId game_id) {
    DialogueRecord d;
    d.form_id = rec.form_id;
    d.editor_id = rec.get_string("EDID");
    d.display_name = rec.get_string("FULL");
    if (const auto* data = rec.find("DATA")) {
        if (!data->data.empty()) d.type = read_uint8(data, 0);
        if (game_id != GameId::Tes4 && data->data.size() >= 2)
            d.flags = read_uint8(data, 1);
    }
    if (game_id != GameId::Tes4)
        if (const auto* priority = rec.find("PNAM"); priority && priority->data.size() >= 4)
            d.priority = read_float(priority, 0);
    out.push_back(std::move(d));
    return true;
}

bool RecordParser::parse_dialogue(const ESMReader& reader, std::vector<DialogueRecord>& out) {
    for (const auto* r : reader.records_of_type("DIAL"))
        ingest_dialogue(*r, out, reader.game_id());
    return true;
}

bool RecordParser::ingest_dialogue_info(const ESMRecord& rec, std::vector<DialogueInfoRecord>& out, GameId game_id) {
    DialogueInfoRecord i;
    i.form_id = rec.form_id;
    i.response_text = rec.get_string("NAM1");
    i.result_script = rec.get_string("SCTX");
    if (const auto* data = rec.find("DATA")) {
        if (!data->data.empty()) i.type = read_uint8(data, 0);
        if (data->data.size() >= 2) i.next_speaker = read_uint8(data, 1);
        if (game_id == GameId::Tes4) {
            if (data->data.size() >= 3) i.flags = read_uint8(data, 2);
        } else if (data->data.size() >= 4) {
            i.flags = read_uint16(data, 2);
        }
    }
    if (const auto* qsti = rec.find("QSTI")) i.quest_id = read_formid(qsti, 0);
    if (const auto* tpic = rec.find("TPIC")) i.topic_id = read_formid(tpic, 0);
    if (const auto* pnam = rec.find("PNAM")) i.previous_info = read_formid(pnam, 0);
    if (const auto* nnam = rec.find("NNAM")) i.next_info = read_formid(nnam, 0);
    if (const auto* anam = rec.find("ANAM")) i.actor = read_formid(anam, 0);
    if (const auto* cnam = rec.find("CNAM")) i.cell = read_formid(cnam, 0);
    if (const auto* fnam = rec.find("FNAM")) i.faction = read_formid(fnam, 0);
    if (game_id == GameId::Tes4) {
        if (const auto* name = rec.find("NAME")) i.topic = read_formid(name, 0);
    } else if (const auto* tnam = rec.find("TNAM")) i.topic = read_formid(tnam, 0);
    if (const auto* snam = rec.find("SNAM")) i.sound = read_formid(snam, 0);
    for (const auto& sub : rec.subrecords) {
        if (sub.type == "CTDA")
            i.conditions.push_back(sub.as_string());
    }
    out.push_back(std::move(i));
    return true;
}

bool RecordParser::parse_dialogue_infos(const ESMReader& reader, std::vector<DialogueInfoRecord>& out) {
    for (const auto* r : reader.records_of_type("INFO"))
        ingest_dialogue_info(*r, out, reader.game_id());
    return true;
}

bool RecordParser::ingest_quest(const ESMRecord& rec, std::vector<QuestRecord>& out,
                                GameId game_id) {
    QuestRecord q;
    q.form_id = rec.form_id;
    q.editor_id = rec.get_string("EDID");
    q.display_name = rec.get_string("FULL");
    q.icon_path = rec.get_string("ICON");
    if (const auto* script = rec.find("SCRI")) q.script_id = read_formid(script, 0);
    if (const auto* data = rec.find("DATA")) {
        if (game_id == GameId::Tes4) {
            if (!data->data.empty()) q.flags = read_uint8(data, 0);
            if (data->data.size() >= 2) q.priority = read_uint8(data, 1);
        } else {
            if (!data->data.empty()) q.flags = read_uint8(data, 0);
            if (data->data.size() >= 2) q.priority = read_uint8(data, 1);
            if (data->data.size() >= 8) q.quest_delay = read_float(data, 4);
        }
    }
    QuestStage* current_stage = nullptr;
    QuestObjective* current_objective = nullptr;
    uint8_t pending_log_flags = 0;
    for (const auto& sub : rec.subrecords) {
        if (sub.type == "INDX" && sub.data.size() >= 2) {
            q.stages.push_back({read_int16(&sub, 0), {}});
            current_stage = &q.stages.back();
            current_objective = nullptr;
        } else if (sub.type == "QSDT" && !sub.data.empty()) {
            pending_log_flags = read_uint8(&sub, 0);
        } else if (sub.type == "CNAM" && current_stage) {
            current_stage->entries.push_back({pending_log_flags, sub.as_string()});
            pending_log_flags = 0;
        } else if (sub.type == "QOBJ" && sub.data.size() >= 4) {
            q.objectives.push_back({read_int32(&sub, 0), {}, {}});
            current_objective = &q.objectives.back();
            current_stage = nullptr;
        } else if (sub.type == "NNAM" && current_objective) {
            current_objective->description = sub.as_string();
        } else if (sub.type == "QSTA" && current_objective && sub.data.size() >= 4) {
            current_objective->targets.push_back(read_formid(&sub, 0));
        }
    }
    out.push_back(std::move(q));
    return true;
}

bool RecordParser::parse_quests(const ESMReader& reader, std::vector<QuestRecord>& out) {
    for (const auto* r : reader.records_of_type("QUST"))
        ingest_quest(*r, out, reader.game_id());
    return true;
}

// ─── Scripts / audio ────────────────────────────────────────────────────────

bool RecordParser::ingest_script(const ESMRecord& rec, std::vector<ScriptRecord>& out) {
    ScriptRecord s;
    s.form_id = rec.form_id;
    s.editor_id = rec.get_string("EDID");
    s.source_code = rec.get_string("SCTX");
    if (const auto* header = rec.find("SCHR")) {
        s.header_data = header->data;
        // TES4-family SCHR is 20 bytes: four opaque bytes, reference count,
        // compiled size, variable count, then script type.
        if (header->data.size() >= 20) {
            s.num_refs = read_uint32(header, 4);
            s.compiled_size = read_uint32(header, 8);
            s.num_variables = read_uint32(header, 12);
            s.script_type = read_uint32(header, 16);
        }
    }
    if (const auto* scda = rec.find("SCDA"))
        s.bytecode.assign(scda->data.begin(), scda->data.end());
    for (const auto& sub : rec.subrecords) {
        if (sub.type == "SCVR")
            s.variables.push_back(sub.as_string());
        else if (sub.type == "SLSD")
            s.variable_data.push_back(sub.data);
        else if (sub.type == "SCRO" && sub.data.size() >= sizeof(uint32_t))
            s.references.push_back(read_formid(&sub, 0));
    }
    out.push_back(std::move(s));
    return true;
}

bool RecordParser::parse_scripts(const ESMReader& reader, std::vector<ScriptRecord>& out) {
    for (const auto* r : reader.records_of_type("SCPT"))
        ingest_script(*r, out);
    return true;
}

bool RecordParser::ingest_sound(const ESMRecord& rec, std::vector<SoundRecord>& out) {
    SoundRecord s;
    s.form_id = rec.form_id;
    s.editor_id = rec.get_string("EDID");
    s.display_name = rec.get_string("FULL");
    s.sound_path = rec.get_string("FNAM");
    if (const auto* data = rec.find("SNDX")) {
        if (data->data.size() >= 8) {
            s.min_distance = read_uint16(data, 0);
            s.max_distance = read_uint16(data, 2);
            s.flags = read_uint16(data, 6);
        }
    } else if (const auto* data = rec.find("DATA")) {
        if (data->data.size() >= 8) {
            s.min_distance = read_uint32(data, 0);
            s.max_distance = read_uint32(data, 4);
        }
        if (data->data.size() >= 12)
            s.volume = read_float(data, 8);
        if (data->data.size() >= 16)
            s.flags = read_uint32(data, 12);
    }
    out.push_back(std::move(s));
    return true;
}

bool RecordParser::parse_sounds(const ESMReader& reader, std::vector<SoundRecord>& out) {
    for (const auto* r : reader.records_of_type("SOUN"))
        ingest_sound(*r, out);
    return true;
}

bool RecordParser::ingest_sound_generator(const ESMRecord& rec, std::vector<SoundGeneratorRecord>& out) {
    SoundGeneratorRecord g;
    g.form_id = rec.form_id;
    g.editor_id = rec.get_string("EDID");
    if (const auto* data = rec.find("DATA")) {
        if (data->data.size() >= 4) g.type = read_uint32(data, 0);
        if (data->data.size() >= 8) g.flags = read_uint32(data, 4);
    }
    if (const auto* snam = rec.find("SNAM")) g.sound_id = read_formid(snam, 0);
    if (const auto* cnam = rec.find("CNAM")) g.creature_id = read_formid(cnam, 0);
    out.push_back(std::move(g));
    return true;
}

bool RecordParser::parse_sound_generators(const ESMReader& reader, std::vector<SoundGeneratorRecord>& out) {
    for (const auto* r : reader.records_of_type("SNDG"))
        ingest_sound_generator(*r, out);
    return true;
}

// ─── Placed references (REFR / ACHR / ACRE) ──────────────────────────────────

namespace {

CellRecord* find_cell(WorldData& world, FormID id) {
    if (id == 0) return nullptr;
    auto it = world.cells_by_id.find(id);
    if (it != world.cells_by_id.end()) return it->second;
    for (auto& c : world.cells) {
        if (c.form_id == id) return &c;
    }
    return nullptr;
}

CellReference make_ref_from_record(const ESMRecord& rec) {
    CellReference ref;
    ref.ref_form_id = rec.form_id;
    ref.record_flags = rec.flags;

    if (const auto* name = rec.find("NAME")) {
        if (name->data.size() >= 4)
            ref.base_form_id = RecordParser::read_formid(name, 0);
    }
    if (const auto* data = rec.find("DATA")) {
        if (data->data.size() >= 24) {
            ref.position = RecordParser::read_vector3(data, 0);
            ref.rotation = RecordParser::read_vector3(data, 12);
        }
    }
    if (const auto* xscl = rec.find("XSCL")) {
        ref.scale = RecordParser::read_float(xscl, 0);
        ref.has_scale = true;
    }
    if (const auto* xown = rec.find("XOWN"))
        ref.owner_id = RecordParser::read_formid(xown);
    if (const auto* xrnK = rec.find("XRNK"))
        ref.owner_rank = RecordParser::read_int32(xrnK);
    if (const auto* xloc = rec.find("XLOC")) {
        if (!xloc->data.empty()) ref.lock_level = xloc->data[0];
        if (xloc->data.size() >= 8) ref.lock_key_id = RecordParser::read_formid(xloc, 4);
        // TES4-family lock data stores the flag byte after the level and key.
        if (xloc->data.size() >= 9) ref.lock_flags = xloc->data[8];
    }
    if (const auto* xesp = rec.find("XESP")) {
        if (xesp->data.size() >= 4) ref.enable_parent_id = RecordParser::read_formid(xesp);
        if (xesp->data.size() >= 5) ref.enable_parent_flags = xesp->data[4];
    }
    if (const auto* xcnt = rec.find("XCNT"))
        ref.count = RecordParser::read_int32(xcnt);
    if (const auto* xlkr = rec.find("XLKR")) ref.linked_reference_id = RecordParser::read_formid(xlkr);
    if (const auto* xtrg = rec.find("XTRG")) ref.target_id = RecordParser::read_formid(xtrg);
    if (const auto* xemi = rec.find("XEMI")) ref.emittance_id = RecordParser::read_formid(xemi);
    ref.object_id = rec.get_string("EDID");
    if (ref.object_id.empty() && ref.base_form_id)
        ref.object_id = std::to_string(ref.base_form_id);
    return ref;
}

bool attach_ref(WorldData& world, const ESMRecord& rec) {
    CellReference ref = make_ref_from_record(rec);
    // TES4-family override records reuse the placed-reference FormID. Keep the
    // latest version only, including when an override relocates the reference
    // to another CELL. Record flag 0x20 marks a deleted record; disabled (0x800)
    // references remain represented so runtime/debug consumers can decide how
    // to treat them.
    constexpr uint32_t kDeletedRecordFlag = 0x00000020u;
    for (auto& existing_cell : world.cells) {
        const auto old_size = existing_cell.references.size();
        std::erase_if(existing_cell.references, [&](const CellReference& existing) {
            return existing.ref_form_id == rec.form_id;
        });
        if (old_size != existing_cell.references.size()) {
            std::erase(existing_cell.creature_ids, rec.form_id);
        }
    }
    if ((rec.flags & kDeletedRecordFlag) != 0) return true;

    CellRecord* cell = find_cell(world, rec.parent_form_id);
    if (cell) {
        cell->references.push_back(std::move(ref));
        if (rec.type == "ACHR" || rec.type == "ACRE")
            cell->creature_ids.push_back(rec.form_id);
    }
    return true;
}

} // namespace

bool RecordParser::ingest_refr(const ESMRecord& rec, WorldData& world) {
    return attach_ref(world, rec);
}

bool RecordParser::ingest_achr(const ESMRecord& rec, WorldData& world) {
    return attach_ref(world, rec);
}

bool RecordParser::ingest_acre(const ESMRecord& rec, WorldData& world) {
    return attach_ref(world, rec);
}

bool RecordParser::ingest_package(const ESMRecord& rec, std::vector<PackageRecord>& out) {
    PackageRecord p;
    p.form_id = rec.form_id;
    p.editor_id = rec.get_string("EDID");

    if (const auto* pkdt = rec.find("PKDT")) {
        // Oblivion: uint32 flags + int8 type + pad[3]
        if (pkdt->data.size() >= 4)
            p.flags = read_uint32(pkdt, 0);
        if (pkdt->data.size() >= 5)
            p.type = static_cast<int32_t>(static_cast<int8_t>(pkdt->data[4]));
    }
    if (const auto* pldt = rec.find("PLDT")) {
        // type (i32), location formid/radius depending on type, radius
        if (pldt->data.size() >= 4)
            p.location_type = read_int32(pldt, 0);
        if (pldt->data.size() >= 8)
            p.location_id = read_formid(pldt, 4);
        if (pldt->data.size() >= 12)
            p.location_radius = read_int32(pldt, 8);
    }
    if (const auto* psdt = rec.find("PSDT")) {
        // month, day of week, date, time, duration — layout varies; best-effort
        if (psdt->data.size() >= 1) p.schedule_month = static_cast<int8_t>(psdt->data[0]);
        if (psdt->data.size() >= 2) p.schedule_day = static_cast<int8_t>(psdt->data[1]);
        if (psdt->data.size() >= 3) p.schedule_date = static_cast<int8_t>(psdt->data[2]);
        if (psdt->data.size() >= 4) p.schedule_time = static_cast<int8_t>(psdt->data[3]);
        if (psdt->data.size() >= 8) p.schedule_duration = read_int32(psdt, 4);
    }
    if (const auto* ptdt = rec.find("PTDT")) {
        if (ptdt->data.size() >= 4)
            p.target_type = read_int32(ptdt, 0);
        if (ptdt->data.size() >= 8)
            p.target_id = read_formid(ptdt, 4);
        if (ptdt->data.size() >= 12)
            p.target_count = read_int32(ptdt, 8);
    }
    for (const auto& sub : rec.subrecords) {
        if (sub.type == "CTDA")
            p.conditions.push_back(sub.as_string());
    }

    out.push_back(std::move(p));
    return true;
}

bool RecordParser::parse_packages(const ESMReader& reader, std::vector<PackageRecord>& out) {
    for (const auto* r : reader.records_of_type("PACK"))
        ingest_package(*r, out);
    return true;
}

} // namespace keening::tes4
