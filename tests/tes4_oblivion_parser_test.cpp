/** @file tests/tes4_oblivion_parser_test.cpp
 *  @brief Synthetic TES4/Oblivion parser regression test.
 */
#include "keening/tes4/record_parser.hpp"
#include "keening/core/esm_reader.hpp"
#include "keening/core/game_reader.hpp"
#include "keening/core/game_context.hpp"
#include "keening/core/tes4_form_id_resolver.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <bit>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>
#include <string>
#include <vector>
#include <zlib.h>

namespace fs = std::filesystem;
static bool g_extended_tes4_headers = false;

static void u16(std::vector<uint8_t>& b, uint16_t v) { b.push_back(v & 0xff); b.push_back(v >> 8); }
static void u32(std::vector<uint8_t>& b, uint32_t v) { for (int i=0;i<4;++i) b.push_back(static_cast<uint8_t>(v >> (8*i))); }
static void f32(std::vector<uint8_t>& b, float v) { u32(b, std::bit_cast<uint32_t>(v)); }
static void tag(std::vector<uint8_t>& b, const char* s) { b.insert(b.end(), s, s+4); }
static void sub(std::vector<uint8_t>& b, const char* t, const std::vector<uint8_t>& p) { tag(b,t); u16(b, static_cast<uint16_t>(p.size())); b.insert(b.end(),p.begin(),p.end()); }
static void sub_extended(std::vector<uint8_t>& b, const char* t, const std::vector<uint8_t>& p) {
    tag(b, "XXXX"); u16(b, 4); u32(b, static_cast<uint32_t>(p.size()));
    tag(b, t); u16(b, 0); b.insert(b.end(), p.begin(), p.end());
}
static std::vector<uint8_t> str(const char* s) { return std::vector<uint8_t>(s, s+std::strlen(s)+1); }

static std::vector<uint8_t> record(const char* type, uint32_t form, const std::vector<uint8_t>& payload,
                                    uint32_t flags = 0) {
    std::vector<uint8_t> b; tag(b,type); u32(b, static_cast<uint32_t>(payload.size()));
    u32(b,flags); u32(b,form); u32(b,0x11223344);
    if (g_extended_tes4_headers) { u16(b, 0x5566); u16(b, 0x7788); }
    b.insert(b.end(),payload.begin(),payload.end()); return b;
}

static std::vector<uint8_t> compressed_record(const char* type, uint32_t form,
                                               const std::vector<uint8_t>& payload,
                                               uint32_t declared_size = 0) {
    uLongf compressed_size = compressBound(static_cast<uLong>(payload.size()));
    std::vector<uint8_t> compressed(compressed_size);
    const int result = compress2(compressed.data(), &compressed_size, payload.data(),
                                 static_cast<uLong>(payload.size()), Z_BEST_SPEED);
    assert(result == Z_OK);
    compressed.resize(compressed_size);
    std::vector<uint8_t> stored;
    u32(stored, declared_size == 0 ? static_cast<uint32_t>(payload.size()) : declared_size);
    stored.insert(stored.end(), compressed.begin(), compressed.end());
    return record(type, form, stored, 0x00040000u);
}

static std::vector<uint8_t> grup(uint32_t label, uint32_t group_type,
                                 const std::vector<uint8_t>& children) {
    const uint32_t header_size = g_extended_tes4_headers ? 24u : 20u;
    std::vector<uint8_t> b; tag(b,"GRUP"); u32(b, header_size + static_cast<uint32_t>(children.size()));
    u32(b,label); u32(b,group_type);
    if (g_extended_tes4_headers) {
        u16(b, 0x3344);
        b.insert(b.end(), {0x55, 0x66, 0x77, 0x88, 0x99, 0xaa});
    }
    else { u16(b,0x3344); u16(b,0x5566); }
    b.insert(b.end(),children.begin(),children.end()); return b;
}

static uint32_t fourcc(const char* value) {
    return static_cast<uint32_t>(static_cast<uint8_t>(value[0])) |
        (static_cast<uint32_t>(static_cast<uint8_t>(value[1])) << 8) |
        (static_cast<uint32_t>(static_cast<uint8_t>(value[2])) << 16) |
        (static_cast<uint32_t>(static_cast<uint8_t>(value[3])) << 24);
}

int main(int argc, char** argv) {
    const bool family_dispatch = argc > 2 && std::string(argv[1]) == "--family";
    const auto family_game = family_dispatch ? keening::game_id_from_string(argv[2])
                                             : keening::GameId::Unknown;
    g_extended_tes4_headers = family_game == keening::GameId::Fo3 ||
                              family_game == keening::GameId::Fnv;
    const keening::SubRecord little_endian_fields{
        "TEST", {0x78, 0x56, 0x34, 0x12, 0xfe, 0xff, 0xff, 0xff,
                 0x00, 0x00, 0x80, 0x3f}};
    assert(keening::tes4::RecordParser::read_uint32(&little_endian_fields, 0) == 0x12345678u);
    assert(keening::tes4::RecordParser::read_int32(&little_endian_fields, 4) == -2);
    assert(keening::tes4::RecordParser::read_float(&little_endian_fields, 8) == 1.0f);

    // A later TES4 plugin layer replaces a placed reference with the same
    // FormID, may move it between cells, or delete it entirely.
    {
        keening::tes4::RecordParser parser;
        keening::tes4::WorldData world;
        world.cells.resize(2);
        world.cells[0].form_id = 0x100;
        world.cells[1].form_id = 0x200;
        const auto placed = [](keening::FormID form_id, keening::FormID cell_id,
                               float x, uint32_t flags = 0) {
            keening::ESMRecord record;
            record.type = "REFR";
            record.form_id = form_id;
            record.parent_form_id = cell_id;
            record.flags = flags;
            std::vector<uint8_t> position;
            f32(position, x); f32(position, 0.0f); f32(position, 0.0f);
            f32(position, 0.0f); f32(position, 0.0f); f32(position, 0.0f);
            record.subrecords.push_back({"DATA", std::move(position)});
            return record;
        };
        assert(parser.ingest_refr(placed(0x1234, 0x100, 10.0f), world));
        assert(world.cells[0].references.size() == 1);
        assert(world.cells[0].references.front().position.x == 10.0f);
        assert(parser.ingest_refr(placed(0x1234, 0x100, 20.0f), world));
        assert(world.cells[0].references.size() == 1);
        assert(world.cells[0].references.front().position.x == 20.0f);
        assert(parser.ingest_refr(placed(0x1234, 0x200, 30.0f), world));
        assert(world.cells[0].references.empty());
        assert(world.cells[1].references.size() == 1);
        assert(world.cells[1].references.front().position.x == 30.0f);

        auto teleport_door = placed(0x1235, 0x200, 31.0f);
        std::vector<uint8_t> teleport;
        u32(teleport, 0x100);
        f32(teleport, 140.0f); f32(teleport, -280.0f); f32(teleport, 70.0f);
        f32(teleport, 0.1f); f32(teleport, 0.2f); f32(teleport, 0.3f);
        teleport_door.subrecords.push_back({"XTEL", std::move(teleport)});
        assert(parser.ingest_refr(teleport_door, world));
        const auto& parsed_teleport = world.cells[1].references.back();
        assert(parsed_teleport.destination_reference_id == 0x100);
        assert(parsed_teleport.has_destination);
        assert(parsed_teleport.destination_position.x == 140.0f);
        assert(parsed_teleport.destination_position.y == -280.0f);
        assert(parsed_teleport.destination_position.z == 70.0f);
        assert(parsed_teleport.destination_rotation.x == 0.1f);
        assert(parsed_teleport.destination_rotation.y == 0.2f);
        assert(parsed_teleport.destination_rotation.z == 0.3f);

        assert(parser.ingest_refr(placed(0x1234, 0x200, 0.0f, 0x20), world));
        assert(world.cells[1].references.size() == 1);
        assert(world.cells[1].references.front().ref_form_id == 0x1235);
    }

    // Fallout LTEX's TNAM links to a TXST record; ICON is an editor icon, not
    // the landscape material image. Preserve both fields for the resolver.
    {
        keening::tes4::RecordParser parser;
        keening::ESMRecord ltex_record;
        ltex_record.type = "LTEX";
        ltex_record.form_id = 0x01000061;
        ltex_record.subrecords.push_back({"ICON", str("editor_icon.dds")});
        std::vector<uint8_t> texture_set_id; u32(texture_set_id, 0x01000062);
        ltex_record.subrecords.push_back({"TNAM", texture_set_id});
        std::vector<keening::tes4::LtexRecord> parsed_ltex;
        assert(parser.ingest_ltex(ltex_record, parsed_ltex));
        assert(parsed_ltex.size() == 1);
        assert(parsed_ltex.front().texture_path == "editor_icon.dds");
        assert(parsed_ltex.front().texture_set_id == 0x01000062);
        assert(parsed_ltex.front().has_texture == 1);

        keening::ESMRecord txst_record;
        txst_record.type = "TXST";
        txst_record.form_id = 0x01000062;
        txst_record.subrecords.push_back({"TX00", str("textures/landscape/terrain.dds")});
        std::vector<keening::tes4::TextureSetRecord> parsed_texture_sets;
        assert(parser.ingest_texture_set(txst_record, parsed_texture_sets));
        assert(parsed_texture_sets.size() == 1);
        assert(parsed_texture_sets.front().texture_paths.size() == 1);
        assert(parsed_texture_sets.front().texture_paths.front() == "textures/landscape/terrain.dds");
    }

    // TES4-family MISC DATA is an 8-byte value/weight pair.
    {
        keening::tes4::RecordParser parser;
        keening::ESMRecord misc_record;
        misc_record.type = "MISC";
        misc_record.form_id = 0x01000010;
        std::vector<uint8_t> data; u32(data, 125); f32(data, 0.75f);
        misc_record.subrecords.push_back({"DATA", data});
        std::vector<keening::tes4::MiscRecord> parsed_misc;
        assert(parser.ingest_misc(misc_record, parsed_misc));
        assert(parsed_misc.size() == 1);
        assert(parsed_misc.front().value == 125.0f);
        assert(parsed_misc.front().weight == 0.75f);
    }

    // FO3 NAVM packed arrays are decoded according to DATA counts while
    // retaining the fields needed by later navigation/runtime stages.
    {
        keening::tes4::RecordParser parser;
        keening::ESMRecord nav_record;
        nav_record.type = "NAVM";
        nav_record.form_id = 0x01000050;
        nav_record.subrecords.push_back({"EDID", str("TestNavmesh")});
        std::vector<uint8_t> data;
        u32(data, 0x01000051); u32(data, 3); u32(data, 1);
        u32(data, 1); u32(data, 2); u32(data, 1);
        nav_record.subrecords.push_back({"DATA", data});
        std::vector<uint8_t> vertices;
        f32(vertices, 1.0f); f32(vertices, 2.0f); f32(vertices, 3.0f);
        f32(vertices, 4.0f); f32(vertices, 5.0f); f32(vertices, 6.0f);
        f32(vertices, 7.0f); f32(vertices, 8.0f); f32(vertices, 9.0f);
        nav_record.subrecords.push_back({"NVVX", vertices});
        std::vector<uint8_t> triangles;
        u16(triangles, 0); u16(triangles, 1); u16(triangles, 2);
        u16(triangles, 0xffff); u16(triangles, 4); u16(triangles, 0xffff);
        u32(triangles, 0x12345678);
        nav_record.subrecords.push_back({"NVTR", triangles});
        std::vector<uint8_t> cover; u16(cover, 7); u16(cover, 9);
        nav_record.subrecords.push_back({"NVCA", cover});
        std::vector<uint8_t> door; u32(door, 0x01000052); u16(door, 3);
        door.push_back(0xaa); door.push_back(0xbb);
        nav_record.subrecords.push_back({"NVDP", door});
        std::vector<uint8_t> external{1, 2, 3, 4};
        u32(external, 0x01000053); u16(external, 6);
        nav_record.subrecords.push_back({"NVEX", external});
        nav_record.subrecords.push_back({"NVGD", {0xde, 0xad}});

        std::vector<keening::tes4::NavmeshRecord> navmeshes;
        assert(parser.ingest_navmesh(nav_record, navmeshes));
        assert(navmeshes.size() == 1);
        const auto& parsed = navmeshes.front();
        assert(parsed.form_id == 0x01000050 && parsed.editor_id == "TestNavmesh");
        assert(parsed.cell_id == 0x01000051);
        assert(parsed.declared_vertex_count == 3 && parsed.vertices.size() == 3);
        assert(parsed.vertices[2].x == 7.0f && parsed.vertices[2].z == 9.0f);
        assert(parsed.triangles.size() == 1);
        assert(parsed.triangles[0].vertices[2] == 2);
        assert(parsed.triangles[0].edge_neighbors[0] == -1);
        assert(parsed.triangles[0].flags == 0x12345678);
        assert(parsed.cover_data == (std::vector<int16_t>{7, 9}));
        assert(parsed.doors.size() == 1 && parsed.doors[0].reference_id == 0x01000052);
        assert(parsed.doors[0].data == 3 && parsed.doors[0].unused[1] == 0xbb);
        assert(parsed.external_connections.size() == 1);
        assert(parsed.external_connections[0].navmesh_id == 0x01000053);
        assert(parsed.external_connections[0].triangle == 6);
        assert(parsed.unknown_grid_data == (std::vector<uint8_t>{0xde, 0xad}));
    }

    {
        keening::tes4::RecordParser parser;
        keening::ESMRecord idle_record;
        idle_record.type = "IDLE";
        idle_record.form_id = 0x01000054;
        idle_record.subrecords.push_back({"EDID", str("TestIdle")});
        idle_record.subrecords.push_back({"MODL", str("Characters\\Idle.kf")});
        std::vector<uint8_t> data{5, 2, 4, 0}; u16(data, 125); data.push_back(1); data.push_back(0);
        idle_record.subrecords.push_back({"DATA", data});
        std::vector<uint8_t> related; u32(related, 0x01000055); u32(related, 0x01000056);
        idle_record.subrecords.push_back({"ANAM", related});
        idle_record.subrecords.push_back({"CTDA", {1, 2, 3}});
        idle_record.subrecords.push_back({"MODT", {4, 5}});
        std::vector<keening::tes4::IdleAnimationRecord> idles;
        assert(parser.ingest_idle_animation(idle_record, idles));
        assert(idles.size() == 1);
        assert(idles.front().form_id == 0x01000054 && idles.front().editor_id == "TestIdle");
        assert(idles.front().model_path == "Characters\\Idle.kf");
        assert(idles.front().animation_group == 5 && idles.front().looping_min == 2);
        assert(idles.front().looping_max == 4 && idles.front().replay_delay == 125);
        assert(idles.front().flags == 1);
        assert(idles.front().parent_idle_id == 0x01000055);
        assert(idles.front().previous_sibling_idle_id == 0x01000056);
        assert(idles.front().conditions == (std::vector<std::vector<uint8_t>>{{1, 2, 3}}));
        assert(idles.front().model_metadata.at("MODT") == (std::vector<uint8_t>{4, 5}));
    }

    {
        keening::tes4::RecordParser parser;
        keening::ESMRecord note_record;
        note_record.type = "NOTE";
        note_record.form_id = 0x01000057;
        note_record.subrecords.push_back({"EDID", str("TestNote")});
        note_record.subrecords.push_back({"FULL", str("Test Note")});
        note_record.subrecords.push_back({"MODL", str("Notes\\TestNote.nif")});
        note_record.subrecords.push_back({"ICON", str("Textures\\TestNote.dds")});
        note_record.subrecords.push_back({"MICO", str("Textures\\TestNoteSmall.dds")});
        note_record.subrecords.push_back({"DATA", {1}});
        std::vector<uint8_t> quest; u32(quest, 0x01000058);
        note_record.subrecords.push_back({"ONAM", quest});
        note_record.subrecords.push_back({"XNAM", str("Textures\\Note.dds")});
        std::vector<uint8_t> topic; u32(topic, 0x01000059);
        note_record.subrecords.push_back({"TNAM", topic});
        std::vector<uint8_t> sound; u32(sound, 0x0100005a);
        note_record.subrecords.push_back({"SNAM", sound});
        std::vector<uint8_t> pickup; u32(pickup, 0x0100005b);
        note_record.subrecords.push_back({"YNAM", pickup});
        std::vector<uint8_t> drop; u32(drop, 0x0100005c);
        note_record.subrecords.push_back({"ZNAM", drop});
        std::vector<keening::tes4::NoteRecord> notes;
        assert(parser.ingest_note(note_record, notes));
        assert(notes.size() == 1);
        const auto& parsed = notes.front();
        assert(parsed.editor_id == "TestNote" && parsed.display_name == "Test Note");
        assert(parsed.model_path == "Notes\\TestNote.nif");
        assert(parsed.icon_path == "Textures\\TestNote.dds");
        assert(parsed.small_icon_path == "Textures\\TestNoteSmall.dds");
        assert(parsed.note_type == 1 && parsed.quest_ids == (std::vector<uint32_t>{0x01000058}));
        assert(parsed.texture_path == "Textures\\Note.dds");
        assert(parsed.text_or_topic_data == topic);
        assert(parsed.sound_or_npc_id == 0x0100005a);
        assert(parsed.pickup_sound_id == 0x0100005b && parsed.drop_sound_id == 0x0100005c);

        for (auto& subrecord : note_record.subrecords)
            if (subrecord.type == "TNAM") subrecord.data = str("Readable note text");
        notes.clear();
        assert(parser.ingest_note(note_record, notes));
        assert(notes.front().text_or_topic_data == str("Readable note text"));
    }

    {
        keening::tes4::RecordParser parser;
        keening::ESMRecord term_record;
        term_record.type = "TERM";
        term_record.form_id = 0x0100005d;
        term_record.subrecords.push_back({"EDID", str("TestTerminal")});
        term_record.subrecords.push_back({"FULL", str("Test Terminal")});
        term_record.subrecords.push_back({"DESC", str("Test description")});
        term_record.subrecords.push_back({"MODL", str("Terminals\\Test.nif")});
        std::vector<uint8_t> id; u32(id, 0x0100005e);
        term_record.subrecords.push_back({"SCRI", id});
        id.clear(); u32(id, 0x0100005f);
        term_record.subrecords.push_back({"SNAM", id});
        id.clear(); u32(id, 0x01000060);
        term_record.subrecords.push_back({"PNAM", id});
        term_record.subrecords.push_back({"DNAM", {3, 0x05, 2, 0}});
        term_record.subrecords.push_back({"ITXT", str("Open door")});
        term_record.subrecords.push_back({"RNAM", str("Door unlocked")});
        term_record.subrecords.push_back({"ANAM", {0x03}});
        id.clear(); u32(id, 0x01000061);
        term_record.subrecords.push_back({"INAM", id});
        id.clear(); u32(id, 0x01000062);
        term_record.subrecords.push_back({"TNAM", id});
        term_record.subrecords.push_back({"CTDA", {1, 2, 3}});
        term_record.subrecords.push_back({"SCDA", {4, 5, 6}});
        term_record.subrecords.push_back({"ITXT", str("Read note")});
        term_record.subrecords.push_back({"RNAM", str("Note added")});
        term_record.subrecords.push_back({"ANAM", {0x01}});
        std::vector<keening::tes4::TerminalRecord> terminals;
        assert(parser.ingest_terminal(term_record, terminals));
        assert(terminals.size() == 1);
        const auto& parsed = terminals.front();
        assert(parsed.form_id == 0x0100005d && parsed.editor_id == "TestTerminal");
        assert(parsed.display_name == "Test Terminal" && parsed.description == "Test description");
        assert(parsed.model_path == "Terminals\\Test.nif");
        assert(parsed.script_id == 0x0100005e && parsed.looping_sound_id == 0x0100005f);
        assert(parsed.password_note_id == 0x01000060);
        assert(parsed.hacking_difficulty == 3 && parsed.flags == 0x05 && parsed.server_type == 2);
        assert(parsed.menu_items.size() == 2);
        assert(parsed.menu_items[0].text == "Open door");
        assert(parsed.menu_items[0].result_text == "Door unlocked");
        assert(parsed.menu_items[0].flags == 0x03);
        assert(parsed.menu_items[0].display_note_id == 0x01000061);
        assert(parsed.menu_items[0].submenu_id == 0x01000062);
        assert(parsed.menu_items[0].conditions == (std::vector<std::vector<uint8_t>>{{1, 2, 3}}));
        assert(parsed.menu_items[0].script_subrecords.size() == 1);
        assert(parsed.menu_items[0].script_subrecords[0].first == "SCDA");
        assert(parsed.menu_items[1].text == "Read note");
        assert(parsed.menu_items[1].flags == 0x01);
    }

    {
        keening::tes4::RecordParser parser;
        keening::ESMRecord marker_record;
        marker_record.type = "IDLM";
        marker_record.form_id = 0x01000063;
        marker_record.subrecords.push_back({"EDID", str("TestIdleMarker")});
        marker_record.subrecords.push_back({"OBND", {1, 2, 3, 4}});
        marker_record.subrecords.push_back({"IDLF", {0x05}});
        marker_record.subrecords.push_back({"IDLC", {2, 0, 0, 0}});
        std::vector<uint8_t> timer; f32(timer, 1.25f);
        marker_record.subrecords.push_back({"IDLT", timer});
        std::vector<uint8_t> animation_ids; u32(animation_ids, 0x01000064);
        u32(animation_ids, 0x01000065);
        marker_record.subrecords.push_back({"IDLA", animation_ids});
        std::vector<keening::tes4::IdleMarkerRecord> markers;
        assert(parser.ingest_idle_marker(marker_record, markers));
        assert(markers.size() == 1);
        const auto& parsed = markers.front();
        assert(parsed.form_id == 0x01000063 && parsed.editor_id == "TestIdleMarker");
        assert(parsed.object_bounds_data == (std::vector<uint8_t>{1, 2, 3, 4}));
        assert(parsed.flags == 0x05 && parsed.declared_animation_count == 2);
        assert(parsed.animation_count_data == (std::vector<uint8_t>{2, 0, 0, 0}));
        assert(parsed.idle_timer_setting == 1.25f);
        assert(parsed.animation_ids == (std::vector<uint32_t>{0x01000064, 0x01000065}));
        assert(parsed.raw_animation_blocks.size() == 1);
    }

    {
        keening::tes4::RecordParser parser;
        keening::ESMRecord actor_value_record;
        actor_value_record.type = "AVIF";
        actor_value_record.form_id = 0x01000066;
        actor_value_record.subrecords.push_back({"EDID", str("ActionPoints")});
        actor_value_record.subrecords.push_back({"FULL", str("Action Points")});
        actor_value_record.subrecords.push_back({"DESC", str("Points used for actions")});
        actor_value_record.subrecords.push_back({"ICON", str("Textures\\AP.dds")});
        actor_value_record.subrecords.push_back({"MICO", str("Textures\\APSmall.dds")});
        actor_value_record.subrecords.push_back({"ANAM", str("AP")});
        std::vector<keening::tes4::ActorValueInfoRecord> values;
        assert(parser.ingest_actor_value_info(actor_value_record, values));
        assert(values.size() == 1);
        assert(values.front().form_id == 0x01000066);
        assert(values.front().editor_id == "ActionPoints");
        assert(values.front().display_name == "Action Points");
        assert(values.front().description == "Points used for actions");
        assert(values.front().icon_path == "Textures\\AP.dds");
        assert(values.front().small_icon_path == "Textures\\APSmall.dds");
        assert(values.front().short_name == "AP");
    }

    {
        keening::tes4::RecordParser parser;
        keening::ESMRecord voice_record;
        voice_record.type = "VTYP";
        voice_record.form_id = 0x01000067;
        voice_record.subrecords.push_back({"EDID", str("FemaleDefault")});
        voice_record.subrecords.push_back({"DNAM", {0x03}});
        std::vector<keening::tes4::VoiceTypeRecord> voices;
        assert(parser.ingest_voice_type(voice_record, voices));
        assert(voices.size() == 1 && voices.front().form_id == 0x01000067);
        assert(voices.front().editor_id == "FemaleDefault" && voices.front().flags == 0x03);
    }

    {
        keening::tes4::RecordParser parser;
        keening::ESMRecord animated_record;
        animated_record.type = "ANIO";
        animated_record.form_id = 0x01000068;
        animated_record.subrecords.push_back({"EDID", str("AnimatedDoor")});
        animated_record.subrecords.push_back({"MODL", str("Doors\\Animated.nif")});
        std::vector<uint8_t> animation; u32(animation, 0x01000069);
        animated_record.subrecords.push_back({"DATA", animation});
        animated_record.subrecords.push_back({"MODT", {1, 2, 3}});
        std::vector<keening::tes4::AnimatedObjectRecord> objects;
        assert(parser.ingest_animated_object(animated_record, objects));
        assert(objects.size() == 1);
        assert(objects.front().form_id == 0x01000068);
        assert(objects.front().editor_id == "AnimatedDoor");
        assert(objects.front().model_path == "Doors\\Animated.nif");
        assert(objects.front().idle_animation_id == 0x01000069);
        assert(objects.front().model_metadata.at("MODT") == (std::vector<uint8_t>{1, 2, 3}));
    }

    // Oblivion ENIT ends after value/flags; Fallout extends it with
    // withdrawal, addiction chance, and consume sound FormIDs.
    for (const auto game : {keening::GameId::Tes4, keening::GameId::Fo3,
                            keening::GameId::Fnv}) {
        keening::tes4::RecordParser parser;
        keening::ESMRecord alchemy_record;
        alchemy_record.type = "ALCH";
        alchemy_record.form_id = 0x01000011;
        alchemy_record.subrecords.push_back({"FULL", str("Test Potion")});
        alchemy_record.subrecords.push_back({"ICON", str("Textures\\Potion.dds")});
        alchemy_record.subrecords.push_back({"MICO", str("Textures\\PotionSmall.dds")});
        std::vector<uint8_t> data; f32(data, 0.5f);
        alchemy_record.subrecords.push_back({"DATA", data});
        std::vector<uint8_t> enit; u32(enit, 75); enit.push_back(0x02);
        enit.insert(enit.end(), 3, 0);
        if (game != keening::GameId::Tes4) {
            u32(enit, 0x01000021); f32(enit, 0.25f); u32(enit, 0x01000022);
        }
        alchemy_record.subrecords.push_back({"ENIT", enit});
        std::vector<uint8_t> effect_id; u32(effect_id, 0x01000031);
        alchemy_record.subrecords.push_back({"EFID", effect_id});
        std::vector<uint8_t> effect_data; u32(effect_data, 4); u32(effect_data, 2);
        u32(effect_data, 9); u32(effect_data, 1); u32(effect_data, 16);
        alchemy_record.subrecords.push_back({"EFIT", effect_data});
        std::vector<uint8_t> consume; u32(consume, 0x01000041);
        alchemy_record.subrecords.push_back({"YNAM", consume});
        std::vector<uint8_t> drop; u32(drop, 0x01000042);
        alchemy_record.subrecords.push_back({"ZNAM", drop});
        std::vector<keening::tes4::AlchemyRecord> parsed_alchemy;
        assert(parser.ingest_alchemy(alchemy_record, parsed_alchemy, game));
        assert(parsed_alchemy.size() == 1);
        const auto& potion = parsed_alchemy.front();
        assert(potion.weight == 0.5f && potion.value == 75 && potion.flags == 0x02);
        assert(potion.icon_path == "Textures\\Potion.dds");
        assert(potion.small_icon_path == "Textures\\PotionSmall.dds");
        assert(potion.effects.size() == 1 && potion.effects[0].effect_id == 0x01000031);
        assert(potion.effects[0].data == effect_data);
        assert(potion.pickup_sound_id == 0x01000041 && potion.drop_sound_id == 0x01000042);
        if (game == keening::GameId::Tes4) {
            assert(enit.size() == 8);
            assert(potion.withdrawal_effect_id == 0 && potion.consume_sound_id == 0);
        } else {
            assert(enit.size() == 20);
            assert(potion.withdrawal_effect_id == 0x01000021);
            assert(potion.addiction_chance == 0.25f);
            assert(potion.consume_sound_id == 0x01000022);
        }
    }

    // Oblivion INGR stores weight in DATA and value/flags in ENIT. Preserve
    // the separately identified effect records and any later ENIT bytes.
    for (const auto game : {keening::GameId::Tes4, keening::GameId::Fo3,
                            keening::GameId::Fnv}) {
        keening::tes4::RecordParser parser;
        keening::ESMRecord ingredient_record;
        ingredient_record.type = "INGR";
        ingredient_record.form_id = 0x01000043;
        ingredient_record.subrecords.push_back({"ICON", str("Textures\\Ingredient.dds")});
        std::vector<uint8_t> data; f32(data, 0.35f);
        ingredient_record.subrecords.push_back({"DATA", data});
        std::vector<uint8_t> enit; u32(enit, 55); enit.push_back(0x02);
        enit.insert(enit.end(), 3, 0);
        if (game != keening::GameId::Tes4) {
            u32(enit, 0x01000044); f32(enit, 0.5f); u32(enit, 0x01000045);
        }
        ingredient_record.subrecords.push_back({"ENIT", enit});
        std::vector<uint8_t> effect_id; u32(effect_id, 0x01000046);
        ingredient_record.subrecords.push_back({"EFID", effect_id});
        const std::vector<uint8_t> effect_data{1, 2, 3, 4, 5, 6};
        ingredient_record.subrecords.push_back({"EFIT", effect_data});
        const std::vector<uint8_t> condition{7, 8, 9};
        ingredient_record.subrecords.push_back({"CTDA", condition});
        std::vector<keening::tes4::IngredientRecord> parsed_ingredients;
        assert(parser.ingest_ingredient(ingredient_record, parsed_ingredients));
        assert(parsed_ingredients.size() == 1);
        const auto& ingredient = parsed_ingredients.front();
        assert(ingredient.weight == 0.35f && ingredient.value == 55 && ingredient.flags == 0x02);
        assert(ingredient.icon_path == "Textures\\Ingredient.dds");
        assert(ingredient.effects.size() == 1 && ingredient.effects[0].effect_id == 0x01000046);
        assert(ingredient.effects[0].data == effect_data);
        const std::vector<std::vector<uint8_t>> expected_ingredient_conditions{condition};
        assert(ingredient.effects[0].conditions == expected_ingredient_conditions);
        if (game == keening::GameId::Tes4) {
            assert(ingredient.extended_enit_data.empty());
        } else {
            assert(ingredient.extended_enit_data.size() == 12);
        }
    }

    // SPIT and ENIT use fixed 16-byte headers; effect identity is a separate
    // EFID FormID, followed by game-specific EFIT and optional CTDA bytes.
    {
        keening::tes4::RecordParser parser;
        keening::ESMRecord spell_record;
        spell_record.type = "SPEL";
        spell_record.form_id = 0x01000051;
        spell_record.subrecords.push_back({"EDID", str("TestSpell")});
        std::vector<uint8_t> spit; u32(spit, 2); u32(spit, 35); u32(spit, 4);
        spit.push_back(0x11); spit.insert(spit.end(), 3, 0);
        spell_record.subrecords.push_back({"SPIT", spit});
        std::vector<uint8_t> effect_id; u32(effect_id, 0x01000052);
        spell_record.subrecords.push_back({"EFID", effect_id});
        std::vector<uint8_t> effect_data; u32(effect_data, 9); u32(effect_data, 1);
        u32(effect_data, 5); u32(effect_data, 2); u32(effect_data, 16);
        spell_record.subrecords.push_back({"EFIT", effect_data});
        const std::vector<uint8_t> condition{1, 2, 3, 4, 5};
        spell_record.subrecords.push_back({"CTDA", condition});
        std::vector<keening::tes4::SpellRecord> parsed_spells;
        assert(parser.ingest_spell(spell_record, parsed_spells));
        assert(parsed_spells.size() == 1);
        const auto& spell = parsed_spells.front();
        assert(spell.type == 2 && spell.cost == 35 && spell.level == 4 && spell.flags == 0x11);
        assert(spell.effects.size() == 1 && spell.effects[0].effect_id == 0x01000052);
        assert(spell.effects[0].data == effect_data);
        const std::vector<std::vector<uint8_t>> expected_conditions{condition};
        assert(spell.effects[0].conditions == expected_conditions);

        keening::ESMRecord enchantment_record;
        enchantment_record.type = "ENCH";
        enchantment_record.form_id = 0x01000061;
        std::vector<uint8_t> enit; u32(enit, 3); u32(enit, 1600); u32(enit, 120);
        enit.push_back(0x01); enit.insert(enit.end(), 3, 0);
        enchantment_record.subrecords.push_back({"ENIT", enit});
        enchantment_record.subrecords.push_back({"EFID", effect_id});
        enchantment_record.subrecords.push_back({"EFIT", effect_data});
        std::vector<keening::tes4::EnchantmentRecord> parsed_enchantments;
        assert(parser.ingest_enchantment(enchantment_record, parsed_enchantments));
        assert(parsed_enchantments.size() == 1);
        const auto& enchantment = parsed_enchantments.front();
        assert(enchantment.type == 3 && enchantment.charge == 1600);
        assert(enchantment.cost == 120 && enchantment.flags == 0x01);
        assert(enchantment.effects.size() == 1 &&
               enchantment.effects[0].effect_id == 0x01000052);
        assert(enchantment.effects[0].data == effect_data);
    }

    // Fallout creature sounds are grouped by event; each CSDI sound carries
    // its following CSDC selection chance.
    for (const auto game : {keening::GameId::Fo3, keening::GameId::Fnv}) {
        keening::tes4::RecordParser parser;
        keening::ESMRecord creature_record;
        creature_record.type = "CREA";
        creature_record.form_id = 0x01000071;
        std::vector<uint8_t> creature_data{4, 60, 50, 40};
        u16(creature_data, 100); u16(creature_data, 0); u16(creature_data, 11);
        creature_data.insert(creature_data.end(), {70, 60, 50, 40, 30, 20, 10});
        creature_record.subrecords.push_back({"DATA", creature_data});
        std::vector<uint8_t> sound_type; u32(sound_type, 6);
        creature_record.subrecords.push_back({"CSDT", sound_type});
        std::vector<uint8_t> sound_id; u32(sound_id, 0x01000072);
        creature_record.subrecords.push_back({"CSDI", sound_id});
        creature_record.subrecords.push_back({"CSDC", {35}});
        sound_id.clear(); u32(sound_id, 0x01000073);
        creature_record.subrecords.push_back({"CSDI", sound_id});
        creature_record.subrecords.push_back({"CSDC", {65}});
        sound_type.clear(); u32(sound_type, 8);
        creature_record.subrecords.push_back({"CSDT", sound_type});
        sound_id.clear(); u32(sound_id, 0x01000074);
        creature_record.subrecords.push_back({"CSDI", sound_id});
        creature_record.subrecords.push_back({"CSDC", {100}});

        std::vector<keening::tes4::CreatureRecord> parsed_creatures;
        assert(parser.ingest_creature(creature_record, parsed_creatures, game));
        assert(parsed_creatures.size() == 1);
        const auto& creature = parsed_creatures.front();
        assert(creature.creature_type == 4 && creature.attributes.health == 100);
        assert(creature.base_damage == 11);
        assert(creature.sound_groups.size() == 2);
        assert(creature.sound_groups[0].type == 6);
        assert(creature.sound_groups[0].sounds.size() == 2);
        assert(creature.sound_groups[0].sounds[0].sound_id == 0x01000072);
        assert(creature.sound_groups[0].sounds[0].chance == 35);
        assert(creature.sound_groups[0].sounds[1].sound_id == 0x01000073);
        assert(creature.sound_groups[0].sounds[1].chance == 65);
        assert(creature.sound_groups[1].type == 8);
        assert(creature.sound_groups[1].sounds.size() == 1);
        assert(creature.sound_groups[1].sounds[0].chance == 100);
    }

    // Oblivion uses legacy 8-byte LVLO rows and packs one list flag into the
    // high bit of LVLD; FO3 uses 12-byte rows and a separate LVLF field.
    {
        keening::tes4::RecordParser parser;
        keening::ESMRecord oblivion_list;
        oblivion_list.type = "LVLC";
        oblivion_list.form_id = 0x01000020;
        oblivion_list.subrecords.push_back({"EDID", str("LegacyCreatureList")});
        oblivion_list.subrecords.push_back({"LVLD", {0x85}});
        std::vector<uint8_t> legacy_entry;
        u16(legacy_entry, 7); u16(legacy_entry, 0); u32(legacy_entry, 0x01000123);
        oblivion_list.subrecords.push_back({"LVLO", legacy_entry});
        std::vector<keening::tes4::LeveledListRecord> parsed_lists;
        assert(parser.ingest_leveled_list(oblivion_list, parsed_lists, keening::GameId::Tes4));
        assert(parsed_lists.size() == 1);
        const auto& legacy = parsed_lists.back();
        assert(legacy.kind == keening::tes4::LeveledListRecord::Kind::Creature);
        assert(legacy.chance_none == 5 && legacy.flags == 1);
        assert(legacy.entries.size() == 1 && legacy.entries[0].level == 7);
        assert(legacy.entries[0].form_id == 0x01000123 && legacy.entries[0].count == 1);

        keening::ESMRecord fo3_list;
        fo3_list.type = "LVLN";
        fo3_list.form_id = 0x02000030;
        fo3_list.subrecords.push_back({"LVLD", {0x85}});
        fo3_list.subrecords.push_back({"LVLF", {0x02}});
        std::vector<uint8_t> global; u32(global, 0x02000456);
        fo3_list.subrecords.push_back({"LVLG", global});
        std::vector<uint8_t> modern_entry;
        u16(modern_entry, 12); u16(modern_entry, 0); u32(modern_entry, 0x02000789);
        u16(modern_entry, 3); u16(modern_entry, 0);
        fo3_list.subrecords.push_back({"LVLO", modern_entry});
        assert(parser.ingest_leveled_list(fo3_list, parsed_lists, keening::GameId::Fo3));
        const auto& modern = parsed_lists.back();
        assert(modern.kind == keening::tes4::LeveledListRecord::Kind::Npc);
        assert(modern.chance_none == 0x85 && modern.flags == 0x02);
        assert(modern.chance_global_id == 0x02000456);
        assert(modern.entries.size() == 1 && modern.entries[0].level == 12);
        assert(modern.entries[0].form_id == 0x02000789 && modern.entries[0].count == 3);
    }

    // TES4 LAND stores a 33x33 signed-delta VHGT grid, byte vertex arrays,
    // an optional FormID texture table, and BTXT/ATXT landscape layers.
    {
        keening::tes4::RecordParser land_parser;
        keening::ESMRecord land_record;
        land_record.type = "LAND";
        land_record.form_id = 0x01000055;
        land_record.parent_form_id = 0x01000001;
        land_record.group_path = {{0x42, 1, 0, 0, {}},
                                  {0x01000001, 6, 0, 0, {}},
                                  {0x01000001, 9, 0, 0, {}}};
        std::vector<uint8_t> data; u32(data, 0x7); land_record.subrecords.push_back({"DATA", data});
        std::vector<uint8_t> heights; f32(heights, 1.0f); heights.resize(4 + 33 * 33 + 3, 0);
        heights[4] = 1; heights[5] = 2; heights[4 + 33] = 3;
        land_record.subrecords.push_back({"VHGT", heights});
        land_record.subrecords.push_back({"VNML", std::vector<uint8_t>(33 * 33 * 3, 0x7f)});
        land_record.subrecords.push_back({"VCLR", std::vector<uint8_t>(33 * 33 * 3, 0x40)});
        std::vector<uint8_t> texture_ids; u32(texture_ids, 0x01000099);
        land_record.subrecords.push_back({"VTEX", texture_ids});
        std::vector<uint8_t> layer; u32(layer, 0x010000aa); layer.insert(layer.end(), {2, 0}); u16(layer, 1);
        land_record.subrecords.push_back({"ATXT", layer});
        std::vector<uint8_t> alpha; u16(alpha, 17); u16(alpha, 0); f32(alpha, 0.5f);
        land_record.subrecords.push_back({"VTXT", alpha});
        std::vector<keening::tes4::LandRecord> parsed_lands;
        assert(land_parser.ingest_land(land_record, parsed_lands));
        assert(parsed_lands.size() == 1);
        const auto& land = parsed_lands.front();
        assert(land.form_id == 0x01000055 && land.flags == 0x7);
        assert(land.cell_id == 0x01000001 && land.worldspace_id == 0x42);
        assert(land.height_gradients.size() == 1089 && land.height_gradients[1] == 2);
        assert(land.heightmap[0] == 16.0f && land.heightmap[1] == 32.0f && land.heightmap[33] == 40.0f);
        assert(land.has_normals && land.normals.size() == 3267 && land.normals[0] == 0x7f);
        assert(land.has_colors && land.colors.size() == 3267 && land.colors[0] == 0x40);
        assert(land.has_textures && land.textures == std::vector<keening::FormID>{0x01000099});
        assert(land.has_layers && land.layers.size() == 1 && land.layers[0].alpha);
        assert(land.layers[0].texture_id == 0x010000aa && land.layers[0].quadrant == 2);
        assert(land.layers[0].alpha_vertices.size() == 1);
        assert(land.layers[0].alpha_vertices[0].position == 17 && land.layers[0].alpha_vertices[0].opacity == 0.5f);

        keening::tes4::WorldData indexed_world;
        keening::tes4::CellRecord cell;
        cell.form_id = land.cell_id; cell.worldspace_id = 0x42;
        cell.is_interior = false; cell.grid_x = -17; cell.grid_y = 23;
        indexed_world.cells.push_back(cell);
        indexed_world.lands = parsed_lands;
        land_parser.build_indexes(indexed_world);
        assert(indexed_world.cells[0].land_id == land.form_id);
        assert(indexed_world.lands[0].grid_x == -17 && indexed_world.lands[0].grid_y == 23);
        assert(indexed_world.lands_by_id.at(land.form_id) == &indexed_world.lands[0]);
        assert(indexed_world.lands_by_cell_id.at(cell.form_id) == &indexed_world.lands[0]);
        assert(indexed_world.lands_by_grid.at("-17_23") == &indexed_world.lands[0]);
        assert(indexed_world.lands_by_world_grid.at("66:-17_23") == &indexed_world.lands[0]);
    }

    std::string fixture_name = "kagrenac_tes4_oblivion_test";
    if (argc > 2 && std::string(argv[1]) == "--family")
        fixture_name += "_" + std::string(argv[2]);
    const fs::path path = fs::temp_directory_path() / (fixture_name + ".esp");
    std::vector<uint8_t> file;

    // TES4 header record. HEDR = version, record count, next object ID.
    std::vector<uint8_t> header_payload;
    std::vector<uint8_t> hedr; u32(hedr,1); u32(hedr,2); u32(hedr,0x12345678); sub(header_payload,"HEDR",hedr);
    sub(header_payload,"CNAM",str("Kagrenac Test"));
    sub(header_payload,"SNAM",str("Synthetic Oblivion plugin"));
    sub(header_payload,"MAST",str("Oblivion.esm")); std::vector<uint8_t> master_size(8,0); sub(header_payload,"DATA",master_size);
    auto header = record("TES4",0,header_payload,0x1); file.insert(file.end(),header.begin(),header.end());

    std::vector<uint8_t> stat_payload;
    sub(stat_payload,"EDID",str("TestStatic"));
    sub(stat_payload,"FULL",str("Test Static"));
    sub(stat_payload,"MODL",str("Meshes\\Test\\Test.nif"));
    sub_extended(stat_payload, "OBND", std::vector<uint8_t>(70000, 0x5a));
    auto stat = compressed_record("STAT",0x01000001,stat_payload);

    // A common TES4 record outside our semantic registry proves that unknown
    // types remain visible to the coverage report rather than being discarded.
    std::vector<uint8_t> unknown_payload; sub(unknown_payload,"EDID",str("TestUnknown"));
    auto unknown = record("ZZZZ",0x01000002,unknown_payload);
    stat.insert(stat.end(), unknown.begin(), unknown.end());
    auto top_group = grup(fourcc("STAT"), 0, stat);
    file.insert(file.end(),top_group.begin(),top_group.end());

    std::vector<uint8_t> movable_static_payload;
    sub(movable_static_payload, "EDID", str("TestMovableStatic"));
    std::vector<uint8_t> movable_bounds;
    for (const int16_t value : {-10, -20, -30, 10, 20, 30})
        u16(movable_bounds, static_cast<uint16_t>(value));
    sub(movable_static_payload, "OBND", movable_bounds);
    sub(movable_static_payload, "FULL", str("Test Movable Static"));
    sub(movable_static_payload, "MODL", str("Meshes\\Test\\Movable.nif"));
    sub(movable_static_payload, "MODT", {0xaa, 0xbb, 0xcc});
    sub(movable_static_payload, "MODS", {0x10, 0x20});
    sub(movable_static_payload, "DATA", {0x05});
    std::vector<uint8_t> movable_sound; u32(movable_sound, 0x01000049);
    sub(movable_static_payload, "SNAM", movable_sound);
    sub(movable_static_payload, "DEST", {0x01, 0x02, 0x03, 0x04});
    sub(movable_static_payload, "DSTD", {0x05, 0x06});
    auto movable_static_record = record("MSTT", 0x01000004, movable_static_payload);
    auto movable_static_group = grup(fourcc("MSTT"), 0, movable_static_record);
    file.insert(file.end(), movable_static_group.begin(), movable_static_group.end());

    std::vector<uint8_t> collection_payload;
    sub(collection_payload, "EDID", str("TestStaticCollection"));
    std::vector<uint8_t> collection_bounds;
    for (const int16_t value : {-100, -200, -300, 100, 200, 300})
        u16(collection_bounds, static_cast<uint16_t>(value));
    sub(collection_payload, "OBND", collection_bounds);
    sub(collection_payload, "MODL", str("Meshes\\Collections\\Test.nif"));
    sub(collection_payload, "MODT", {0x31, 0x32});
    std::vector<uint8_t> collection_part; u32(collection_part, 0x01000001);
    sub(collection_payload, "ONAM", collection_part);
    std::vector<uint8_t> collection_placements;
    const std::array<std::array<float, 7>, 2> first_part_placements{{
        {1.0f, 2.0f, 3.0f, 0.1f, 0.2f, 0.3f, 1.0f},
        {4.0f, 5.0f, 6.0f, 0.4f, 0.5f, 0.6f, 0.75f}}};
    for (const auto& placement : first_part_placements)
        for (const float value : placement) f32(collection_placements, value);
    sub(collection_payload, "DATA", collection_placements);
    collection_part.clear(); u32(collection_part, 0x01000004);
    sub(collection_payload, "ONAM", collection_part);
    collection_placements.clear();
    for (const float value : std::array<float, 7>{-1.0f, -2.0f, -3.0f, 0.0f, 0.5f, 1.0f, 2.0f})
        f32(collection_placements, value);
    sub(collection_payload, "DATA", collection_placements);
    sub(collection_payload, "CNAM", {0xde, 0xad});
    const auto collection_group = grup(fourcc("SCOL"), 0,
        record("SCOL", 0x01000099, collection_payload));
    file.insert(file.end(), collection_group.begin(), collection_group.end());

    std::vector<uint8_t> form_list_payload;
    sub(form_list_payload, "EDID", str("TestFormList"));
    std::vector<uint8_t> form_list_entry; u32(form_list_entry, 0x01000004);
    sub(form_list_payload, "LNAM", form_list_entry);
    form_list_entry.clear(); u32(form_list_entry, 0);
    sub(form_list_payload, "LNAM", form_list_entry);
    form_list_entry.clear(); u32(form_list_entry, 0x01000049);
    sub(form_list_payload, "LNAM", form_list_entry);
    const auto form_list_group = grup(fourcc("FLST"), 0,
        record("FLST", 0x01000097, form_list_payload));
    file.insert(file.end(), form_list_group.begin(), form_list_group.end());

    std::vector<uint8_t> full_key_payload;
    sub(full_key_payload, "EDID", str("TestKey"));
    std::vector<uint8_t> key_bounds;
    for (const auto value : std::array<int16_t, 6>{-1, -2, -3, 1, 2, 3}) u16(key_bounds, static_cast<uint16_t>(value));
    sub(full_key_payload, "OBND", key_bounds);
    sub(full_key_payload, "FULL", str("Test Key"));
    sub(full_key_payload, "MODL", str("Meshes\\Keys\\TestKey.nif"));
    sub(full_key_payload, "MODT", {0x11, 0x22});
    sub(full_key_payload, "ICON", str("Menus\\Icons\\TestKey.dds"));
    sub(full_key_payload, "MICO", str("Menus\\Icons\\TestKeySmall.dds"));
    std::vector<uint8_t> key_script_ref; u32(key_script_ref, 0x010000a1); sub(full_key_payload, "SCRI", key_script_ref);
    std::vector<uint8_t> key_pickup_sound; u32(key_pickup_sound, 0x010000a2); sub(full_key_payload, "YNAM", key_pickup_sound);
    std::vector<uint8_t> key_drop_sound; u32(key_drop_sound, 0x010000a3); sub(full_key_payload, "ZNAM", key_drop_sound);
    std::vector<uint8_t> key_data_payload; u32(key_data_payload, 25); f32(key_data_payload, 0.5f); sub(full_key_payload, "DATA", key_data_payload);
    sub(full_key_payload, "DEST", {0xaa, 0xbb});
    const auto key_group = grup(fourcc("KEYM"), 0, record("KEYM", 0x01000098, full_key_payload));
    file.insert(file.end(), key_group.begin(), key_group.end());

    std::vector<uint8_t> weather_payload;
    sub(weather_payload, "EDID", str("TestWeather"));
    std::vector<uint8_t> image_space; u32(image_space, 0x01000041);
    sub(weather_payload, "\0IAD", image_space);
    sub(weather_payload, "DNAM", str("Textures\\Sky\\Cloud0.dds"));
    sub(weather_payload, "CNAM", str("Textures\\Sky\\Cloud1.dds"));
    sub(weather_payload, "ANAM", str("Textures\\Sky\\Cloud2.dds"));
    sub(weather_payload, "BNAM", str("Textures\\Sky\\Cloud3.dds"));
    sub(weather_payload, "ONAM", {10, 20, 30, 40});
    std::vector<uint8_t> cloud_colors(64);
    for (size_t i = 0; i < cloud_colors.size(); ++i) cloud_colors[i] = static_cast<uint8_t>(i);
    sub(weather_payload, "PNAM", cloud_colors);
    std::vector<uint8_t> weather_colors(160);
    for (size_t i = 0; i < weather_colors.size(); ++i) weather_colors[i] = static_cast<uint8_t>(i + 1);
    sub(weather_payload, "NAM0", weather_colors);
    std::vector<uint8_t> fog; for (float value : {1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f}) f32(fog, value);
    sub(weather_payload, "FNAM", fog);
    std::vector<uint8_t> weather_data{1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 4, 12, 13, 14};
    sub(weather_payload, "DATA", weather_data);
    std::vector<uint8_t> weather_sound; u32(weather_sound, 0x01000042); u32(weather_sound, 3);
    sub(weather_payload, "SNAM", weather_sound);
    sub(weather_payload, "INAM", std::vector<uint8_t>(304, 0xaa));
    auto weather_record = record("WTHR", 0x01000040, weather_payload);
    auto weather_group = grup(fourcc("WTHR"), 0, weather_record);
    file.insert(file.end(), weather_group.begin(), weather_group.end());

    std::vector<uint8_t> fnv_weather_payload;
    sub(fnv_weather_payload, "EDID", str("TestFNVWeather"));
    std::vector<uint8_t> fnv_image_space; u32(fnv_image_space, 0x0100004a);
    sub(fnv_weather_payload, "\4IAD", fnv_image_space);
    fnv_image_space.clear(); u32(fnv_image_space, 0x0100004b);
    sub(fnv_weather_payload, "\5IAD", fnv_image_space);
    std::vector<uint8_t> fnv_weather_colors(240);
    for (size_t i = 0; i < fnv_weather_colors.size(); ++i)
        fnv_weather_colors[i] = static_cast<uint8_t>(i + 1);
    sub(fnv_weather_payload, "NAM0", fnv_weather_colors);
    const auto fnv_weather_record = record("WTHR", 0x0100004c, fnv_weather_payload);
    const auto fnv_weather_group = grup(fourcc("WTHR"), 0, fnv_weather_record);
    file.insert(file.end(), fnv_weather_group.begin(), fnv_weather_group.end());

    std::vector<uint8_t> climate_payload;
    sub(climate_payload, "EDID", str("TestClimate"));
    std::vector<uint8_t> weather_list; u32(weather_list, 0x01000040); u32(weather_list, 65);
    u32(weather_list, 0x01000043); u32(weather_list, 0x01000044); u32(weather_list, 35); u32(weather_list, 0);
    sub(climate_payload, "WLST", weather_list);
    sub(climate_payload, "FNAM", str("Textures\\Sky\\Sun.dds"));
    sub(climate_payload, "GNAM", str("Textures\\Sky\\Glare.dds"));
    sub(climate_payload, "TNAM", {6, 7, 18, 19, 20, 8});
    auto climate_record = record("CLMT", 0x01000045, climate_payload);
    auto climate_group = grup(fourcc("CLMT"), 0, climate_record);
    file.insert(file.end(), climate_group.begin(), climate_group.end());

    std::vector<uint8_t> water_payload;
    sub(water_payload, "EDID", str("TestWater"));
    sub(water_payload, "FULL", str("Synthetic Water"));
    sub(water_payload, "NNAM", str("Textures\\Water\\Noise.dds"));
    sub(water_payload, "ANAM", {192});
    sub(water_payload, "FNAM", {3});
    sub(water_payload, "MNAM", str("WaterMaterial"));
    std::vector<uint8_t> water_sound; u32(water_sound, 0x01000046);
    sub(water_payload, "SNAM", water_sound);
    std::vector<uint8_t> water_effect; u32(water_effect, 0x01000047);
    sub(water_payload, "XNAM", water_effect);
    std::vector<uint8_t> water_damage; u16(water_damage, 275);
    sub(water_payload, "DATA", water_damage);
    std::vector<uint8_t> water_visual;
    for (int i = 0; i < 16; ++i) water_visual.push_back(static_cast<uint8_t>(i + 1));
    for (float value : {0.5f, 1.5f, 2.5f}) f32(water_visual, value);
    water_visual.insert(water_visual.end(), {0, 0, 0, 0});
    for (float value : {3.5f, 4.5f}) f32(water_visual, value);
    water_visual.insert(water_visual.end(), {10, 20, 30, 40, 50, 60, 70, 80, 90, 100, 110, 120});
    water_visual.insert(water_visual.end(), {0, 0, 0, 0});
    for (int i = 0; i < 35; ++i) f32(water_visual, static_cast<float>(i + 1));
    assert(water_visual.size() == 196);
    sub(water_payload, "DNAM", water_visual);
    std::vector<uint8_t> related_waters; u32(related_waters, 0x01000048);
    u32(related_waters, 0x01000049); u32(related_waters, 0x0100004a);
    sub(water_payload, "GNAM", related_waters);
    auto water_record = record("WATR", 0x0100004b, water_payload);
    auto water_group = grup(fourcc("WATR"), 0, water_record);
    file.insert(file.end(), water_group.begin(), water_group.end());

    std::vector<uint8_t> grass_payload;
    sub(grass_payload, "EDID", str("TestGrass"));
    sub(grass_payload, "MODL", str("Meshes\\Grass\\TestGrass.nif"));
    std::vector<uint8_t> grass_data{20, 3, 45, 0}; u16(grass_data, 256);
    grass_data.insert(grass_data.end(), {0, 0}); u32(grass_data, 4);
    for (float value : {0.25f, 1.5f, 0.5f, 2.25f}) f32(grass_data, value);
    grass_data.push_back(5); grass_data.insert(grass_data.end(), {0, 0, 0});
    assert(grass_data.size() == 32);
    sub(grass_payload, "DATA", grass_data);
    auto grass_record = record("GRAS", 0x0100004c, grass_payload);
    auto grass_group = grup(fourcc("GRAS"), 0, grass_record);
    file.insert(file.end(), grass_group.begin(), grass_group.end());

    std::vector<uint8_t> tree_payload;
    sub(tree_payload, "EDID", str("TestTree"));
    sub(tree_payload, "MODL", str("Meshes\\Trees\\TestTree.nif"));
    sub(tree_payload, "ICON", str("Interface\\Icons\\Tree.dds"));
    sub(tree_payload, "MICO", str("Interface\\Icons\\TreeSmall.dds"));
    std::vector<uint8_t> seeds; u32(seeds, 0x1234); u32(seeds, 0x5678);
    sub(tree_payload, "SNAM", seeds);
    std::vector<uint8_t> tree_data;
    for (float value : {0.1f, 0.2f, 0.3f, 0.4f, 0.5f}) f32(tree_data, value);
    u32(tree_data, 6); f32(tree_data, 7.5f); f32(tree_data, 8.5f);
    sub(tree_payload, "CNAM", tree_data);
    std::vector<uint8_t> billboard; f32(billboard, 9.5f); f32(billboard, 10.5f);
    sub(tree_payload, "BNAM", billboard);
    auto tree_record = record("TREE", 0x0100004d, tree_payload);
    auto tree_group = grup(fourcc("TREE"), 0, tree_record);
    file.insert(file.end(), tree_group.begin(), tree_group.end());

    std::vector<uint8_t> furniture_payload;
    sub(furniture_payload, "EDID", str("TestFurniture"));
    sub(furniture_payload, "FULL", str("Synthetic Chair"));
    sub(furniture_payload, "MODL", str("Meshes\\Furniture\\Chair.nif"));
    std::vector<uint8_t> furniture_script; u32(furniture_script, 0x0100004e);
    sub(furniture_payload, "SCRI", furniture_script);
    sub(furniture_payload, "MNAM", {1, 2, 3, 4});
    auto furniture_record = record("FURN", 0x0100004f, furniture_payload);
    auto furniture_group = grup(fourcc("FURN"), 0, furniture_record);
    file.insert(file.end(), furniture_group.begin(), furniture_group.end());

    std::vector<uint8_t> region_payload;
    sub(region_payload, "EDID", str("TestRegion"));
    sub(region_payload, "ICON", str("Interface\\WorldMap\\Region.dds"));
    sub(region_payload, "MICO", str("Interface\\WorldMap\\RegionSmall.dds"));
    std::vector<uint8_t> region_world; u32(region_world, 0x01000050);
    sub(region_payload, "WNAM", region_world);
    sub(region_payload, "RCLR", {1, 2, 3, 4});
    std::vector<uint8_t> area_edge; u32(area_edge, 99);
    sub(region_payload, "RPLI", area_edge);
    std::vector<uint8_t> area_points;
    for (float value : {-1.0f, 2.0f, 3.0f, 4.0f}) f32(area_points, value);
    sub(region_payload, "RPLD", area_points);
    std::vector<uint8_t> region_data;
    std::vector<uint8_t> grass_header; u32(grass_header, 6); grass_header.insert(grass_header.end(), {1, 0, 0, 0});
    sub(region_payload, "RDAT", grass_header);
    std::vector<uint8_t> region_grass; u32(region_grass, 0x0100004c); u32(region_grass, 0);
    sub(region_payload, "RDGS", region_grass);
    std::vector<uint8_t> object_header; u32(object_header, 2); object_header.insert(object_header.end(), {0, 0, 0, 0});
    sub(region_payload, "RDAT", object_header);
    u32(region_data, 0x0100004d); u16(region_data, 3); u16(region_data, 0);
    f32(region_data, 1.25f); region_data.insert(region_data.end(), {2, 3, 4, 0x40});
    u16(region_data, 20); u16(region_data, 30); region_data.insert(region_data.end(), {0, 0, 0, 0});
    for (float value : {100.0f, 0.5f, 0.1f, 0.2f}) f32(region_data, value);
    u16(region_data, 1); u16(region_data, 2); u16(region_data, 3);
    region_data.insert(region_data.end(), {0, 0, 0, 0, 0, 0});
    assert(region_data.size() == 52);
    sub(region_payload, "RDOT", region_data);
    sub(region_payload, "RDMP", str("Capital Wasteland"));
    std::vector<uint8_t> weather_header; u32(weather_header, 3); weather_header.insert(weather_header.end(), {0, 0, 0, 0});
    sub(region_payload, "RDAT", weather_header);
    std::vector<uint8_t> region_weathers;
    u32(region_weathers, 0x01000040); u32(region_weathers, 75); u32(region_weathers, 0x01000043);
    u32(region_weathers, 0x01000044); u32(region_weathers, 25); u32(region_weathers, 0);
    sub(region_payload, "RDWT", region_weathers);
    std::vector<uint8_t> region_sound; u32(region_sound, 0x01000046); u32(region_sound, 4); u32(region_sound, 55);
    sub(region_payload, "RDSD", region_sound);
    std::vector<uint8_t> region_music_type; u32(region_music_type, 2);
    sub(region_payload, "RDMD", region_music_type);
    std::vector<uint8_t> region_music; u32(region_music, 0x01000051);
    sub(region_payload, "RDMO", region_music);
    auto region_record = record("REGN", 0x01000052, region_payload);
    auto region_group = grup(fourcc("REGN"), 0, region_record);
    file.insert(file.end(), region_group.begin(), region_group.end());

    const auto append_leveled_list = [&](const char* type, uint32_t form_id) {
        std::vector<uint8_t> payload;
        sub(payload, "EDID", str("TestLeveledList"));
        sub(payload, "LVLD", {0x85});
        if (g_extended_tes4_headers) sub(payload, "LVLF", {0x02});
        std::vector<uint8_t> entry;
        u16(entry, 3); u16(entry, 0); u32(entry, 0x01000123);
        if (g_extended_tes4_headers) { u16(entry, 2); u16(entry, 0); }
        sub(payload, "LVLO", entry);
        auto encoded = record(type, form_id, payload);
        file.insert(file.end(), encoded.begin(), encoded.end());
    };
    if (g_extended_tes4_headers) {
        append_leveled_list("LVLC", 0x01000030);
        append_leveled_list("LVLI", 0x01000031);
        append_leveled_list("LVLN", 0x01000032);
        std::vector<uint8_t> ammo_payload;
        sub(ammo_payload, "EDID", str("TestAmmo"));
        sub(ammo_payload, "FULL", str("Test Ammunition"));
        sub(ammo_payload, "MODL", str("Meshes\\Ammo\\Test.nif"));
        sub(ammo_payload, "ICON", str("Interface\\Icons\\Test.dds"));
        sub(ammo_payload, "MICO", str("Interface\\Icons\\TestSmall.dds"));
        std::vector<uint8_t> ammo_data;
        f32(ammo_data, 2500.0f); ammo_data.push_back(0x03); ammo_data.insert(ammo_data.end(), 3, 0);
        u32(ammo_data, 17); ammo_data.push_back(8); sub(ammo_payload, "DATA", ammo_data);
        std::vector<uint8_t> ammo_id; u32(ammo_id, 0x01000101); sub(ammo_payload, "YNAM", ammo_id);
        ammo_id.clear(); u32(ammo_id, 0x01000102); sub(ammo_payload, "ZNAM", ammo_id);
        if (family_game == keening::GameId::Fnv) {
            sub(ammo_payload, "SCRI", std::vector<uint8_t>{0x03, 0, 0, 1});
            std::vector<uint8_t> ammo_data2;
            u32(ammo_data2, 3); u32(ammo_data2, 0x01000103); f32(ammo_data2, 0.75f);
            u32(ammo_data2, 0x01000104); f32(ammo_data2, 0.5f);
            sub(ammo_payload, "DAT2", ammo_data2);
            ammo_id.clear(); u32(ammo_id, 0x01000105); sub(ammo_payload, "RCIL", ammo_id);
        }
        const auto ammo_group = grup(fourcc("AMMO"), 0,
                                     record("AMMO", 0x01000033, ammo_payload));
        file.insert(file.end(), ammo_group.begin(), ammo_group.end());

        std::vector<uint8_t> weapon_payload;
        sub(weapon_payload, "EDID", str("TestWeapon"));
        sub(weapon_payload, "FULL", str("Test Weapon"));
        std::vector<uint8_t> weapon_data;
        u32(weapon_data, 17); u32(weapon_data, 1000); f32(weapon_data, 3.5f);
        u16(weapon_data, 22); weapon_data.push_back(30);
        sub(weapon_payload, "DATA", weapon_data);
        std::vector<uint8_t> dnam(108, 0);
        const auto set_u32 = [&](size_t offset, uint32_t value) {
            for (size_t i = 0; i < 4; ++i) dnam[offset + i] = static_cast<uint8_t>(value >> (8 * i));
        };
        const auto set_f32 = [&](size_t offset, float value) {
            const uint32_t bits = std::bit_cast<uint32_t>(value);
            set_u32(offset, bits);
        };
        set_u32(0, 9); set_f32(4, 1.25f); set_f32(8, 1.75f);
        dnam[12] = 3; dnam[13] = 172; dnam[14] = 1; dnam[15] = 4;
        set_f32(16, 0.1f); set_f32(20, 0.2f); set_f32(28, 1.1f);
        set_u32(36, 0x01002001); dnam[40] = 65; dnam[41] = 74;
        dnam[42] = 1; dnam[43] = 2; set_f32(44, 100.0f); set_f32(48, 200.0f);
        set_u32(52, 2); set_u32(56, 0x12); set_f32(64, 2.5f);
        set_f32(92, 3.5f); set_u32(104, 7);
        sub(weapon_payload, "DNAM", dnam);
        std::vector<uint8_t> critical;
        u16(critical, 9); u16(critical, 0); f32(critical, 2.5f);
        critical.push_back(1); critical.insert(critical.end(), 3, 0); u32(critical, 0x01002002);
        sub(weapon_payload, "CRDT", critical);
        if (family_game == keening::GameId::Fnv) {
            std::vector<uint8_t> mod_id;
            u32(mod_id, 0x01002003); sub(weapon_payload, "WMI1", mod_id);
            mod_id.clear(); u32(mod_id, 0x01002004); sub(weapon_payload, "WMI1", mod_id);
        }
        const auto weapon_group = grup(fourcc("WEAP"), 0,
                                       record("WEAP", 0x01000034, weapon_payload));
        file.insert(file.end(), weapon_group.begin(), weapon_group.end());

        std::vector<uint8_t> armor_payload;
        sub(armor_payload, "EDID", str("TestArmor"));
        sub(armor_payload, "FULL", str("Test Armor"));
        sub(armor_payload, "MODL", str(R"(Armor\Male.nif)"));
        sub(armor_payload, "MOD2", str(R"(Armor\MaleGround.nif)"));
        sub(armor_payload, "MOD3", str(R"(Armor\Female.nif)"));
        sub(armor_payload, "MOD4", str(R"(Armor\FemaleGround.nif)"));
        sub(armor_payload, "ICON", str(R"(Interface\Armor.dds)"));
        sub(armor_payload, "ICO2", str(R"(Interface\ArmorFemale.dds)"));
        sub(armor_payload, "MICO", str(R"(Interface\ArmorMessage.dds)"));
        sub(armor_payload, "MIC2", str(R"(Interface\ArmorFemaleMessage.dds)"));
        std::vector<uint8_t> armor_data; u32(armor_data, 250); u32(armor_data, 500);
        f32(armor_data, 12.75f); sub(armor_payload, "DATA", armor_data);
        std::vector<uint8_t> biped; u32(biped, 0x00040005); biped.push_back(0xa0);
        biped.insert(biped.end(), 3, 0); sub(armor_payload, "BMDT", biped);
        std::vector<uint8_t> armor_dnam; u16(armor_dnam, 1250); u16(armor_dnam, 3);
        f32(armor_dnam, 8.5f); u32(armor_dnam, 0); sub(armor_payload, "DNAM", armor_dnam);
        const auto add_armor_link = [&](const char* type, uint32_t form) {
            std::vector<uint8_t> bytes; u32(bytes, form); sub(armor_payload, type, bytes);
        };
        add_armor_link("SCRI", 0x01002101); add_armor_link("EITM", 0x01002102);
        add_armor_link("REPL", 0x01002103); add_armor_link("BIPL", 0x01002104);
        add_armor_link("YNAM", 0x01002105); add_armor_link("ZNAM", 0x01002106);
        std::vector<uint8_t> equipment; u32(equipment, 2); sub(armor_payload, "ETYP", equipment);
        const auto armor_group = grup(fourcc("ARMO"), 0,
                                      record("ARMO", 0x01000035, armor_payload));
        file.insert(file.end(), armor_group.begin(), armor_group.end());

        std::vector<uint8_t> addon_payload;
        sub(addon_payload, "EDID", str("TestArmorAddon"));
        sub(addon_payload, "FULL", str("Test Armor Addon"));
        sub(addon_payload, "MODL", str(R"(Characters\Body\Male.nif)"));
        sub(addon_payload, "MOD2", str(R"(Armor\MaleGround.nif)"));
        sub(addon_payload, "MOD3", str(R"(Characters\Body\Female.nif)"));
        sub(addon_payload, "MOD4", str(R"(Armor\FemaleGround.nif)"));
        sub(addon_payload, "ICON", str(R"(Interface\Male.dds)"));
        sub(addon_payload, "MICO", str(R"(Interface\MaleMessage.dds)"));
        sub(addon_payload, "ICO2", str(R"(Interface\Female.dds)"));
        sub(addon_payload, "MIC2", str(R"(Interface\FemaleMessage.dds)"));
        std::vector<uint8_t> addon_bmdt; u32(addon_bmdt, 0x00040005);
        addon_bmdt.push_back(0xa0); addon_bmdt.insert(addon_bmdt.end(), 3, 0);
        sub(addon_payload, "BMDT", addon_bmdt);
        std::vector<uint8_t> addon_etyp; u32(addon_etyp, 2); sub(addon_payload, "ETYP", addon_etyp);
        sub(addon_payload, "DATA", {0x11, 0x22, 0x33});
        std::vector<uint8_t> addon_dnam; u16(addon_dnam, 1250); u16(addon_dnam, 1);
        addon_dnam.insert(addon_dnam.end(), {0xaa, 0xbb}); sub(addon_payload, "DNAM", addon_dnam);
        const auto addon_group = grup(fourcc("ARMA"), 0,
                                      record("ARMA", 0x01000037, addon_payload));
        file.insert(file.end(), addon_group.begin(), addon_group.end());

        std::vector<uint8_t> eyes_payload;
        sub(eyes_payload, "EDID", str("TestEyes"));
        sub(eyes_payload, "FULL", str("Test Eyes"));
        sub(eyes_payload, "ICON", str(R"(Textures\Eyes.dds)"));
        sub(eyes_payload, "DATA", {0x05});
        const auto eyes_group = grup(fourcc("EYES"), 0,
                                     record("EYES", 0x01000038, eyes_payload));
        file.insert(file.end(), eyes_group.begin(), eyes_group.end());

        std::vector<uint8_t> hair_payload;
        sub(hair_payload, "EDID", str("TestHair"));
        sub(hair_payload, "FULL", str("Test Hair"));
        sub(hair_payload, "MODL", str(R"(Characters\Hair\Test.nif)"));
        sub(hair_payload, "ICON", str(R"(Textures\Hair.dds)"));
        sub(hair_payload, "DATA", {0x09});
        const auto hair_group = grup(fourcc("HAIR"), 0,
                                     record("HAIR", 0x01000039, hair_payload));
        file.insert(file.end(), hair_group.begin(), hair_group.end());

        std::vector<uint8_t> head_part_payload;
        sub(head_part_payload, "EDID", str("TestHeadPart"));
        sub(head_part_payload, "FULL", str("Test Head Part"));
        sub(head_part_payload, "MODL", str(R"(Characters\Head\Test.nif)"));
        sub(head_part_payload, "MODT", {0xaa, 0xbb, 0xcc});
        sub(head_part_payload, "MODS", {0x01, 0x02, 0x03, 0x04});
        sub(head_part_payload, "MODD", {0x01});
        sub(head_part_payload, "DATA", {0x01});
        std::vector<uint8_t> extra_part; u32(extra_part, 0x0100003b);
        sub(head_part_payload, "HNAM", extra_part);
        const auto head_part_group = grup(fourcc("HDPT"), 0,
                                          record("HDPT", 0x0100003a, head_part_payload));
        file.insert(file.end(), head_part_group.begin(), head_part_group.end());
        std::vector<uint8_t> extra_head_part_payload;
        sub(extra_head_part_payload, "EDID", str("TestExtraHeadPart"));
        sub(extra_head_part_payload, "FULL", str("Test Extra Head Part"));
        sub(extra_head_part_payload, "MODL", str(R"(Characters\Head\Extra.nif)"));
        sub(extra_head_part_payload, "DATA", {0x01});
        const auto extra_head_part_group = grup(fourcc("HDPT"), 0,
            record("HDPT", 0x0100003b, extra_head_part_payload));
        file.insert(file.end(), extra_head_part_group.begin(), extra_head_part_group.end());

        std::vector<uint8_t> body_payload;
        sub(body_payload, "EDID", str("TestBodyParts"));
        sub(body_payload, "MODL", str(R"(Characters\TestBody.nif)"));
        sub(body_payload, "MODT", {0x10, 0x20});
        sub(body_payload, "BPTN", str("Torso"));
        sub(body_payload, "BPNN", str("Bip01 Spine2"));
        sub(body_payload, "BPNT", str("Bip01 Spine2"));
        sub(body_payload, "BPNI", str("Bip01 Spine1"));
        std::vector<uint8_t> bpnd;
        f32(bpnd, 2.5f); bpnd.insert(bpnd.end(), {0x09, 0x01, 75, 0xfd, 64, 25});
        u16(bpnd, 4); u32(bpnd, 0x01002001); u32(bpnd, 0x01002002);
        f32(bpnd, 45.0f); f32(bpnd, 1.25f);
        u32(bpnd, 3); u32(bpnd, 0x01002003); u32(bpnd, 0x01002004); f32(bpnd, 0.75f);
        f32(bpnd, 1.0f); f32(bpnd, 2.0f); f32(bpnd, 3.0f);
        f32(bpnd, 4.0f); f32(bpnd, 5.0f); f32(bpnd, 6.0f);
        u32(bpnd, 0x0100003d); u32(bpnd, 0x0100003d);
        bpnd.insert(bpnd.end(), {7, 8, 0xaa, 0xbb}); f32(bpnd, 1.5f);
        assert(bpnd.size() == 84);
        sub(body_payload, "BPND", bpnd);
        sub(body_payload, "NAM1", str(R"(Characters\Gore\Torso.nif)"));
        sub(body_payload, "NAM4", str("Bip01 Spine2"));
        sub(body_payload, "NAM5", {0xaa, 0xbb, 0xcc});
        sub(body_payload, "BPNN", str("Bip01 Head")); // FNV unnamed body part.
        sub(body_payload, "BPNT", str("Bip01 Head"));
        std::vector<uint8_t> unnamed_bpnd;
        f32(unnamed_bpnd, 1.0f); unnamed_bpnd.insert(unnamed_bpnd.end(), 80, 0);
        assert(unnamed_bpnd.size() == 84);
        sub(body_payload, "BPND", unnamed_bpnd);
        std::vector<uint8_t> ragdoll; u32(ragdoll, 0x01002007); sub(body_payload, "RAGA", ragdoll);
        const auto body_group = grup(fourcc("BPTD"), 0,
                                     record("BPTD", 0x0100003c, body_payload));
        file.insert(file.end(), body_group.begin(), body_group.end());
        std::vector<uint8_t> impact_payload;
        sub(impact_payload, "EDID", str("TestImpactDataset"));
        std::vector<uint8_t> impacts;
        u32(impacts, 0x01003000);
        for (uint32_t i = 1; i < 12; ++i) u32(impacts, 0);
        impacts.insert(impacts.end(), {0xde, 0xad});
        sub(impact_payload, "DATA", impacts);
        const auto impact_group = grup(fourcc("IPDS"), 0,
                                       record("IPDS", 0x0100003d, impact_payload));
        file.insert(file.end(), impact_group.begin(), impact_group.end());
        std::vector<uint8_t> impact_record_payload;
        sub(impact_record_payload, "EDID", str("TestStoneImpact"));
        sub(impact_record_payload, "MODL", str(R"(Effects\Impact\Stone.nif)"));
        sub(impact_record_payload, "MODT", {0x12, 0x34});
        std::vector<uint8_t> impact_data;
        f32(impact_data, 0.5f); u32(impact_data, 1); f32(impact_data, 35.0f);
        f32(impact_data, 12.0f); u32(impact_data, 2); u32(impact_data, 0x04);
        sub(impact_record_payload, "DATA", impact_data);
        std::vector<uint8_t> decal;
        f32(decal, 0.1f); f32(decal, 0.9f); f32(decal, 0.2f); f32(decal, 0.8f);
        f32(decal, 0.3f); f32(decal, 0.4f); f32(decal, 1.5f);
        decal.insert(decal.end(), {3, 7, 0xaa, 0xbb}); u32(decal, 0x11223344);
        sub(impact_record_payload, "DODT", decal);
        std::vector<uint8_t> texture_set; u32(texture_set, 0x01003100);
        sub(impact_record_payload, "DNAM", texture_set);
        std::vector<uint8_t> impact_sound; u32(impact_sound, 0x01003101);
        sub(impact_record_payload, "SNAM", impact_sound);
        std::vector<uint8_t> second_sound; u32(second_sound, 0x01003102);
        sub(impact_record_payload, "NAM1", second_sound);
        const auto impact_record_group = grup(fourcc("IPCT"), 0,
            record("IPCT", 0x01003000, impact_record_payload));
        file.insert(file.end(), impact_record_group.begin(), impact_record_group.end());
    } else {
        append_leveled_list("LVLC", 0x01000030);
        append_leveled_list("LVLI", 0x01000031);
        append_leveled_list("LVSP", 0x01000032);
        std::vector<uint8_t> weapon_payload;
        sub(weapon_payload, "EDID", str("OblivionWeapon"));
        std::vector<uint8_t> weapon_data;
        u32(weapon_data, 5); f32(weapon_data, 1.2f); f32(weapon_data, 1.5f);
        u32(weapon_data, 3); u32(weapon_data, 130); u32(weapon_data, 200);
        f32(weapon_data, 5.5f); u16(weapon_data, 9);
        sub(weapon_payload, "DATA", weapon_data);
        std::vector<uint8_t> charge; u16(charge, 25); sub(weapon_payload, "ANAM", charge);
        std::vector<uint8_t> enchant; u32(enchant, 0x01002005); sub(weapon_payload, "ENAM", enchant);
        const auto weapon_group = grup(fourcc("WEAP"), 0,
                                       record("WEAP", 0x01000034, weapon_payload));
        file.insert(file.end(), weapon_group.begin(), weapon_group.end());
        std::vector<uint8_t> armor_payload;
        sub(armor_payload, "EDID", str("OblivionArmor"));
        std::vector<uint8_t> armor_data; u16(armor_data, 9); u32(armor_data, 300);
        u32(armor_data, 450); f32(armor_data, 18.25f); sub(armor_payload, "DATA", armor_data);
        std::vector<uint8_t> biped; u32(biped, 0x20); sub(armor_payload, "BMDT", biped);
        std::vector<uint8_t> armor_enchant; u32(armor_enchant, 0x01002107);
        sub(armor_payload, "ENAM", armor_enchant);
        const auto armor_group = grup(fourcc("ARMO"), 0,
                                      record("ARMO", 0x01000035, armor_payload));
        file.insert(file.end(), armor_group.begin(), armor_group.end());
        std::vector<uint8_t> clothing_payload;
        sub(clothing_payload, "EDID", str("OblivionClothing"));
        sub(clothing_payload, "MODL", str(R"(Clothes\Male.nif)"));
        sub(clothing_payload, "MOD2", str(R"(Clothes\MaleGround.nif)"));
        sub(clothing_payload, "MOD3", str(R"(Clothes\Female.nif)"));
        sub(clothing_payload, "MOD4", str(R"(Clothes\FemaleGround.nif)"));
        sub(clothing_payload, "ICON", str(R"(Clothes\Male.dds)"));
        sub(clothing_payload, "ICO2", str(R"(Clothes\Female.dds)"));
        std::vector<uint8_t> clothing_data; u32(clothing_data, 123); f32(clothing_data, 0.75f);
        sub(clothing_payload, "DATA", clothing_data);
        std::vector<uint8_t> clothing_biped; u32(clothing_biped, 0x00020005);
        sub(clothing_payload, "BMDT", clothing_biped);
        std::vector<uint8_t> clothing_charge; u16(clothing_charge, 60);
        sub(clothing_payload, "ANAM", clothing_charge);
        std::vector<uint8_t> clothing_enchant; u32(clothing_enchant, 0x01002201);
        sub(clothing_payload, "ENAM", clothing_enchant);
        std::vector<uint8_t> clothing_script; u32(clothing_script, 0x01002202);
        sub(clothing_payload, "SCRI", clothing_script);
        const auto clothing_group = grup(fourcc("CLOT"), 0,
                                         record("CLOT", 0x01000036, clothing_payload));
        file.insert(file.end(), clothing_group.begin(), clothing_group.end());
    }

    std::vector<uint8_t> book_payload;
    sub(book_payload, "EDID", str("TestBook"));
    sub(book_payload, "FULL", str("Test Book"));
    sub(book_payload, "MODL", str(R"(Books\TestBook.nif)"));
    sub(book_payload, "ICON", str(R"(Interface\Book.dds)"));
    sub(book_payload, "MICO", str(R"(Interface\BookSmall.dds)"));
    sub(book_payload, "DESC", str("A book used by the TES4-family parser fixture."));
    std::vector<uint8_t> book_data{0x03, 0xff};
    u32(book_data, 245); f32(book_data, 1.25f);
    sub(book_payload, "DATA", book_data);
    std::vector<uint8_t> book_link; u32(book_link, 0x01002301);
    sub(book_payload, "SCRI", book_link);
    book_link.clear(); u32(book_link, 0x01002302); sub(book_payload, "ENAM", book_link);
    book_link.clear(); u16(book_link, 80); sub(book_payload, "ANAM", book_link);
    book_link.clear(); u32(book_link, 0x01002303); sub(book_payload, "YNAM", book_link);
    book_link.clear(); u32(book_link, 0x01002304); sub(book_payload, "ZNAM", book_link);
    const auto book_group = grup(fourcc("BOOK"), 0,
                                 record("BOOK", 0x01000037, book_payload));
    file.insert(file.end(), book_group.begin(), book_group.end());

    if (!g_extended_tes4_headers) {
        std::vector<uint8_t> dialogue_payload;
        sub(dialogue_payload, "EDID", str("TestDialogue"));
        sub(dialogue_payload, "FULL", str("Test Topic"));
        sub(dialogue_payload, "DATA", {5}); // Oblivion DIAL DATA is a single type byte.
        auto dialogue = record("DIAL", 0x01000038, dialogue_payload);
        file.insert(file.end(), dialogue.begin(), dialogue.end());

        std::vector<uint8_t> info_payload;
        sub(info_payload, "DATA", {5, 1, 0x09}); // Type, next speaker, response flags.
        std::vector<uint8_t> link; u32(link, 0x01000039); sub(info_payload, "QSTI", link);
        link.clear(); u32(link, 0x01000038); sub(info_payload, "TPIC", link);
        link.clear(); u32(link, 0x0100003a); sub(info_payload, "PNAM", link);
        sub(info_payload, "NAM1", str("Synthetic response"));
        sub(info_payload, "SCTX", str("SetStage TestQuest 10"));
        auto info = record("INFO", 0x0100003b, info_payload);
        file.insert(file.end(), info.begin(), info.end());
    } else {
        std::vector<uint8_t> dialogue_payload;
        sub(dialogue_payload, "EDID", str("TestFalloutDialogue"));
        sub(dialogue_payload, "DATA", {6, 0x03});
        std::vector<uint8_t> priority; f32(priority, 2.5f); sub(dialogue_payload, "PNAM", priority);
        auto dialogue = record("DIAL", 0x01000038, dialogue_payload);
        file.insert(file.end(), dialogue.begin(), dialogue.end());

        std::vector<uint8_t> info_payload;
        sub(info_payload, "DATA", {6, 1, 0x34, 0x12}); // Fallout uses a 16-bit DATA flags field.
        std::vector<uint8_t> link; u32(link, 0x01000039); sub(info_payload, "QSTI", link);
        link.clear(); u32(link, 0x01000038); sub(info_payload, "TPIC", link);
        sub(info_payload, "NAM1", str("Fallout response"));
        auto info = record("INFO", 0x0100003b, info_payload);
        file.insert(file.end(), info.begin(), info.end());
    }

    std::vector<uint8_t> script_payload;
    sub(script_payload, "EDID", str("TestScript"));
    std::vector<uint8_t> script_header(4, 0);
    u32(script_header, 1); u32(script_header, 3); u32(script_header, 1); u32(script_header, 0);
    sub(script_payload, "SCHR", script_header);
    sub(script_payload, "SCDA", {0xaa, 0xbb, 0xcc});
    sub(script_payload, "SCTX", str("set myLocal to 1"));
    std::vector<uint8_t> local_data; u32(local_data, 0); local_data.resize(24, 0);
    sub(script_payload, "SLSD", local_data);
    sub(script_payload, "SCVR", str("myLocal"));
    std::vector<uint8_t> script_reference; u32(script_reference, 0x01000039);
    sub(script_payload, "SCRO", script_reference);
    auto script = record("SCPT", 0x0100003c, script_payload);
    file.insert(file.end(), script.begin(), script.end());

    std::vector<uint8_t> quest_payload;
    sub(quest_payload, "EDID", str("TestQuest"));
    sub(quest_payload, "FULL", str("A Test Quest"));
    sub(quest_payload, "ICON", str("Interface\\Quest.dds"));
    std::vector<uint8_t> quest_script; u32(quest_script, 0x0100003c); sub(quest_payload, "SCRI", quest_script);
    if (g_extended_tes4_headers) {
        std::vector<uint8_t> data{0x03, 8, 0, 0}; f32(data, 1.5f); sub(quest_payload, "DATA", data);
    } else {
        sub(quest_payload, "DATA", {0x05, 7});
    }
    std::vector<uint8_t> stage; u16(stage, 10); sub(quest_payload, "INDX", stage);
    sub(quest_payload, "QSDT", {0x01});
    sub(quest_payload, "CNAM", str("First stage journal entry"));
    stage.clear(); u16(stage, 20); sub(quest_payload, "INDX", stage);
    sub(quest_payload, "QSDT", {0x02});
    sub(quest_payload, "CNAM", str("Second stage journal entry"));
    std::vector<uint8_t> objective; u32(objective, 3); sub(quest_payload, "QOBJ", objective);
    sub(quest_payload, "NNAM", str("Find the hidden object"));
    std::vector<uint8_t> target; u32(target, 0x01000040); target.insert(target.end(), 4, 0);
    sub(quest_payload, "QSTA", target);
    auto quest = record("QUST", 0x0100003d, quest_payload);
    file.insert(file.end(), quest.begin(), quest.end());

    std::vector<uint8_t> npc_payload;
    sub(npc_payload, "EDID", str("ScriptedNpc"));
    std::vector<uint8_t> script_ref;
    u32(script_ref, 0x01001234);
    sub(npc_payload, "SCRI", script_ref);
    sub(npc_payload, "SCPT", {1, 0, 0, 0});
    std::vector<uint8_t> acbs;
    if (g_extended_tes4_headers) {
        u32(acbs, 0x82); u16(acbs, 110); u16(acbs, 25); u16(acbs, 12);
        u16(acbs, 1); u16(acbs, 25); u16(acbs, 115); f32(acbs, -42.5f);
        u16(acbs, 45); u16(acbs, 0x0102);
    } else {
        u32(acbs, 0x18); u16(acbs, 80); u16(acbs, 120); u16(acbs, 25);
        u16(acbs, static_cast<uint16_t>(-2)); u16(acbs, 3); u16(acbs, 45);
    }
    sub(npc_payload, "ACBS", acbs);
    std::vector<uint8_t> npc_data;
    if (g_extended_tes4_headers) {
        u32(npc_data, 300);
        npc_data.insert(npc_data.end(), {5, 6, 7, 8, 9, 10, 11, 0});
        std::vector<uint8_t> skills;
        for (uint8_t value = 21; value <= 34; ++value) skills.push_back(value);
        for (uint8_t value = 0; value < 14; ++value) skills.push_back(value);
        sub(npc_payload, "DNAM", skills);
    } else {
        for (uint8_t value = 1; value <= 21; ++value) npc_data.push_back(value);
        u16(npc_data, 222); u16(npc_data, 0);
        npc_data.insert(npc_data.end(), {10, 11, 12, 13, 14, 15, 16, 17});
    }
    sub(npc_payload, "DATA", npc_data);
    std::vector<uint8_t> id;
    u32(id, 0x01000061); sub(npc_payload, "RNAM", id);
    id.clear(); u32(id, 0x01000062); sub(npc_payload, "CNAM", id);
    id.clear(); u32(id, 0x01000063); sub(npc_payload, "INAM", id);
    id.clear(); u32(id, 0x01000064); sub(npc_payload, "ZNAM", id);
    std::vector<uint8_t> faction;
    u32(faction, 0x01000065); faction.push_back(4); faction.insert(faction.end(), 3, 0);
    sub(npc_payload, "SNAM", faction);
    std::vector<uint8_t> ai;
    ai.insert(ai.end(), {2, 3, 80, 60});
    if (g_extended_tes4_headers) {
        ai.push_back(5); ai.insert(ai.end(), 3, 0); u32(ai, 0x12345678);
        ai.insert(ai.end(), {3, 15, 1, 1}); u32(ai, 900);
        id.clear(); u32(id, 0x01000066); sub(npc_payload, "VTCK", id);
        id.clear(); u32(id, 0x01000067); sub(npc_payload, "TPLT", id);
        id.clear(); u32(id, 0x01000068); sub(npc_payload, "PNAM", id);
        id.clear(); u32(id, 0x01000069); sub(npc_payload, "HNAM", id);
        id.clear(); u32(id, 0x0100006a); sub(npc_payload, "ENAM", id);
        id.clear(); f32(id, 1.15f); sub(npc_payload, "NAM6", id);
        id.clear(); f32(id, 0.75f); sub(npc_payload, "NAM7", id);
    } else {
        u32(ai, 0x87654321); ai.insert(ai.end(), {7, 12, 0, 0});
        id.clear(); u32(id, 0x01000068); sub(npc_payload, "PKID", id);
        id.clear(); u32(id, 0x01000069); sub(npc_payload, "HNAM", id);
        id.clear(); f32(id, 1.2f); sub(npc_payload, "LNAM", id);
        sub(npc_payload, "HCLR", {12, 34, 56, 0});
    }
    sub(npc_payload, "AIDT", ai);
    const auto npc_group = grup(fourcc("NPC_"), 0, record("NPC_", 0x01000005, npc_payload));
    file.insert(file.end(), npc_group.begin(), npc_group.end());

    if (g_extended_tes4_headers) {
        std::vector<uint8_t> creature_payload;
        sub(creature_payload, "EDID", str("TestCreature"));
        sub(creature_payload, "FULL", str("Test Creature"));
        sub(creature_payload, "MODL", str("Meshes\\Creatures\\Test.nif"));
        std::vector<uint8_t> creature_acbs;
        u32(creature_acbs, 0x82); u16(creature_acbs, 80); u16(creature_acbs, 4);
        u16(creature_acbs, 2); u16(creature_acbs, 1); u16(creature_acbs, 10);
        u16(creature_acbs, 115); f32(creature_acbs, -25.0f);
        u16(creature_acbs, 40); u16(creature_acbs, 0x0102);
        sub(creature_payload, "ACBS", creature_acbs);
        std::vector<uint8_t> creature_data{4, 10, 20, 30};
        u16(creature_data, 350); creature_data.insert(creature_data.end(), 2, 0);
        u16(creature_data, 24); creature_data.insert(creature_data.end(), {1, 2, 3, 4, 5, 6, 7});
        sub(creature_payload, "DATA", creature_data);
        std::vector<uint8_t> creature_id;
        const auto add_creature_id = [&](const char* type, uint32_t form) {
            creature_id.clear(); u32(creature_id, form); sub(creature_payload, type, creature_id);
        };
        add_creature_id("SCRI", 0x01001001);
        add_creature_id("EITM", 0x01001002);
        std::vector<uint8_t> animation_id; u16(animation_id, 6); sub(creature_payload, "EAMT", animation_id);
        add_creature_id("INAM", 0x01001003);
        add_creature_id("VTCK", 0x01001004);
        add_creature_id("TPLT", 0x01001005);
        add_creature_id("ZNAM", 0x01001006);
        add_creature_id("PNAM", 0x01001007);
        sub(creature_payload, "RNAM", {9});
        std::vector<uint8_t> creature_float; f32(creature_float, 1.25f); sub(creature_payload, "TNAM", creature_float);
        creature_float.clear(); f32(creature_float, 1.5f); sub(creature_payload, "BNAM", creature_float);
        creature_float.clear(); f32(creature_float, 0.8f); sub(creature_payload, "WNAM", creature_float);
        std::vector<uint8_t> creature_u32; u32(creature_u32, 3); sub(creature_payload, "NAM4", creature_u32);
        creature_u32.clear(); u32(creature_u32, 2); sub(creature_payload, "NAM5", creature_u32);
        add_creature_id("CSCR", 0x01001008);
        add_creature_id("CNAM", 0x01001009);
        add_creature_id("LNAM", 0x0100100a);
        std::vector<uint8_t> creature_faction;
        u32(creature_faction, 0x0100100b); creature_faction.push_back(2);
        creature_faction.insert(creature_faction.end(), 3, 0); sub(creature_payload, "SNAM", creature_faction);
        creature_faction.clear(); u32(creature_faction, 0x0100100c); creature_faction.push_back(5);
        creature_faction.insert(creature_faction.end(), 3, 0); sub(creature_payload, "SNAM", creature_faction);
        std::vector<uint8_t> creature_item; u32(creature_item, 0x0100100d); u32(creature_item, 3);
        sub(creature_payload, "CNTO", creature_item);
        add_creature_id("SPLO", 0x0100100e);
        const auto creature_group = grup(fourcc("CREA"), 0,
                                         record("CREA", 0x01000007, creature_payload));
        file.insert(file.end(), creature_group.begin(), creature_group.end());
    }

    std::vector<uint8_t> container_payload;
    sub(container_payload, "EDID", str("ScriptedContainer"));
    sub(container_payload, "SCRI", {1, 2, 3});
    const auto container_group = grup(fourcc("CONT"), 0, record("CONT", 0x01000006, container_payload));
    file.insert(file.end(), container_group.begin(), container_group.end());

    const uint32_t printable_cell_form_id = fourcc("ABCD");
    std::vector<uint8_t> cell_payload;
    sub(cell_payload, "EDID", str("TestCell"));
    sub(cell_payload, "DATA", {0x2b}); // interior, water, force-hide-land, public
    std::vector<uint8_t> cell_grid;
    u32(cell_grid, static_cast<uint32_t>(-123456));
    u32(cell_grid, 654321);
    if (g_extended_tes4_headers) u32(cell_grid, 0x5);
    sub(cell_payload, "XCLC", cell_grid);
    std::vector<uint8_t> lighting;
    u32(lighting, 0x11223344); u32(lighting, 0x55667788); u32(lighting, 0x99aabbcc);
    f32(lighting, 0.125f); f32(lighting, 0.875f);
    u32(lighting, 0x10203040); u32(lighting, 0x50607080);
    f32(lighting, 0.75f); f32(lighting, 4096.0f);
    if (g_extended_tes4_headers) f32(lighting, 0.5f);
    sub(cell_payload, "XCLL", lighting);
    std::vector<uint8_t> cell_water;
    f32(cell_water, 128.5f);
    sub(cell_payload, "XCLW", cell_water);
    std::vector<uint8_t> water_type;
    u32(water_type, 0x01000456);
    sub(cell_payload, "XCWT", water_type);
    std::vector<uint8_t> region;
    u32(region, 0x01000789);
    if (g_extended_tes4_headers) u32(region, 0x0100078a);
    sub(cell_payload, "XCLR", region);
    if (g_extended_tes4_headers) {
        sub(cell_payload, "XNAM", str("WaterNoise.dds"));
        std::vector<uint8_t> id;
        u32(id, 0x01000801); sub(cell_payload, "XCIM", id);
        id.clear(); u32(id, 0x01000802); sub(cell_payload, "XEZN", id);
        id.clear(); u32(id, 0x01000803); sub(cell_payload, "XCCM", id);
        id.clear(); u32(id, 0x01000804); sub(cell_payload, "XCAS", id);
        id.clear(); u32(id, 0x01000805); sub(cell_payload, "XCMO", id);
        id.clear(); u32(id, 0x01000806); sub(cell_payload, "XOWN", id);
        id.clear(); u32(id, 7); sub(cell_payload, "XRNK", id);
    }
    auto cell = record("CELL", printable_cell_form_id, cell_payload);
    std::vector<uint8_t> reference_payload;
    std::vector<uint8_t> base_id; u32(base_id, 0x00000123); sub(reference_payload, "NAME", base_id);
    std::vector<uint8_t> ref_data;
    for (int i = 0; i < 6; ++i) u32(ref_data, static_cast<uint32_t>(i + 1) * 0x3f000000u);
    sub(reference_payload, "DATA", ref_data);
    std::vector<uint8_t> owner; u32(owner, 0x01000091); sub(reference_payload, "XOWN", owner);
    std::vector<uint8_t> owner_rank; u32(owner_rank, 3); sub(reference_payload, "XRNK", owner_rank);
    std::vector<uint8_t> lock{42, 0, 0, 0}; u32(lock, 0x01000092); lock.push_back(1);
    lock.resize(20, 0); sub(reference_payload, "XLOC", lock);
    std::vector<uint8_t> enable_parent; u32(enable_parent, 0x01000093);
    enable_parent.push_back(1); enable_parent.resize(8, 0); sub(reference_payload, "XESP", enable_parent);
    std::vector<uint8_t> placed_count; u32(placed_count, 4); sub(reference_payload, "XCNT", placed_count);
    std::vector<uint8_t> linked; u32(linked, 0x01000094); sub(reference_payload, "XLKR", linked);
    linked.clear(); u32(linked, 0x01000095); sub(reference_payload, "XTRG", linked);
    linked.clear(); u32(linked, 0x01000096); sub(reference_payload, "XEMI", linked);
    auto reference = record("REFR", 0x01000003, reference_payload, 0x00000400);
    reference.insert(reference.end(), cell.begin(), cell.end());
    auto cell_children = grup(printable_cell_form_id, 6, reference);
    auto world_children = grup(0x00000042, 1, cell_children);
    std::vector<uint8_t> world_payload;
    sub(world_payload, "EDID", str("TestWorld"));
    sub(world_payload, "FULL", str("Test Worldspace"));
    std::vector<uint8_t> world_id;
    u32(world_id, 0x01000077); sub(world_payload, "WNAM", world_id);
    world_id.clear(); u32(world_id, 0x01000078); sub(world_payload, "CNAM", world_id);
    world_id.clear(); u32(world_id, 0x01000079); sub(world_payload, "NAM2", world_id);
    sub(world_payload, "ICON", str("Textures\\WorldMap.dds"));
    std::vector<uint8_t> map_data;
    u32(map_data, 4096); u32(map_data, 8192);
    u16(map_data, static_cast<uint16_t>(-64)); u16(map_data, static_cast<uint16_t>(-32));
    u16(map_data, 70); u16(map_data, 60);
    sub(world_payload, "MNAM", map_data);
    sub(world_payload, "DATA", {0x15});
    std::vector<uint8_t> min_bounds;
    f32(min_bounds, -262144.0f); f32(min_bounds, -282624.0f);
    sub(world_payload, "NAM0", min_bounds);
    std::vector<uint8_t> max_bounds;
    f32(max_bounds, 286720.0f); f32(max_bounds, 245760.0f);
    sub(world_payload, "NAM9", max_bounds);
    std::vector<uint8_t> music;
    u32(music, 3); sub(world_payload, "SNAM", music);
    sub(world_payload, "OFST", {0x11, 0x22, 0x33});
    if (g_extended_tes4_headers) {
        world_id.clear(); u32(world_id, 0x01000080); sub(world_payload, "XEZN", world_id);
        std::vector<uint8_t> parent_flags; u16(parent_flags, 0x1234);
        sub(world_payload, "PNAM", parent_flags);
        world_id.clear(); u32(world_id, 0x01000081); sub(world_payload, "NAM3", world_id);
        std::vector<uint8_t> lod_height; f32(lod_height, 96.5f);
        sub(world_payload, "NAM4", lod_height);
        std::vector<uint8_t> land_data; f32(land_data, -2048.0f); f32(land_data, 64.0f);
        sub(world_payload, "DNAM", land_data);
        sub(world_payload, "MICO", str("Textures\\WorldMapSmall.dds"));
        std::vector<uint8_t> map_offsets; f32(map_offsets, 2.0f); f32(map_offsets, -16.0f);
        f32(map_offsets, 24.0f); sub(world_payload, "ONAM", map_offsets);
        world_id.clear(); u32(world_id, 0x01000082); sub(world_payload, "INAM", world_id);
        world_id.clear(); u32(world_id, 0x01000083); sub(world_payload, "ZNAM", world_id);
        sub(world_payload, "XNAM", str("WaterNoise.dds"));
        sub(world_payload, "NNAM", str("WorldCanopy.nif"));
    }
    auto world_record = record("WRLD", 0x42, world_payload);
    world_record.insert(world_record.end(), world_children.begin(), world_children.end());
    auto world_group = grup(fourcc("WRLD"), 0, world_record);
    file.insert(file.end(),world_group.begin(),world_group.end());
    if (g_extended_tes4_headers) {
        std::vector<uint8_t> navmesh_payload;
        sub(navmesh_payload, "EDID", str("FamilyNavmesh"));
        std::vector<uint8_t> navmesh_data;
        u32(navmesh_data, 0x01000088); u32(navmesh_data, 0); u32(navmesh_data, 0);
        u32(navmesh_data, 0); u32(navmesh_data, 0); u32(navmesh_data, 0);
        sub(navmesh_payload, "DATA", navmesh_data);
        const auto navmesh = record("NAVM", 0x01000089, navmesh_payload);
        file.insert(file.end(), navmesh.begin(), navmesh.end());
        std::vector<uint8_t> idle_payload;
        sub(idle_payload, "EDID", str("FamilyIdle"));
        sub(idle_payload, "MODL", str("Characters\\Idle.kf"));
        sub(idle_payload, "DATA", {0, 1, 2, 0, 0, 0, 0, 0});
        const auto idle = record("IDLE", 0x01000090, idle_payload);
        file.insert(file.end(), idle.begin(), idle.end());
        std::vector<uint8_t> note_payload;
        sub(note_payload, "EDID", str("FamilyNote"));
        sub(note_payload, "FULL", str("Family Note"));
        sub(note_payload, "DATA", {1});
        sub(note_payload, "TNAM", str("Note text"));
        const auto note = record("NOTE", 0x01000091, note_payload);
        file.insert(file.end(), note.begin(), note.end());
        std::vector<uint8_t> terminal_payload;
        sub(terminal_payload, "EDID", str("FamilyTerminal"));
        sub(terminal_payload, "FULL", str("Family Terminal"));
        sub(terminal_payload, "DNAM", {2, 0, 0, 0});
        sub(terminal_payload, "ITXT", str("Family menu"));
        sub(terminal_payload, "RNAM", str("Family result"));
        const auto terminal = record("TERM", 0x01000092, terminal_payload);
        file.insert(file.end(), terminal.begin(), terminal.end());
        std::vector<uint8_t> marker_payload;
        sub(marker_payload, "EDID", str("FamilyIdleMarker"));
        sub(marker_payload, "IDLF", {1});
        sub(marker_payload, "IDLC", {1, 0, 0, 0});
        std::vector<uint8_t> marker_animation; u32(marker_animation, 0x01000090);
        sub(marker_payload, "IDLA", marker_animation);
        const auto marker = record("IDLM", 0x01000093, marker_payload);
        file.insert(file.end(), marker.begin(), marker.end());
        std::vector<uint8_t> actor_value_payload;
        sub(actor_value_payload, "EDID", str("FamilyActorValue"));
        sub(actor_value_payload, "FULL", str("Family Actor Value"));
        sub(actor_value_payload, "ANAM", str("FAV"));
        const auto actor_value = record("AVIF", 0x01000094, actor_value_payload);
        file.insert(file.end(), actor_value.begin(), actor_value.end());
        std::vector<uint8_t> voice_payload;
        sub(voice_payload, "EDID", str("FamilyVoice"));
        sub(voice_payload, "DNAM", {0x02});
        const auto voice = record("VTYP", 0x01000095, voice_payload);
        file.insert(file.end(), voice.begin(), voice.end());
        std::vector<uint8_t> animated_payload;
        sub(animated_payload, "EDID", str("FamilyAnimatedObject"));
        sub(animated_payload, "MODL", str("Doors\\FamilyAnimated.nif"));
        std::vector<uint8_t> animation_id; u32(animation_id, 0x01000090);
        sub(animated_payload, "DATA", animation_id);
        const auto animated = record("ANIO", 0x01000096, animated_payload);
        file.insert(file.end(), animated.begin(), animated.end());
    }

    std::ofstream out(path,std::ios::binary); out.write(reinterpret_cast<const char*>(file.data()),file.size()); out.close();

    const auto probe = keening::probe_esm(path.string());
    assert(probe.format == keening::EsmFormat::TES4);
    assert(probe.header_data_size == header_payload.size());

    keening::ESMReader reader;
    assert(reader.load(path.string(), family_dispatch ? family_game : keening::GameId::Tes4));
    assert(reader.format() == keening::EsmFormat::TES4);
    assert(reader.get_header_record().type == "TES4");
    assert(reader.get_header_record().find("HEDR") != nullptr);
    assert(reader.get_hedr().masters.size() == 1);
    assert(reader.get_hedr().masters[0].name == "Oblivion.esm");
    assert(reader.count_of("STAT") == 1);
    assert(reader.count_of("KEYM") == 1);
    assert(reader.count_of("ZZZZ") == 1);
    assert(reader.count_of("REFR") == 1);
    const auto references = reader.records_of_type("REFR");
    assert(references.size() == 1);
    assert(references.front()->parent_form_id == printable_cell_form_id);
    assert(references.front()->group_path.size() == 3);
    assert(references.front()->group_path[1].type == 1);
    assert(references.front()->group_path[2].type == 6);
    assert(reader.reference_parent_index().count(0x01000003) == 1);
    assert(reader.reference_parent_index().at(0x01000003).parent_form_id == printable_cell_form_id);

    // CELL-scoped loading must retain a selected CELL's references even when
    // its GRUP records precede the CELL record, and exclude references from a
    // different CELL while still loading shared STAT records.
    {
        std::vector<uint8_t> scoped_file = file;
        std::vector<uint8_t> other_cell_payload;
        sub(other_cell_payload, "EDID", str("OtherCell"));
        sub(other_cell_payload, "DATA", {1});
        const auto other_cell = record("CELL", 0x00000043, other_cell_payload);
        std::vector<uint8_t> other_reference_payload;
        std::vector<uint8_t> other_base; u32(other_base, 0x00000123);
        sub(other_reference_payload, "NAME", other_base);
        auto other_reference = record("REFR", 0x00000044, other_reference_payload);
        other_reference.insert(other_reference.end(), other_cell.begin(), other_cell.end());
        const auto other_cell_group = grup(0x00000043, 6, other_reference);
        scoped_file.insert(scoped_file.end(), other_cell_group.begin(), other_cell_group.end());
        const fs::path scoped_path = fs::temp_directory_path() / (fixture_name + "_cell_scoped.esp");
        {
            std::ofstream scoped_out(scoped_path, std::ios::binary);
            scoped_out.write(reinterpret_cast<const char*>(scoped_file.data()),
                              static_cast<std::streamsize>(scoped_file.size()));
        }
        keening::ESMReader scoped_reader;
        const auto game = family_dispatch ? family_game : keening::GameId::Tes4;
        assert(scoped_reader.load_types_for_cell(scoped_path.string(), {"CELL", "REFR", "STAT"},
                                                 "TestCell", game));
        const auto scoped_references = scoped_reader.records_of_type("REFR");
        assert(scoped_reader.count_of("REFR") == 2);
        assert(scoped_references.size() == 1);
        assert(scoped_references.front()->parent_form_id == printable_cell_form_id);
        assert(scoped_reader.reference_parent_index().count(0x44) == 1);
        assert(scoped_reader.reference_parent_index().at(0x44).parent_form_id == 0x43);
        assert(scoped_reader.records_of_type("CELL").size() == 1);
        assert(scoped_reader.records_of_type("STAT").size() == 1);

        keening::ESMReader batched_reader;
        assert(batched_reader.load_types_for_cells(scoped_path.string(), {"CELL", "REFR"},
            {"TestCell", "OtherCell"}, game));
        assert(batched_reader.records_of_type("CELL").size() == 2);
        assert(batched_reader.records_of_type("REFR").size() == 2);

        keening::ESMReader id_reader;
        assert(id_reader.load_types_for_cell_ids(scoped_path.string(), {"CELL", "REFR"},
            {printable_cell_form_id, 0x43}, game));
        assert(id_reader.records_of_type("CELL").size() == 2);
        assert(id_reader.records_of_type("REFR").size() == 2);

        keening::ESMReader metadata_reader;
        assert(metadata_reader.load_types_for_cell_with_all_cells(
            scoped_path.string(), {"CELL", "REFR", "STAT"}, "TestCell", game));
        assert(metadata_reader.records_of_type("CELL").size() == 2);
        assert(metadata_reader.records_of_type("REFR").size() == 1);
        assert(metadata_reader.records_of_type("REFR").front()->parent_form_id == printable_cell_form_id);
        assert(metadata_reader.records_of_type("STAT").size() == 1);
        const auto& metadata_records = metadata_reader.get_records();
        const auto placed_position = std::find_if(metadata_records.begin(), metadata_records.end(),
            [](const auto& record) { return record.type == "REFR"; });
        const auto cell_position = std::find_if(metadata_records.begin(), metadata_records.end(),
            [](const auto& record) { return record.type == "CELL"; });
        assert(placed_position < cell_position);
        fs::remove(scoped_path);
    }

    const auto statics = reader.records_of_type("STAT");
    assert(statics.front()->form_id == 0x01000001u);
    assert((statics.front()->flags & 0x00040000u) != 0);
    assert(statics.front()->find("OBND") != nullptr);
    assert(statics.front()->find("OBND")->data.size() == 70000);

    // A partial CELL override retains fields and placed references omitted by
    // the later plugin; a deleted CELL removes it from the effective world.
    {
        keening::tes4::RecordParser layer_parser;
        keening::tes4::WorldData layered_world;
        assert(layer_parser.parse_all(reader, layered_world));
        assert(layered_world.cells.size() == 1);
        const auto original_grid_x = layered_world.cells.front().grid_x;
        const auto original_grid_y = layered_world.cells.front().grid_y;
        const auto original_flags = layered_world.cells.front().flags;
        const auto original_ambient = layered_world.cells.front().ambient_color;
        assert(layered_world.cells.front().references.size() == 1);

        std::vector<uint8_t> override_file = record("TES4", 0, header_payload, 0x1);
        std::vector<uint8_t> override_payload;
        sub(override_payload, "EDID", str("TestCellOverride"));
        std::vector<uint8_t> override_water;
        f32(override_water, 256.0f);
        sub(override_payload, "XCLW", override_water);
        const auto override_record = record("CELL", printable_cell_form_id, override_payload);
        override_file.insert(override_file.end(), override_record.begin(), override_record.end());
        const fs::path override_path = fs::temp_directory_path() / (fixture_name + "_cell_override.esp");
        {
            std::ofstream override_out(override_path, std::ios::binary);
            override_out.write(reinterpret_cast<const char*>(override_file.data()),
                               static_cast<std::streamsize>(override_file.size()));
        }
        keening::ESMReader override_reader;
        assert(override_reader.load_types(override_path.string(), {"CELL"},
                                         family_dispatch ? family_game : keening::GameId::Tes4));
        assert(layer_parser.parse_layer(override_reader, layered_world));
        assert(layered_world.cells.size() == 1);
        const auto& merged_cell = layered_world.cells.front();
        assert(merged_cell.editor_id == "TestCellOverride");
        assert(merged_cell.water_height == 256.0f);
        assert(merged_cell.flags == original_flags);
        assert(merged_cell.grid_x == original_grid_x && merged_cell.grid_y == original_grid_y);
        assert(merged_cell.ambient_color == original_ambient);
        assert(merged_cell.references.size() == 1);

        std::vector<uint8_t> deleted_file = record("TES4", 0, header_payload, 0x1);
        const auto deleted_record = record("CELL", printable_cell_form_id, {}, 0x20);
        deleted_file.insert(deleted_file.end(), deleted_record.begin(), deleted_record.end());
        const fs::path deleted_path = fs::temp_directory_path() / (fixture_name + "_cell_deleted.esp");
        {
            std::ofstream deleted_out(deleted_path, std::ios::binary);
            deleted_out.write(reinterpret_cast<const char*>(deleted_file.data()),
                              static_cast<std::streamsize>(deleted_file.size()));
        }
        keening::ESMReader deleted_reader;
        assert(deleted_reader.load_types(deleted_path.string(), {"CELL"},
                                        family_dispatch ? family_game : keening::GameId::Tes4));
        assert(layer_parser.parse_layer(deleted_reader, layered_world));
        assert(layered_world.cells.empty());
        fs::remove(override_path);
        fs::remove(deleted_path);
    }

    keening::Tes4FormIdResolver form_ids;
    std::string error;
    assert(form_ids.add_plugin("Oblivion.esm", {}, error));
    assert(form_ids.add_plugin(reader, error));
    const auto resolved_stat = form_ids.resolve(1, statics.front()->form_id);
    assert(resolved_stat);
    assert(resolved_stat->plugin_name == fs::path(path).stem().string());
    assert(resolved_stat->object_id == 1);
    assert(resolved_stat->load_order_form_id == statics.front()->form_id);
    const auto base_reference = reader.records_of_type("REFR").front()->find("NAME");
    assert(base_reference && base_reference->data.size() == 4);
    const uint32_t base_raw = static_cast<uint32_t>(base_reference->data[0]) |
        (static_cast<uint32_t>(base_reference->data[1]) << 8) |
        (static_cast<uint32_t>(base_reference->data[2]) << 16) |
        (static_cast<uint32_t>(base_reference->data[3]) << 24);
    const auto resolved_base = form_ids.resolve(1, base_raw);
    assert(resolved_base && resolved_base->plugin_name == "Oblivion.esm");
    assert(resolved_base->object_id == 0x123u);

    if (!family_dispatch) {
        keening::ESMReader hinted_reader;
        assert(hinted_reader.load(path.string(), keening::GameId::Tes4));
        assert(hinted_reader.game_id() == keening::GameId::Tes4);
    }
    keening::ESMReader mismatched_reader;
    assert(!mismatched_reader.load(path.string(), keening::GameId::Tes3));
    if (g_extended_tes4_headers) {
        keening::GameAwareReader game_aware_reader;
        assert(game_aware_reader.load(path.string(), keening::GameId::Fnv));
        assert(game_aware_reader.game_id() == keening::GameId::Fnv);
    }

    keening::tes4::WorldData world;
    keening::tes4::RecordParser parser;
    if (!parser.parse_all(reader, world)) return 13;
    assert(world.weathers.size() == 2 && world.climates.size() == 1 && world.waters.size() == 1);
    assert(world.grasses.size() == 1 && world.trees.size() == 1);
    assert(world.furniture.size() == 1);
    assert(world.regions.size() == 1);
    const auto& parsed_weather = world.weathers.front();
    assert(parsed_weather.editor_id == "TestWeather");
    assert(parsed_weather.image_space_modifiers[0] == 0x01000041);
    assert(parsed_weather.time_of_day_count == 4);
    assert(parsed_weather.cloud_textures[3] == "Textures\\Sky\\Cloud3.dds");
    assert(parsed_weather.cloud_layer_speeds == (std::array<uint8_t, 4>{10, 20, 30, 40}));
    assert(parsed_weather.cloud_layer_colors[3][3] == (keening::tes4::WeatherRgba{60, 61, 62, 63}));
    assert(parsed_weather.time_of_day_colors[9][3] == (keening::tes4::WeatherRgba{157, 158, 159, 160}));
    const auto& parsed_fnv_weather = world.weathers.at(1);
    assert(parsed_fnv_weather.editor_id == "TestFNVWeather");
    assert(parsed_fnv_weather.time_of_day_count == 6);
    assert(parsed_fnv_weather.image_space_modifiers[4] == 0x0100004a
        && parsed_fnv_weather.image_space_modifiers[5] == 0x0100004b);
    assert(parsed_fnv_weather.time_of_day_colors[0][4] == (keening::tes4::WeatherRgba{17, 18, 19, 20}));
    assert(parsed_fnv_weather.time_of_day_colors[9][3] == (keening::tes4::WeatherRgba{229, 230, 231, 232}));
    assert(parsed_fnv_weather.time_of_day_colors[9][5] == (keening::tes4::WeatherRgba{237, 238, 239, 240}));
    assert(parsed_weather.fog == (std::array<float, 6>{1, 2, 3, 4, 5, 6}));
    assert(parsed_weather.wind_speed == 1 && parsed_weather.classification == 4);
    assert(parsed_weather.lightning_color == (std::array<uint8_t, 3>{12, 13, 14}));
    assert(parsed_weather.sounds.size() == 1 && parsed_weather.sounds.front().sound_id == 0x01000042);
    assert(parsed_weather.sounds.front().type == 3 && parsed_weather.unused_data.size() == 304);
    const auto& parsed_climate = world.climates.front();
    assert(parsed_climate.editor_id == "TestClimate" && parsed_climate.weather.size() == 2);
    assert(parsed_climate.weather[0].weather_id == 0x01000040 && parsed_climate.weather[0].chance == 65);
    assert(parsed_climate.weather[0].global_id == 0x01000043);
    assert(parsed_climate.weather[1].weather_id == 0x01000044 && parsed_climate.weather[1].chance == 35);
    assert(parsed_climate.sun_texture == "Textures\\Sky\\Sun.dds");
    assert(parsed_climate.sun_glare_texture == "Textures\\Sky\\Glare.dds");
    assert(parsed_climate.timing == (std::array<uint8_t, 6>{6, 7, 18, 19, 20, 8}));
    const auto& parsed_water = world.waters.front();
    assert(parsed_water.editor_id == "TestWater" && parsed_water.display_name == "Synthetic Water");
    assert(parsed_water.noise_map == "Textures\\Water\\Noise.dds" && parsed_water.opacity == 192);
    assert(parsed_water.flags == 3 && parsed_water.material_id == "WaterMaterial");
    assert(parsed_water.sound_id == 0x01000046 && parsed_water.actor_effect_id == 0x01000047);
    assert(parsed_water.damage == 275 && parsed_water.raw_visual_data.size() == 196);
    assert(parsed_water.primary_properties == (std::array<float, 3>{0.5f, 1.5f, 2.5f}));
    assert(parsed_water.above_water_fog_distances == (std::array<float, 2>{3.5f, 4.5f}));
    assert(parsed_water.colors[0] == (keening::tes4::WeatherRgba{10, 20, 30, 40}));
    assert(parsed_water.rain_simulator == (std::array<float, 4>{1, 2, 3, 4}));
    assert(parsed_water.underwater_fog == (std::array<float, 3>{22, 23, 24}));
    assert(parsed_water.noise_layer_amplitudes == (std::array<float, 3>{33, 34, 35}));
    assert(parsed_water.related_water_ids == (std::array<keening::FormID, 3>{0x01000048, 0x01000049, 0x0100004a}));
    const auto& parsed_grass = world.grasses.front();
    assert(parsed_grass.editor_id == "TestGrass" && parsed_grass.model_path == "Meshes\\Grass\\TestGrass.nif");
    assert(parsed_grass.density == 20 && parsed_grass.min_slope == 3 && parsed_grass.max_slope == 45);
    assert(parsed_grass.units_from_water == 256 && parsed_grass.units_from_water_type == 4);
    assert(parsed_grass.position_range == 0.25f && parsed_grass.height_range == 1.5f);
    assert(parsed_grass.color_range == 0.5f && parsed_grass.wave_period == 2.25f && parsed_grass.flags == 5);
    const auto& parsed_tree = world.trees.front();
    assert(parsed_tree.editor_id == "TestTree" && parsed_tree.model_path == "Meshes\\Trees\\TestTree.nif");
    assert(parsed_tree.icon_path == "Interface\\Icons\\Tree.dds");
    assert(parsed_tree.small_icon_path == "Interface\\Icons\\TreeSmall.dds");
    assert(parsed_tree.speedtree_seeds == (std::vector<uint32_t>{0x1234, 0x5678}));
    assert(parsed_tree.leaf_properties == (std::array<float, 5>{0.1f, 0.2f, 0.3f, 0.4f, 0.5f}));
    assert(parsed_tree.shadow_radius == 6 && parsed_tree.motion_properties == (std::array<float, 2>{7.5f, 8.5f}));
    assert(parsed_tree.billboard_dimensions == (std::array<float, 2>{9.5f, 10.5f}));
    assert(world.weathers_by_id.at(parsed_weather.form_id) == &world.weathers.front());
    assert(world.climates_by_id.at(parsed_climate.form_id) == &world.climates.front());
    assert(world.waters_by_id.at(parsed_water.form_id) == &world.waters.front());
    assert(world.grasses_by_id.at(parsed_grass.form_id) == &world.grasses.front());
    assert(world.trees_by_id.at(parsed_tree.form_id) == &world.trees.front());
    const auto& parsed_furniture = world.furniture.front();
    assert(parsed_furniture.editor_id == "TestFurniture");
    assert(parsed_furniture.display_name == "Synthetic Chair");
    assert(parsed_furniture.model_path == "Meshes\\Furniture\\Chair.nif");
    assert(parsed_furniture.script_id == 0x0100004e);
    assert(parsed_furniture.marker_flags == (std::vector<uint8_t>{1, 2, 3, 4}));
    assert(world.furniture_by_id.at(parsed_furniture.form_id) == &world.furniture.front());
    const auto& parsed_region = world.regions.front();
    assert(parsed_region.editor_id == "TestRegion");
    assert(parsed_region.icon_path == "Interface\\WorldMap\\Region.dds");
    assert(parsed_region.small_icon_path == "Interface\\WorldMap\\RegionSmall.dds");
    assert(parsed_region.worldspace_id == 0x01000050);
    assert(parsed_region.map_color == (std::array<uint8_t, 4>{1, 2, 3, 4}));
    assert(parsed_region.areas.size() == 1 && parsed_region.areas.front().edge_falloff == 99);
    assert(parsed_region.areas.front().points.size() == 2);
    assert(parsed_region.areas.front().points[0].x == -1.0f && parsed_region.areas.front().points[1].y == 4.0f);
    assert(parsed_region.data_entries.size() == 3);
    assert(parsed_region.data_entries[0].type == 6 && parsed_region.data_entries[0].flags == 1);
    assert(parsed_region.data_entries[0].grasses == (std::vector<keening::FormID>{0x0100004c}));
    assert(parsed_region.data_entries[1].type == 2 && parsed_region.data_entries[1].objects.size() == 1);
    const auto& region_object = parsed_region.data_entries[1].objects.front();
    assert(region_object.object_id == 0x0100004d && region_object.parent_index == 3);
    assert(region_object.density == 1.25f && region_object.flags == 0x40);
    assert(region_object.radius_with_respect_to_parent == 20 && region_object.radius == 30);
    assert(region_object.max_height == 100.0f && region_object.angle_variance == (std::array<uint16_t, 3>{1, 2, 3}));
    assert(parsed_region.tree_list == (std::vector<keening::FormID>{0x0100004d}));
    assert(parsed_region.data_entries[2].type == 3 && parsed_region.data_entries[2].map_name.empty());
    assert(parsed_region.data_entries[2].weathers.size() == 2);
    assert(parsed_region.data_entries[2].weathers[0].weather_id == 0x01000040);
    assert(parsed_region.data_entries[2].weathers[0].chance == 75);
    assert(parsed_region.data_entries[2].weathers[0].global_id == 0x01000043);
    assert(parsed_region.weather_list == (std::vector<keening::FormID>{0x01000040, 0x01000044}));
    assert(parsed_region.data_entries[2].sounds.size() == 1);
    assert(parsed_region.data_entries[2].sounds.front().sound_id == 0x01000046);
    assert(parsed_region.data_entries[2].sounds.front().flags == 4);
    assert(parsed_region.data_entries[2].sounds.front().chance == 55);
    assert(parsed_region.data_entries[2].music_type == 2 && parsed_region.data_entries[2].music_id == 0x01000051);
    assert(parsed_region.map_name == "Capital Wasteland");
    if (!g_extended_tes4_headers) {
        assert(world.dialogues.size() == 1);
        assert(world.dialogues.front().type == 5 && world.dialogues.front().flags == 0);
        assert(world.dialogues.front().display_name == "Test Topic");
        assert(world.dialogue_infos.size() == 1);
        const auto& info = world.dialogue_infos.front();
        assert(info.type == 5 && info.next_speaker == 1 && info.flags == 0x09);
        assert(info.quest_id == 0x01000039 && info.topic_id == 0x01000038);
        assert(info.previous_info == 0x0100003a);
        assert(info.response_text == "Synthetic response");
        assert(info.result_script == "SetStage TestQuest 10");
    } else {
        assert(world.dialogues.size() == 1);
        assert(world.dialogues.front().type == 6 && world.dialogues.front().flags == 0x03);
        assert(world.dialogues.front().priority == 2.5f);
        assert(world.dialogue_infos.size() == 1);
        const auto& info = world.dialogue_infos.front();
        assert(info.type == 6 && info.next_speaker == 1 && info.flags == 0x1234);
        assert(info.quest_id == 0x01000039 && info.topic_id == 0x01000038);
        assert(info.response_text == "Fallout response");
    }
    assert(world.scripts.size() == 1);
    const auto& parsed_script = world.scripts.front();
    assert(parsed_script.editor_id == "TestScript");
    assert(parsed_script.num_refs == 1 && parsed_script.compiled_size == 3);
    assert(parsed_script.num_variables == 1 && parsed_script.script_type == 0);
    assert(parsed_script.bytecode == (std::vector<uint8_t>{0xaa, 0xbb, 0xcc}));
    assert(parsed_script.source_code == "set myLocal to 1");
    assert(parsed_script.variables == (std::vector<std::string>{"myLocal"}));
    assert(parsed_script.variable_data.size() == 1 && parsed_script.variable_data.front() == local_data);
    assert(parsed_script.references == (std::vector<keening::FormID>{0x01000039}));
    assert(parsed_script.source_subrecords.size() == 7);
    assert(world.quests.size() == 1);
    const auto& parsed_quest = world.quests.front();
    assert(parsed_quest.editor_id == "TestQuest" && parsed_quest.display_name == "A Test Quest");
    assert(parsed_quest.flags == (g_extended_tes4_headers ? 3 : 5));
    assert(parsed_quest.priority == (g_extended_tes4_headers ? 8 : 7));
    assert(parsed_quest.icon_path == "Interface\\Quest.dds");
    assert(parsed_quest.script_id == 0x0100003c);
    assert(parsed_quest.source_subrecords.size() == 14);
    assert(parsed_quest.stages.size() == 2);
    assert(parsed_quest.stages[0].index == 10 && parsed_quest.stages[0].entries.size() == 1);
    assert(parsed_quest.stages[0].entries[0].flags == 1);
    assert(parsed_quest.stages[0].entries[0].text == "First stage journal entry");
    assert(parsed_quest.stages[1].index == 20 && parsed_quest.stages[1].entries[0].flags == 2);
    assert(parsed_quest.objectives.size() == 1 && parsed_quest.objectives[0].index == 3);
    assert(parsed_quest.objectives[0].description == "Find the hidden object");
    assert(parsed_quest.objectives[0].targets == (std::vector<keening::FormID>{0x01000040}));
    assert(parsed_quest.quest_delay == (g_extended_tes4_headers ? 1.5f : 0.0f));
    assert(world.books.size() == 1 && world.books.front().form_id == 0x01000037);
    const auto& parsed_book = world.books.front();
    assert(parsed_book.editor_id == "TestBook" && parsed_book.display_name == "Test Book");
    assert(parsed_book.model_path == R"(Books\TestBook.nif)");
    assert(parsed_book.icon_path == R"(Interface\Book.dds)");
    assert(parsed_book.small_icon_path == R"(Interface\BookSmall.dds)");
    assert(parsed_book.text == "A book used by the TES4-family parser fixture.");
    assert(parsed_book.flags == 3 && parsed_book.skill_id == -1);
    assert(parsed_book.value == 245 && parsed_book.weight == 1.25f);
    assert(parsed_book.script_id == 0x01002301 && parsed_book.enchantment_id == 0x01002302);
    assert(parsed_book.enchantment_charge == 80);
    assert(parsed_book.pickup_sound_id == 0x01002303 && parsed_book.drop_sound_id == 0x01002304);
    assert(world.weapons.size() == 1 && world.weapons_by_id.size() == 1);
    const auto& parsed_weapon = world.weapons.front();
    assert(parsed_weapon.form_id == 0x01000034);
    if (g_extended_tes4_headers) {
        assert(parsed_weapon.editor_id == "TestWeapon" && parsed_weapon.display_name == "Test Weapon");
        assert(parsed_weapon.value == 17.0f && parsed_weapon.health == 1000);
        assert(parsed_weapon.weight == 3.5f && parsed_weapon.base_damage == 22);
        assert(parsed_weapon.clip_size == 30 && parsed_weapon.animation_type == 9);
        assert(parsed_weapon.animation_multiplier == 1.25f && parsed_weapon.reach == 1.75f);
        assert(parsed_weapon.flags == 3 && parsed_weapon.grip_animation == 172);
        assert(parsed_weapon.ammo_use == 1 && parsed_weapon.reload_animation == 4);
        assert(parsed_weapon.minimum_spread == 0.1f && parsed_weapon.spread == 0.2f);
        assert(parsed_weapon.sight_fov == 1.1f && parsed_weapon.projectile_id == 0x01002001);
        assert(parsed_weapon.base_vats_hit_chance == 65 && parsed_weapon.attack_animation == 74);
        assert(parsed_weapon.projectile_count == 1 && parsed_weapon.embedded_weapon_actor_value == 2);
        assert(parsed_weapon.minimum_range == 100.0f && parsed_weapon.maximum_range == 200.0f);
        assert(parsed_weapon.on_hit == 2 && parsed_weapon.flags2 == 0x12);
        assert(parsed_weapon.fire_rate == 2.5f && parsed_weapon.reload_time == 3.5f);
        assert(parsed_weapon.weapon_skill == 7);
        assert(parsed_weapon.critical_damage == 9 && parsed_weapon.critical_multiplier == 2.5f);
        assert(parsed_weapon.critical_flags == 1 && parsed_weapon.critical_effect == 0x01002002);
        if (family_game == keening::GameId::Fnv)
            assert(parsed_weapon.weapon_mod_ids ==
                   (std::vector<keening::FormID>{0x01002003, 0x01002004}));
        else
            assert(parsed_weapon.weapon_mod_ids.empty());
    } else {
        assert(parsed_weapon.editor_id == "OblivionWeapon");
        assert(parsed_weapon.weapon_type == 5 && parsed_weapon.speed == 1.2f);
        assert(parsed_weapon.reach == 1.5f && parsed_weapon.flags == 3);
        assert(parsed_weapon.value == 130.0f && parsed_weapon.health == 200);
        assert(parsed_weapon.weight == 5.5f && parsed_weapon.min_damage == 9);
        assert(parsed_weapon.max_damage == 9 && parsed_weapon.enchantment == 25);
        assert(parsed_weapon.enchantment_id == 0x01002005);
    }
    assert(world.armors.size() == 1 && world.armors_by_id.size() == 1);
    const auto& parsed_armor = world.armors.front();
    assert(parsed_armor.form_id == 0x01000035);
    if (g_extended_tes4_headers) {
        assert(parsed_armor.editor_id == "TestArmor" && parsed_armor.value == 250.0f);
        assert(parsed_armor.health == 500 && parsed_armor.weight == 12.75f);
        assert(parsed_armor.armor_rating == 12.5f && parsed_armor.armor_flags == 3);
        assert(parsed_armor.damage_threshold == 8.5f);
        assert(parsed_armor.biped_flags == 0x00040005 && parsed_armor.general_flags == 0xa0);
        assert(parsed_armor.script_id == 0x01002101 && parsed_armor.enchantment_id == 0x01002102);
        assert(parsed_armor.repair_list_id == 0x01002103 && parsed_armor.biped_model_list_id == 0x01002104);
        assert(parsed_armor.pickup_sound_id == 0x01002105 && parsed_armor.drop_sound_id == 0x01002106);
        assert(parsed_armor.equipment_type == 2);
        assert(parsed_armor.model_path == "Armor\\Male.nif");
        assert(parsed_armor.male_world_model_path == "Armor\\MaleGround.nif");
        assert(parsed_armor.female_model_path == "Armor\\Female.nif");
        assert(parsed_armor.female_world_model_path == "Armor\\FemaleGround.nif");
        assert(parsed_armor.icon_path == "Interface\\Armor.dds");
        assert(parsed_armor.female_icon_path == "Interface\\ArmorFemale.dds");
        assert(parsed_armor.message_icon_path == "Interface\\ArmorMessage.dds");
        assert(parsed_armor.female_message_icon_path == "Interface\\ArmorFemaleMessage.dds");
    } else {
        assert(parsed_armor.editor_id == "OblivionArmor");
        assert(parsed_armor.armor_strength == 9 && parsed_armor.value == 300.0f);
        assert(parsed_armor.health == 450 && parsed_armor.weight == 18.25f);
        assert(parsed_armor.biped_flags == 0x20);
        assert(parsed_armor.enchantment_id == 0x01002107);
    }
    if (!g_extended_tes4_headers) {
        assert(world.clothings.size() == 1);
        const auto& clothing = world.clothings.front();
        assert(clothing.form_id == 0x01000036 && clothing.editor_id == "OblivionClothing");
        assert(clothing.value == 123.0f && clothing.weight == 0.75f);
        assert(clothing.biped_flags == 0x00020005 && clothing.enchantment_charge == 60);
        assert(clothing.enchantment_id == 0x01002201 && clothing.script_id == 0x01002202);
        assert(clothing.model_path == R"(Clothes\Male.nif)");
        assert(clothing.male_world_model_path == R"(Clothes\MaleGround.nif)");
        assert(clothing.female_model_path == R"(Clothes\Female.nif)");
        assert(clothing.female_world_model_path == R"(Clothes\FemaleGround.nif)");
        assert(clothing.icon_path == R"(Clothes\Male.dds)");
        assert(clothing.female_icon_path == R"(Clothes\Female.dds)");
    } else {
        assert(world.clothings.empty());
    }
    if (world.npcs.size() != 1 || world.npcs.front().script_id != 0x01001234 ||
        world.containers.size() != 1 || world.containers.front().script_id != 0) return 14;
    const auto& parsed_npc = world.npcs.front();
    assert(parsed_npc.race_id == 0x01000061 && parsed_npc.class_id == 0x01000062);
    assert(parsed_npc.death_item == 0x01000063 && parsed_npc.combat_style == 0x01000064);
    assert(parsed_npc.factions.size() == 1 && parsed_npc.faction_id == 0x01000065 &&
           parsed_npc.faction_rank == 4);
    assert(parsed_npc.ai_aggression == 2 && parsed_npc.ai_confidence == 3);
    if (g_extended_tes4_headers) {
        assert(parsed_npc.configuration_flags == 0x82 && parsed_npc.attributes.health == 300);
        const std::array<int32_t, 7> expected_special{5, 6, 7, 8, 9, 10, 11};
        assert(parsed_npc.special_attributes == expected_special);
        assert(parsed_npc.attributes.strength == 5 && parsed_npc.attributes.intelligence == 9);
        assert(parsed_npc.skills[0] == 21 && parsed_npc.skills[13] == 34);
        assert(parsed_npc.skill_offsets[0] == 0 && parsed_npc.skill_offsets[13] == 13);
        assert(parsed_npc.minimum_level == 1 && parsed_npc.maximum_level == 25);
        assert(parsed_npc.speed_multiplier == 115 && parsed_npc.karma == -42.5f);
        assert(parsed_npc.disposition_base == 45 && parsed_npc.template_flags == 0x0102);
        assert(parsed_npc.template_id == 0x01000067);
        assert(parsed_npc.ai_mood == 5 && parsed_npc.ai_services == 0x12345678);
        assert(parsed_npc.ai_teaches == 3 && parsed_npc.ai_max_training_level == 15);
        assert(parsed_npc.ai_assistance == 1 && parsed_npc.ai_aggro_radius_behavior == 1);
        assert(parsed_npc.ai_aggro_radius == 900 && parsed_npc.voice_type_id == 0x01000066);
        assert(parsed_npc.head_parts == std::vector<keening::FormID>{0x01000068});
        assert(parsed_npc.hair_id == 0x01000069 && parsed_npc.eye_ids == std::vector<keening::FormID>{0x0100006a});
        assert(parsed_npc.height == 1.15f && parsed_npc.weight == 0.75f);
    } else {
        assert(parsed_npc.configuration_flags == 0x18 && parsed_npc.level_value == -2);
        assert(parsed_npc.attributes.health == 222 && parsed_npc.attributes.magicka == 80);
        assert(parsed_npc.attributes.fatigue == 120 && parsed_npc.attributes.gold == 25);
        assert(parsed_npc.attributes.strength == 10 && parsed_npc.attributes.luck == 17);
        assert(parsed_npc.skills[0] == 1 && parsed_npc.skills[20] == 21);
        assert(parsed_npc.minimum_level == 3 && parsed_npc.maximum_level == 45);
        assert(parsed_npc.ai_services == 0x87654321 && parsed_npc.ai_teaches == 7);
        assert(parsed_npc.ai_max_training_level == 12);
        assert(parsed_npc.package_ids == std::vector<keening::FormID>{0x01000068});
        assert(parsed_npc.hair_id == 0x01000069 && parsed_npc.hair_length == 1.2f);
        assert(parsed_npc.hair_color == 0x0038220c);
    }
    if (g_extended_tes4_headers) {
        assert(world.creatures.size() == 1 && world.creatures_by_id.size() == 1);
        const auto& creature = world.creatures.front();
        assert(creature.form_id == 0x01000007 && creature.editor_id == "TestCreature");
        assert(creature.display_name == "Test Creature" &&
               creature.model_path == "Meshes\\Creatures\\Test.nif");
        assert(creature.configuration_flags == 0x82 && creature.level_value == 2);
        assert(creature.minimum_level == 1 && creature.maximum_level == 10);
        assert(creature.speed_multiplier == 115 && creature.karma == -25.0f);
        assert(creature.disposition_base == 40 && creature.template_flags == 0x0102);
        assert(creature.creature_type == 4 && creature.combat_skill == 10);
        assert(creature.magic_skill == 20 && creature.stealth_skill == 30);
        assert(creature.attributes.health == 350 && creature.base_damage == 24);
        assert((creature.special_attributes == std::array<uint8_t, 7>{1, 2, 3, 4, 5, 6, 7}));
        assert(creature.attributes.strength == 1 && creature.attributes.intelligence == 5);
        assert(creature.script_id == 0x01001001 && creature.unarmed_attack_effect_id == 0x01001002);
        assert(creature.unarmed_attack_animation == 6 && creature.death_item_id == 0x01001003);
        assert(creature.voice_type_id == 0x01001004 && creature.template_id == 0x01001005);
        assert(creature.combat_style_id == 0x01001006 && creature.body_part_data_id == 0x01001007);
        assert(creature.attack_reach == 9 && creature.turning_speed == 1.25f);
        assert(creature.base_scale == 1.5f && creature.foot_weight == 0.8f);
        assert(creature.impact_material == 3 && creature.sound_level == 2);
        assert(creature.inherits_sounds_from == 0x01001008);
        assert(creature.impact_dataset_id == 0x01001009 && creature.melee_weapon_list_id == 0x0100100a);
        assert(creature.factions.size() == 2 && creature.factions[1].faction_id == 0x0100100c &&
               creature.factions[1].rank == 5);
        assert((creature.inventory_items ==
                std::vector<std::pair<keening::FormID, int32_t>>{{0x0100100d, 3}}));
        assert(creature.spells == std::vector<keening::FormID>{0x0100100e});
    }
    assert(world.statics.size() == 1);
    assert(world.static_collections.size() == 1 && world.static_collections_by_id.size() == 1);
    const auto& static_collection = world.static_collections.front();
    assert(static_collection.form_id == 0x01000099);
    assert(static_collection.editor_id == "TestStaticCollection");
    assert(static_collection.model_path == R"(Meshes\Collections\Test.nif)");
    assert((static_collection.bounds == std::array<int16_t, 6>{-100, -200, -300, 100, 200, 300}));
    assert(static_collection.parts.size() == 2);
    assert(static_collection.parts[0].static_id == 0x01000001);
    assert(static_collection.parts[0].placements.size() == 2);
    assert(static_collection.parts[0].placements[0].position.x == 1.0f);
    assert(static_collection.parts[0].placements[0].rotation.z == 0.3f);
    assert(static_collection.parts[0].placements[1].scale == 0.75f);
    assert(static_collection.parts[1].static_id == 0x01000004);
    assert(static_collection.parts[1].placements.size() == 1);
    assert(static_collection.parts[1].placements[0].position.y == -2.0f);
    assert(static_collection.parts[1].placements[0].scale == 2.0f);
    assert(static_collection.model_subrecords.size() == 2);
    assert(static_collection.extension_subrecords.size() == 1);
    assert(world.unhandled_type_counts.find("SCOL") == world.unhandled_type_counts.end());
    assert(world.movable_statics.size() == 1 && world.movable_statics_by_id.size() == 1);
    const auto& movable_static = world.movable_statics.front();
    assert(movable_static.form_id == 0x01000004 && movable_static.editor_id == "TestMovableStatic");
    assert(movable_static.display_name == "Test Movable Static");
    assert(movable_static.model_path == "Meshes\\Test\\Movable.nif");
    assert(movable_static.bounds == (std::array<int16_t, 6>{-10, -20, -30, 10, 20, 30}));
    assert(movable_static.data == 0x05 && movable_static.sound_id == 0x01000049);
    assert(movable_static.model_subrecords.size() == 3);
    assert(movable_static.model_subrecords[0].type == "MODL");
    assert(movable_static.model_subrecords[1].type == "MODT");
    assert(movable_static.model_subrecords[2].type == "MODS");
    assert(movable_static.extension_subrecords.size() == 2);
    assert(movable_static.extension_subrecords[0].type == "DEST");
    assert(movable_static.extension_subrecords[1].type == "DSTD");
    if (g_extended_tes4_headers) {
        assert(world.ammunition.size() == 1 && world.ammunition_by_id.size() == 1);
        const auto& ammo = world.ammunition.front();
        assert(ammo.form_id == 0x01000033 && ammo.editor_id == "TestAmmo");
        assert(ammo.display_name == "Test Ammunition" && ammo.model_path == "Meshes\\Ammo\\Test.nif");
        assert(ammo.icon_path == "Interface\\Icons\\Test.dds");
        assert(ammo.small_icon_path == "Interface\\Icons\\TestSmall.dds");
        assert(ammo.speed == 2500.0f && ammo.flags == 0x03 && ammo.value == 17 && ammo.clip_rounds == 8);
        assert(ammo.pickup_sound_id == 0x01000101 && ammo.drop_sound_id == 0x01000102);
        assert(world.total_items == 4); // AMMO, WEAP, ARMO, and BOOK records
        if (family_game == keening::GameId::Fnv) {
            assert(ammo.script_id == 0x01000003 && ammo.ammo_effect_id == 0x01000105);
            assert(ammo.projectiles_per_shot == 3 && ammo.projectile_id == 0x01000103);
            assert(ammo.weight == 0.75f && ammo.consumed_ammo_id == 0x01000104);
            assert(ammo.consumed_percentage == 0.5f);
        } else {
            assert(ammo.script_id == 0 && ammo.ammo_effect_id == 0 && ammo.projectiles_per_shot == 0);
        }
    } else {
        assert(world.ammunition.empty());
    }
    assert(world.leveled_lists.size() == 3);
    assert(world.leveled_lists_by_id.size() == 3);
    const auto creature_list = world.leveled_lists_by_id.at(0x01000030);
    assert(creature_list->kind == keening::tes4::LeveledListRecord::Kind::Creature);
    assert(creature_list->entries.size() == 1 && creature_list->entries[0].form_id == 0x01000123);
    if (g_extended_tes4_headers) {
        assert(creature_list->chance_none == 0x85 && creature_list->flags == 0x02);
        assert(creature_list->entries[0].count == 2);
        assert(world.leveled_lists_by_id.at(0x01000032)->kind == keening::tes4::LeveledListRecord::Kind::Npc);
    } else {
        assert(creature_list->chance_none == 5 && creature_list->flags == 1);
        assert(creature_list->entries[0].count == 1);
        assert(world.leveled_lists_by_id.at(0x01000032)->kind == keening::tes4::LeveledListRecord::Kind::Spell);
    }
    assert(world.statics[0].editor_id == "TestStatic");
    assert(world.statics[0].model_path == "Meshes\\Test\\Test.nif");
    assert(world.cells.size() == 1);
    assert(world.cells[0].form_id == printable_cell_form_id);
    assert(world.cells[0].grid_x == -123456 && world.cells[0].grid_y == 654321);
    assert(world.cells[0].worldspace_id == 0x42);
    assert(world.cells[0].is_interior && world.cells[0].has_water);
    assert(world.cells[0].is_public);
    assert(world.cells[0].ambient_color == 0x11223344);
    assert(world.cells[0].sunlight_color == 0x55667788);
    assert(world.cells[0].fog_color == 0x99aabbcc);
    assert(world.cells[0].fog_near == 0.125f && world.cells[0].fog_far == 0.875f);
    assert(world.cells[0].directional_rotation_xy == 0x10203040);
    assert(world.cells[0].directional_rotation_z == 0x50607080);
    assert(world.cells[0].directional_fade == 0.75f);
    assert(world.cells[0].fog_clip_distance == 4096.0f);
    assert(world.cells[0].water_height == 128.5f);
    assert(world.cells[0].references.size() == 1);
    assert(world.reference_parent_by_id.count(0x01000003) == 1);
    assert(world.reference_parent_by_id.at(0x01000003) == printable_cell_form_id);
    const auto& placed = world.cells[0].references.front();
    assert(placed.ref_form_id == 0x01000003 && placed.base_form_id == 0x123);
    assert(placed.record_flags == 0x00000400);
    assert(placed.owner_id == 0x01000091 && placed.owner_rank == 3);
    assert(placed.lock_level == 42 && placed.lock_key_id == 0x01000092 && placed.lock_flags == 1);
    assert(placed.enable_parent_id == 0x01000093 && placed.enable_parent_flags == 1);
    assert(placed.count == 4 && placed.linked_reference_id == 0x01000094);
    assert(placed.target_id == 0x01000095 && placed.emittance_id == 0x01000096);
    assert(world.cells[0].water_type_id == 0x01000456);
    assert(world.cells[0].region_id == 0x01000789);
    assert(world.worldspaces.size() == 1);
    const auto& parsed_worldspace = world.worldspaces[0];
    assert(parsed_worldspace.form_id == 0x42);
    assert(parsed_worldspace.editor_id == "TestWorld");
    assert(parsed_worldspace.parent_worldspace_id == 0x01000077);
    assert(parsed_worldspace.climate_id == 0x01000078);
    assert(parsed_worldspace.water_type_id == 0x01000079);
    assert(parsed_worldspace.map_icon_path == "Textures\\WorldMap.dds");
    assert(parsed_worldspace.usable_map_size_x == 4096 && parsed_worldspace.usable_map_size_y == 8192);
    assert(parsed_worldspace.northwest_cell_x == -64 && parsed_worldspace.southeast_cell_y == 60);
    assert(parsed_worldspace.flags == 0x15);
    assert(parsed_worldspace.min_object_x == -262144.0f && parsed_worldspace.max_object_y == 245760.0f);
    assert(parsed_worldspace.music_type == 3);
    assert(parsed_worldspace.offset_data == std::vector<uint8_t>({0x11, 0x22, 0x33}));
    if (g_extended_tes4_headers) {
        assert(parsed_worldspace.encounter_zone_id == 0x01000080);
        assert(parsed_worldspace.parent_flags == 0x1234);
        assert(parsed_worldspace.lod_water_type_id == 0x01000081);
        assert(parsed_worldspace.lod_water_height == 96.5f);
        assert(parsed_worldspace.default_land_height == -2048.0f);
        assert(parsed_worldspace.default_water_height == 64.0f);
        assert(parsed_worldspace.small_icon_path == "Textures\\WorldMapSmall.dds");
        assert(parsed_worldspace.map_scale == 2.0f && parsed_worldspace.map_offset_y == 24.0f);
        assert(parsed_worldspace.image_space_id == 0x01000082);
        assert(parsed_worldspace.music_type_id == 0x01000083);
        assert(parsed_worldspace.water_noise_texture == "WaterNoise.dds");
        assert(parsed_worldspace.canopy_shadow_path == "WorldCanopy.nif");
        assert(world.cells[0].no_lod_water && !world.cells[0].force_hide_land);
        assert(world.cells[0].force_hide_land_flags == 0x5);
        assert(world.cells[0].fog_power == 0.5f);
        assert(world.cells[0].water_noise_texture == "WaterNoise.dds");
        assert(world.cells[0].region_ids.size() == 2 && world.cells[0].region_ids[1] == 0x0100078a);
        assert(world.cells[0].image_space_id == 0x01000801);
        assert(world.cells[0].encounter_zone_id == 0x01000802);
        assert(world.cells[0].climate_id == 0x01000803);
        assert(world.cells[0].acoustic_space_id == 0x01000804);
        assert(world.cells[0].music_type_id == 0x01000805);
        assert(world.cells[0].owner_id == 0x01000806 && world.cells[0].owner_rank == 7);
    } else {
        assert(world.cells[0].force_hide_land && !world.cells[0].no_lod_water);
        assert(world.cells[0].force_hide_land_flags == 0);
    }
    if (world.cells[0].references.size() != 1) return 15;
    assert(world.cells[0].references[0].ref_form_id == 0x01000003);
    assert(world.cells[0].references[0].base_form_id == 0x00000123);
    assert(world.unhandled_type_counts.at("ZZZZ") == 1);
    assert(world.unhandled_type_counts.find("STAT") == world.unhandled_type_counts.end());
    assert(world.unhandled_type_counts.find("MSTT") == world.unhandled_type_counts.end());
    assert(world.form_lists.size() == 1 && world.form_lists_by_id.size() == 1);
    assert(world.form_lists.front().form_id == 0x01000097);
    assert(world.form_lists.front().editor_id == "TestFormList");
    assert((world.form_lists.front().entries == std::vector<keening::FormID>{
        0x01000004, 0, 0x01000049}));
    assert(world.unhandled_type_counts.find("FLST") == world.unhandled_type_counts.end());
    assert(world.key_items.size() == 1 && world.key_items_by_id.size() == 1);
    const auto& key_item = world.key_items.front();
    assert(key_item.form_id == 0x01000098 && key_item.editor_id == "TestKey");
    assert(key_item.display_name == "Test Key" && key_item.model_path == R"(Meshes\Keys\TestKey.nif)");
    assert(key_item.icon_path == R"(Menus\Icons\TestKey.dds)");
    assert(key_item.small_icon_path == R"(Menus\Icons\TestKeySmall.dds)");
    assert(key_item.script_id == 0x010000a1 && key_item.pickup_sound_id == 0x010000a2);
    assert(key_item.drop_sound_id == 0x010000a3 && key_item.value == 25 && key_item.weight == 0.5f);
    assert((key_item.bounds == std::array<int16_t, 6>{-1, -2, -3, 1, 2, 3}));
    assert(key_item.model_subrecords.size() == 2 && key_item.extension_subrecords.size() == 1);
    assert(world.unhandled_type_counts.find("KEYM") == world.unhandled_type_counts.end());
    if (g_extended_tes4_headers) {
        assert(world.armor_addons.size() == 1 && world.armor_addons_by_id.size() == 1);
        const auto& addon = world.armor_addons.front();
        assert(addon.form_id == 0x01000037 && addon.editor_id == "TestArmorAddon");
        assert(addon.display_name == "Test Armor Addon");
        assert(addon.biped_flags == 0x00040005 && addon.general_flags == 0xa0);
        assert(addon.male_biped_model_path == R"(Characters\Body\Male.nif)");
        assert(addon.male_world_model_path == R"(Armor\MaleGround.nif)");
        assert(addon.female_biped_model_path == R"(Characters\Body\Female.nif)");
        assert(addon.female_world_model_path == R"(Armor\FemaleGround.nif)");
        assert(addon.male_icon_path == R"(Interface\Male.dds)");
        assert(addon.male_message_icon_path == R"(Interface\MaleMessage.dds)");
        assert(addon.female_icon_path == R"(Interface\Female.dds)");
        assert(addon.female_message_icon_path == R"(Interface\FemaleMessage.dds)");
        assert(addon.equipment_type == 2 && addon.data == (std::vector<uint8_t>{0x11, 0x22, 0x33}));
        assert(addon.armor_rating == 12.5f && addon.flags == 1);
        assert(addon.extended_dnam == (std::vector<uint8_t>{0xaa, 0xbb}));
        assert(world.eyes.size() == 1 && world.eyes_by_id.size() == 1);
        assert(world.eyes.front().form_id == 0x01000038 && world.eyes.front().editor_id == "TestEyes");
        assert(world.eyes.front().display_name == "Test Eyes");
        assert(world.eyes.front().texture_path == R"(Textures\Eyes.dds)" && world.eyes.front().flags == 0x05);
        assert(world.hairs.size() == 1 && world.hairs_by_id.size() == 1);
        assert(world.hairs.front().form_id == 0x01000039 && world.hairs.front().editor_id == "TestHair");
        assert(world.hairs.front().display_name == "Test Hair");
        assert(world.hairs.front().model_path == R"(Characters\Hair\Test.nif)");
        assert(world.hairs.front().texture_path == R"(Textures\Hair.dds)");
        assert(world.hairs.front().flags == 0x09);
        assert(world.head_parts.size() == 2 && world.head_parts_by_id.size() == 2);
        const auto& head_part = *world.head_parts_by_id.at(0x0100003a);
        assert(head_part.form_id == 0x0100003a && head_part.editor_id == "TestHeadPart");
        assert(head_part.display_name == "Test Head Part");
        assert(head_part.model_path == R"(Characters\Head\Test.nif)");
        assert(head_part.flags == 0x01);
        assert(head_part.extra_parts == std::vector<keening::FormID>{0x0100003b});
        assert(head_part.model_metadata.at("MODT") == (std::vector<uint8_t>{0xaa, 0xbb, 0xcc}));
        assert(head_part.model_metadata.at("MODS") == (std::vector<uint8_t>{0x01, 0x02, 0x03, 0x04}));
        assert(head_part.model_metadata.at("MODD") == (std::vector<uint8_t>{0x01}));
        assert(world.body_part_data.size() == 1 && world.body_part_data_by_id.size() == 1);
        const auto& body_data = *world.body_part_data_by_id.at(0x0100003c);
        assert(body_data.editor_id == "TestBodyParts" && body_data.model_path == R"(Characters\TestBody.nif)");
        assert(body_data.ragdoll_id == 0x01002007 && body_data.parts.size() == 2);
        const auto& torso = body_data.parts[0];
        assert(torso.name == "Torso" && torso.node_name == "Bip01 Spine2");
        assert(torso.vats_target == "Bip01 Spine2" && torso.ik_start_node == "Bip01 Spine1");
        assert(torso.damage_multiplier == 2.5f && torso.flags == 0x09 && torso.part_type == 1);
        assert(torso.health_percent == 75 && torso.actor_value == -3 && torso.to_hit_chance == 64);
        assert(torso.explosion_chance == 25 && torso.explosion_debris_count == 4);
        assert(torso.explosion_debris_id == 0x01002001 && torso.explosion_id == 0x01002002);
        assert(torso.tracking_max_angle == 45.0f && torso.explosion_debris_scale == 1.25f);
        assert(torso.sever_debris_count == 3 && torso.sever_debris_id == 0x01002003);
        assert(torso.sever_explosion_id == 0x01002004 && torso.sever_debris_scale == 0.75f);
        assert(torso.gore_translation.x == 1.0f && torso.gore_translation.y == 2.0f && torso.gore_translation.z == 3.0f);
        assert(torso.gore_rotation.x == 4.0f && torso.gore_rotation.y == 5.0f && torso.gore_rotation.z == 6.0f);
        assert(torso.sever_impact_dataset_id == 0x0100003d && torso.explosion_impact_dataset_id == 0x0100003d);
        assert(world.impact_datasets.size() == 1 && world.impact_datasets_by_id.size() == 1);
        const auto& impact_dataset = *world.impact_datasets_by_id.at(0x0100003d);
        assert(impact_dataset.editor_id == "TestImpactDataset");
        assert(impact_dataset.impacts[0] == 0x01003000 && impact_dataset.impacts[11] == 0);
        assert(impact_dataset.raw_data.size() == 50);
        assert(impact_dataset.raw_data[48] == 0xde && impact_dataset.raw_data[49] == 0xad);
        assert(world.unhandled_type_counts.find("IPDS") == world.unhandled_type_counts.end());
        assert(world.impacts.size() == 1 && world.impacts_by_id.size() == 1);
        const auto& parsed_impact = *world.impacts_by_id.at(0x01003000);
        assert(parsed_impact.editor_id == "TestStoneImpact");
        assert(parsed_impact.model_path == R"(Effects\Impact\Stone.nif)");
        assert(parsed_impact.effect_duration == 0.5f && parsed_impact.effect_orientation == 1);
        assert(parsed_impact.angle_threshold == 35.0f && parsed_impact.placement_radius == 12.0f);
        assert(parsed_impact.sound_level == 2 && parsed_impact.flags == 0x04);
        assert(parsed_impact.raw_data.size() == 24);
        assert(parsed_impact.has_decal_data && parsed_impact.decal_min_width == 0.1f);
        assert(parsed_impact.decal_max_width == 0.9f && parsed_impact.decal_min_height == 0.2f);
        assert(parsed_impact.decal_max_height == 0.8f && parsed_impact.decal_depth == 0.3f);
        assert(parsed_impact.decal_shininess == 0.4f && parsed_impact.decal_parallax_scale == 1.5f);
        assert(parsed_impact.decal_parallax_passes == 3 && parsed_impact.decal_flags == 7);
        assert(parsed_impact.decal_unused == (std::array<uint8_t, 2>{0xaa, 0xbb}));
        assert(parsed_impact.decal_color == 0x11223344 && parsed_impact.decal_data_raw.size() == 36);
        assert(parsed_impact.texture_set_id == 0x01003100 && parsed_impact.sound_id == 0x01003101);
        assert(parsed_impact.secondary_sound_id == 0x01003102);
        assert(parsed_impact.model_metadata.at("MODT") == (std::vector<uint8_t>{0x12, 0x34}));
        assert(world.unhandled_type_counts.find("IPCT") == world.unhandled_type_counts.end());
        assert(torso.sever_decal_count == 7 && torso.explosion_decal_count == 8);
        assert(torso.unused == (std::array<uint8_t, 2>{0xaa, 0xbb}));
        assert(torso.limb_replacement_scale == 1.5f);
        assert(torso.limb_replacement_model == R"(Characters\Gore\Torso.nif)");
        assert(torso.gore_target_bone == "Bip01 Spine2");
        assert(torso.texture_file_hashes == (std::vector<uint8_t>{0xaa, 0xbb, 0xcc}));
        const auto& unnamed_part = body_data.parts[1];
        assert(unnamed_part.name.empty() && unnamed_part.node_name == "Bip01 Head");
        assert(unnamed_part.vats_target == "Bip01 Head" && unnamed_part.damage_multiplier == 1.0f);
        assert(body_data.model_metadata.at("MODT") == (std::vector<uint8_t>{0x10, 0x20}));
        assert(world.unhandled_type_counts.find("BPTD") == world.unhandled_type_counts.end());
        assert(world.unhandled_type_counts.find("HDPT") == world.unhandled_type_counts.end());
        assert(world.unhandled_type_counts.find("ARMA") == world.unhandled_type_counts.end());
        assert(world.unhandled_type_counts.find("EYES") == world.unhandled_type_counts.end());
        assert(world.unhandled_type_counts.find("HAIR") == world.unhandled_type_counts.end());
        assert(world.navmeshes.size() == 1);
        assert(world.navmeshes.front().form_id == 0x01000089);
        assert(world.navmeshes.front().cell_id == 0x01000088);
        assert(world.unhandled_type_counts.find("NAVM") == world.unhandled_type_counts.end());
        assert(world.idle_animations.size() == 1);
        assert(world.idle_animations.front().form_id == 0x01000090);
        assert(world.unhandled_type_counts.find("IDLE") == world.unhandled_type_counts.end());
        assert(world.notes.size() == 1 && world.notes.front().form_id == 0x01000091);
        assert(world.notes.front().text_or_topic_data == str("Note text"));
        assert(world.unhandled_type_counts.find("NOTE") == world.unhandled_type_counts.end());
        assert(world.terminals.size() == 1 && world.terminals.front().form_id == 0x01000092);
        assert(world.terminals.front().menu_items.size() == 1);
        assert(world.terminals.front().menu_items.front().text == "Family menu");
        assert(world.unhandled_type_counts.find("TERM") == world.unhandled_type_counts.end());
        assert(world.idle_markers.size() == 1 && world.idle_markers.front().form_id == 0x01000093);
        assert(world.idle_markers.front().animation_ids == (std::vector<uint32_t>{0x01000090}));
        assert(world.unhandled_type_counts.find("IDLM") == world.unhandled_type_counts.end());
        assert(world.actor_value_info.size() == 1);
        assert(world.actor_value_info.front().form_id == 0x01000094);
        assert(world.unhandled_type_counts.find("AVIF") == world.unhandled_type_counts.end());
        assert(world.voice_types.size() == 1 && world.voice_types.front().form_id == 0x01000095);
        assert(world.voice_types.front().flags == 0x02);
        assert(world.unhandled_type_counts.find("VTYP") == world.unhandled_type_counts.end());
        assert(world.animated_objects.size() == 1);
        assert(world.animated_objects.front().form_id == 0x01000096);
        assert(world.animated_objects.front().idle_animation_id == 0x01000090);
        assert(world.unhandled_type_counts.find("ANIO") == world.unhandled_type_counts.end());
    } else {
        assert(world.armor_addons.empty() && world.eyes.empty() && world.head_parts.empty() &&
               world.body_part_data.empty() && world.impact_datasets.empty() && world.impacts.empty() &&
               world.hairs.empty());
    }

    const std::string audit_mode = argc > 1 ? argv[1] : "";
    const bool filtered_real_plugins = audit_mode == "--filtered" ||
        audit_mode == "--filtered-fo3" || audit_mode == "--filtered-fnv" ||
        audit_mode == "--appearance-fo3" || audit_mode == "--bodyparts-fo3";
    const bool appearance_audit = audit_mode == "--appearance-fo3";
    const bool bodypart_audit = audit_mode == "--bodyparts-fo3";
    const bool focused_audit = appearance_audit || bodypart_audit;
    const auto audit_game = (audit_mode == "--filtered-fo3" || appearance_audit || bodypart_audit)
        ? keening::GameId::Fo3
        : audit_mode == "--filtered-fnv" ? keening::GameId::Fnv : keening::GameId::Tes4;
    if (family_dispatch) {
        const auto game = family_game;
        auto context = keening::GameContext::create(game);
        if (!context || context->game_id() != game || context->format() != keening::EsmFormat::TES4)
            return 10;
        const uint32_t expected_bsa_version = game == keening::GameId::Tes4 ? 103u : 104u;
        if (context->bsa_version() != expected_bsa_version) return 11;
        keening::ESMReader family_reader;
        if (!family_reader.load(path.string(), game) || family_reader.count_of("STAT") != 1)
            return 12;
        keening::ESMReader filtered_family_reader;
        if (!filtered_family_reader.load_types(path.string(), {"STAT"}, game) ||
            filtered_family_reader.get_records().size() != 1 ||
            filtered_family_reader.count_of("STAT") != 1 ||
            filtered_family_reader.count_of("KEYM") != 1)
            return 19;
        const auto parsed_stat = family_reader.records_of_type("STAT").front();
        if (parsed_stat->auxiliary != 0x11223344) return 16;
        if (game == keening::GameId::Fo3 || game == keening::GameId::Fnv) {
            if (family_reader.get_header_record().form_version != 0x5566 ||
                family_reader.get_header_record().auxiliary2 != 0x7788 ||
                parsed_stat->form_version != 0x5566 || parsed_stat->auxiliary2 != 0x7788)
                return 17;
            if (parsed_stat->group_path.empty() || parsed_stat->group_path[0].stamp != 0x3344 ||
                parsed_stat->group_path[0].extended_unknown !=
                    std::array<uint8_t, 6>{0x55, 0x66, 0x77, 0x88, 0x99, 0xaa})
                return 18;
        }
    }
    const int first_plugin_argument = filtered_real_plugins ? 2 : (family_dispatch ? argc : 1);
    std::set<std::string> audit_types{
        "GMST", "WRLD", "CELL", "LAND", "REGN", "STAT", "LIGH", "SOUN", "REFR", "ACHR", "ACRE",
        "WTHR", "CLMT", "WATR", "GRAS", "TREE", "FURN", "LVLC", "LVLI", "LVSP", "NPC_", "CREA", "WEAP", "ARMO", "ARMA", "EYES", "HAIR", "CLOT", "BOOK",
        "ALCH", "INGR", "MISC", "SPEL", "ENCH", "DIAL", "INFO", "QUST", "SCPT", "IPDS", "IPCT"};
    if (audit_mode == "--appearance-fo3")
        audit_types = {"NPC_", "ARMA", "EYES", "HAIR", "HDPT"};
    if (bodypart_audit)
        audit_types = {"NPC_", "CREA", "BPTD", "IPDS", "IPCT"};
    for (int argument = first_plugin_argument; argument < argc; ++argument) {
        keening::ESMReader real_reader;
        const bool loaded = filtered_real_plugins
            ? real_reader.load_types(argv[argument], audit_types, audit_game)
            : real_reader.load(argv[argument], keening::GameId::Tes4);
        if (!loaded) {
            std::cerr << argv[argument] << ": " << real_reader.last_error() << "\n";
            return 1;
        }
        keening::tes4::WorldData real_world;
        if (!parser.parse_all(real_reader, real_world) ||
            real_world.total_records != real_reader.get_records().size()) {
            std::cerr << argv[argument] << ": TES4 semantic dispatch failed\n";
            return 1;
        }
        if (real_reader.count_of("NPC_") != real_world.npcs.size()) {
            std::cerr << argv[argument] << ": NPC_ semantic count does not match selected records\n";
            return 1;
        }
        if (appearance_audit && (real_reader.count_of("ARMA") != real_world.armor_addons.size() ||
            real_reader.count_of("EYES") != real_world.eyes.size() ||
            real_reader.count_of("HAIR") != real_world.hairs.size() ||
            real_reader.count_of("HDPT") != real_world.head_parts.size())) {
            std::cerr << argv[argument] << ": appearance semantic counts do not match selected records\n";
            return 1;
        }
        if (bodypart_audit && real_reader.count_of("BPTD") != real_world.body_part_data.size()) {
            std::cerr << argv[argument] << ": BPTD semantic count does not match selected records\n";
            return 1;
        }
        if (bodypart_audit && real_reader.count_of("IPDS") != real_world.impact_datasets.size()) {
            std::cerr << argv[argument] << ": IPDS semantic count does not match selected records\n";
            return 1;
        }
        if (bodypart_audit && real_reader.count_of("IPCT") != real_world.impacts.size()) {
            std::cerr << argv[argument] << ": IPCT semantic count does not match selected records\n";
            return 1;
        }
        if (bodypart_audit) {
            size_t impact_links = 0;
            size_t unresolved_impact_links = 0;
            size_t body_dataset_links = 0;
            size_t unresolved_body_dataset_links = 0;
            for (const auto& body : real_world.body_part_data) {
                for (const auto& part : body.parts) {
                    for (const auto dataset_id : {part.sever_impact_dataset_id,
                                                   part.explosion_impact_dataset_id}) {
                        if (dataset_id == 0) continue;
                        ++body_dataset_links;
                        if (real_world.impact_datasets_by_id.find(dataset_id) ==
                            real_world.impact_datasets_by_id.end())
                            ++unresolved_body_dataset_links;
                    }
                }
            }
            for (const auto& dataset : real_world.impact_datasets) {
                for (const auto impact_id : dataset.impacts) {
                    if (impact_id == 0) continue;
                    ++impact_links;
                    if (real_world.impacts_by_id.find(impact_id) == real_world.impacts_by_id.end())
                        ++unresolved_impact_links;
                }
            }
            std::cout << "  IPDS->IPCT links: " << impact_links << ", unresolved: "
                      << unresolved_impact_links << "\n";
            std::cout << "  BPTD->IPDS links: " << body_dataset_links << ", unresolved: "
                      << unresolved_body_dataset_links << "\n";
        }
        if (!focused_audit && (real_reader.count_of("WTHR") != real_world.weathers.size() ||
            real_reader.count_of("CLMT") != real_world.climates.size() ||
            real_reader.count_of("WATR") != real_world.waters.size() ||
            real_reader.count_of("GRAS") != real_world.grasses.size() ||
            real_reader.count_of("TREE") != real_world.trees.size() ||
            real_reader.count_of("REGN") != real_world.regions.size() ||
            real_reader.count_of("FURN") != real_world.furniture.size())) {
            std::cerr << argv[argument] << ": environment/grass/tree semantic counts do not match selected records\n";
            return 1;
        }
        if (!focused_audit && (real_reader.count_of("ALCH") != real_world.alchemies.size() ||
            real_reader.count_of("INGR") != real_world.ingredients.size() ||
            real_reader.count_of("MISC") != real_world.misc_items.size() ||
            real_reader.count_of("WEAP") != real_world.weapons.size() ||
            real_reader.count_of("ARMO") != real_world.armors.size() ||
            real_reader.count_of("ARMA") != real_world.armor_addons.size() ||
            real_reader.count_of("EYES") != real_world.eyes.size() ||
            real_reader.count_of("HDPT") != real_world.head_parts.size() ||
            real_reader.count_of("BPTD") != real_world.body_part_data.size() ||
            real_reader.count_of("HAIR") != real_world.hairs.size() ||
            real_reader.count_of("CLOT") != real_world.clothings.size() ||
            real_reader.count_of("BOOK") != real_world.books.size() ||
            real_reader.count_of("SPEL") != real_world.spells.size() ||
            real_reader.count_of("ENCH") != real_world.enchantments.size() ||
            real_reader.count_of("CREA") != real_world.creatures.size() ||
            real_reader.count_of("IPDS") != real_world.impact_datasets.size() ||
            real_reader.count_of("IPCT") != real_world.impacts.size() ||
            real_reader.count_of("DIAL") != real_world.dialogues.size() ||
            real_reader.count_of("INFO") != real_world.dialogue_infos.size() ||
            real_reader.count_of("QUST") != real_world.quests.size() ||
            real_reader.count_of("SCPT") != real_world.scripts.size())) {
            std::cerr << argv[argument] << ": item record counts do not match semantic dispatch\n";
            return 1;
        }
        size_t attached_lands = 0;
        for (const auto& land : real_world.lands) {
            if (land.cell_id == 0) continue;
            const auto cell = real_world.cells_by_id.find(land.cell_id);
            if (cell == real_world.cells_by_id.end() ||
                land.grid_x != cell->second->grid_x || land.grid_y != cell->second->grid_y ||
                land.worldspace_id != cell->second->worldspace_id) {
                std::cerr << argv[argument] << ": LAND owning CELL/worldspace mismatch\n";
                return 1;
            }
            ++attached_lands;
        }
        std::cout << argv[argument] << ": " << real_world.total_records
                  << " records, " << real_reader.get_type_counts().size()
                  << " record/group types, " << real_world.unhandled_type_counts.size()
                  << " unhandled semantic types, " << real_world.cells.size() << " cells, ";
        size_t attached_references = 0;
        for (const auto& parsed_cell : real_world.cells)
            attached_references += parsed_cell.references.size();
        std::cout << attached_references << " attached references\n";
        std::cout << "  " << real_world.npcs.size() << " typed NPC records\n";
        std::cout << "  typed DIAL/INFO/QUST/SCPT counts: "
                  << real_world.dialogues.size() << "/" << real_world.dialogue_infos.size() << "/"
                  << real_world.quests.size() << "/" << real_world.scripts.size() << "\n";
        std::cout << "  typed ALCH/INGR/MISC/WEAP/ARMO/ARMA/EYES/HAIR/CLOT/BOOK/SPEL/ENCH/CREA counts: "
                  << real_reader.count_of("ALCH") << "/" << real_reader.count_of("INGR") << "/"
                  << real_reader.count_of("MISC") << "/" << real_reader.count_of("WEAP") << "/"
                  << real_reader.count_of("ARMO") << "/" << real_reader.count_of("ARMA") << "/"
                  << real_reader.count_of("EYES") << "/" << real_reader.count_of("HAIR") << "/"
                  << real_reader.count_of("CLOT") << "/"
                  << real_reader.count_of("BOOK") << "/" << real_reader.count_of("SPEL") << "/"
                  << real_reader.count_of("ENCH") << "/" << real_reader.count_of("CREA")
                  << "\n";
        std::cout << "  " << attached_lands << "/" << real_world.lands.size()
                  << " LAND records attached to CELL coordinates/worldspaces\n";
        if (!real_world.leveled_lists.empty()) {
            size_t leveled_entries = 0;
            for (const auto& list : real_world.leveled_lists)
                leveled_entries += list.entries.size();
            std::cout << "  " << real_world.leveled_lists.size() << " leveled lists, "
                      << leveled_entries << " entries (LVLC "
                      << real_reader.count_of("LVLC") << ", LVLI "
                      << real_reader.count_of("LVLI") << ", LVSP "
                      << real_reader.count_of("LVSP") << ")\n";
        }
    }

    const fs::path malformed_path = fs::temp_directory_path() / "kagrenac_tes4_bad_compressed_size.esp";
    std::vector<uint8_t> malformed_file = header;
    std::vector<uint8_t> malformed_payload;
    sub(malformed_payload, "EDID", str("BadCompressedSize"));
    const auto malformed_record = compressed_record(
        "STAT", 0x01000010, malformed_payload,
        static_cast<uint32_t>(malformed_payload.size() + 1));
    const auto malformed_group = grup(fourcc("STAT"), 0, malformed_record);
    malformed_file.insert(malformed_file.end(), malformed_group.begin(), malformed_group.end());
    {
        std::ofstream malformed_out(malformed_path, std::ios::binary);
        malformed_out.write(reinterpret_cast<const char*>(malformed_file.data()),
                             static_cast<std::streamsize>(malformed_file.size()));
    }
    keening::ESMReader malformed_reader;
    assert(!malformed_reader.load(malformed_path.string(),
                                  family_dispatch ? family_game : keening::GameId::Tes4));
    assert(malformed_reader.last_error().find("compressed record size mismatch") != std::string::npos);

    if (family_dispatch && family_game == keening::GameId::Fnv) {
        const fs::path bad_adler_path =
            fs::temp_directory_path() / "kagrenac_tes4_fnv_bad_land_adler.esp";
        std::vector<uint8_t> bad_land_payload;
        sub(bad_land_payload, "EDID", str("BadAdlerRetailLand"));
        auto bad_adler_land = compressed_record("LAND", 0x01000020, bad_land_payload);
        bad_adler_land.back() ^= 0x01; // Preserve DEFLATE bytes; corrupt only Adler-32.
        auto bad_adler_group = grup(fourcc("LAND"), 0, bad_adler_land);
        std::vector<uint8_t> bad_adler_file = header;
        bad_adler_file.insert(bad_adler_file.end(), bad_adler_group.begin(), bad_adler_group.end());
        {
            std::ofstream bad_adler_out(bad_adler_path, std::ios::binary);
            bad_adler_out.write(reinterpret_cast<const char*>(bad_adler_file.data()),
                                static_cast<std::streamsize>(bad_adler_file.size()));
        }
        keening::ESMReader bad_adler_reader;
        assert(bad_adler_reader.load_types(bad_adler_path.string(), {"LAND"},
                                           keening::GameId::Fnv));
        assert(bad_adler_reader.records_of_type("LAND").size() == 1);
        const auto* bad_adler_edid = bad_adler_reader.records_of_type("LAND").front()->find("EDID");
        assert(bad_adler_edid && bad_adler_edid->as_string() == "BadAdlerRetailLand");
        fs::remove(bad_adler_path);
    }

    fs::remove(path);
    fs::remove(malformed_path);
    return 0;
}
