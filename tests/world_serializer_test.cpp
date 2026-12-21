#include <keening/tes3/record_parser.hpp>
#include <keening/tes3/record_registry.hpp>
#include <keening/tes3/world_serializer.hpp>
#include <cassert>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>

namespace fs = std::filesystem;
using namespace keening;
using namespace keening::tes3;

static ESMRecord make_record(const std::string& type, uint32_t id) {
    ESMRecord r;
    r.type = (type == "KEY") ? "KEY_" : type;
    r.flags = id * 3u;
    r.form_id = 0;
    r.auxiliary = id + 1000;
    SubRecord s;
    s.type = "TEST";
    s.data = {static_cast<uint8_t>(id), 0x7f, 0x00, 0xff};
    r.subrecords.push_back(std::move(s));
    return r;
}

int main() {
    const std::vector<std::string> types = {
        "LAND","CELL","LTEX","REGN","PGRD","STAT","CONT","DOOR","ACTI","LIGH",
        "WEAP","ARMO","CLOT","BOOK","ALCH","INGR","MISC","KEY","KEY_","APPA","REPA","LOCK","PROB",
        "NPC_","CREA","CLAS","RACE","FACT","BSGN","BODY","LEVI","LEVC",
        "GMST","GLOB","SKIL","MGEF","SPEL","ENCH","DIAL","INFO","JOUR","QUST",
        "SCPT","SSCR","SOUN","SNDG"
    };

    assert(tes3_record_registry().size() >= types.size());
    for (const auto& type : types) assert(tes3_record_registry().has(type));

    WorldData source;
    source.raw_header_record.type = "TES3";
    source.raw_header_record.auxiliary = 0x12345678;
    source.raw_header_record.flags = 0x9abcdef0;
    SubRecord hed; hed.type = "HEDR"; hed.data.assign(300, 0); source.raw_header_record.subrecords.push_back(hed);
    source.header.num_records = static_cast<uint32_t>(types.size());
    uint32_t id = 1;
    for (const auto& type : types) source.raw_records.push_back(make_record(type, id++));
    WorldData::PluginLayer source_layer;
    source_layer.path = "/game/Data Files/Morrowind.esm";
    source_layer.name = "Morrowind.esm";
    source_layer.header_record = source.raw_header_record;
    source_layer.header = source.header;
    source_layer.first_record = 0;
    source_layer.record_count = source.raw_records.size();
    source.plugin_layers.push_back(source_layer);

    const fs::path dir = fs::temp_directory_path() / "kagrenac_world_serializer_test";
    fs::remove_all(dir);
    fs::create_directories(dir);

    WorldSerializer serializer;
    const auto bin = dir / "records.bin";
    assert(serializer.serialize_binary(source, bin.string()));

    // Container integers are fixed little-endian so bake tools on other
    // architectures can consume the same artifact bytes.
    {
        std::ifstream format(bin, std::ios::binary);
        uint8_t header[8]{};
        assert(format.read(reinterpret_cast<char*>(header), sizeof(header)));
        assert(std::string(reinterpret_cast<const char*>(header), 4) == "KAGR");
        assert(header[4] == 3 && header[5] == 0 && header[6] == 0 && header[7] == 0);
    }

    WorldData from_bin;
    assert(serializer.deserialize_binary(bin.string(), from_bin));
    assert(from_bin.raw_records.size() == source.raw_records.size());
    for (size_t i = 0; i < source.raw_records.size(); ++i) {
        assert(from_bin.raw_records[i].type == source.raw_records[i].type);
        assert(from_bin.raw_records[i].flags == source.raw_records[i].flags);
        assert(from_bin.raw_records[i].form_id == source.raw_records[i].form_id);
        assert(from_bin.raw_records[i].subrecords[0].data == source.raw_records[i].subrecords[0].data);
    }

    assert(from_bin.raw_header_record.auxiliary == source.raw_header_record.auxiliary);
    assert(from_bin.raw_header_record.flags == source.raw_header_record.flags);
    assert(from_bin.raw_header_record.subrecords[0].data == source.raw_header_record.subrecords[0].data);
    assert(from_bin.plugin_layers.size() == 1);
    assert(from_bin.plugin_layers[0].path == source_layer.path);
    assert(from_bin.plugin_layers[0].name == source_layer.name);
    assert(from_bin.plugin_layers[0].first_record == 0);
    assert(from_bin.plugin_layers[0].record_count == source.raw_records.size());
    assert(from_bin.plugin_layers[0].header_record.subrecords[0].data
           == source_layer.header_record.subrecords[0].data);

    // LAND/REFR/PGRD consolidated stores: one file per dataset, never one file per cell.
    LandRecord land;
    land.grid_x = 4; land.grid_y = -2; land.flags = 7; land.height_offset = 12.5f;
    land.has_heights = true; land.heights.assign(65 * 65, 1); land.heightmap.assign(65 * 65, 8);
    source.lands.push_back(land);
    CellRecord cell; cell.editor_id = "Balmora"; cell.is_interior = true;
    CellReference ref; ref.refr_index = 42; ref.object_id = "ex_door_01"; ref.position = {1,2,3}; ref.rotation = {4,5,6}; ref.scale = 2.0f; ref.has_scale = true;
    cell.references.push_back(ref); source.cells.push_back(cell);
    PathGridRecord pg; pg.editor_id = "Balmora"; pg.width=2; pg.height=1; pg.points.push_back({{1,2,3}, 0x12340201, 2, 1, 0x1234}); pg.edges.push_back(0); source.pathgrids.push_back(pg);

    assert(serializer.serialize_land_binary(source, (dir/"land.bin").string()));
    assert(serializer.serialize_refs_binary(source, (dir/"refs.bin").string()));
    assert(serializer.serialize_pathgrid_binary(source, (dir/"pathgrid.bin").string()));

    WorldData land_out; assert(serializer.deserialize_land_binary((dir/"land.bin").string(), land_out));
    assert(land_out.lands.size() == 1 && land_out.lands[0].grid_x == 4 && land_out.lands[0].grid_y == -2);
    WorldData refs_out; assert(serializer.deserialize_refs_binary((dir/"refs.bin").string(), refs_out));
    assert(refs_out.cells.size() == 1 && refs_out.cells[0].references.size() == 1 && refs_out.cells[0].references[0].object_id == "ex_door_01");
    WorldData pg_out; assert(serializer.deserialize_pathgrid_binary((dir/"pathgrid.bin").string(), pg_out));
    assert(pg_out.pathgrids.size() == 1 && pg_out.pathgrids[0].points.size() == 1 && pg_out.pathgrids[0].edges.size() == 1);
    assert(pg_out.pathgrids[0].points[0].connection_count == 2 && pg_out.pathgrids[0].points[0].flags == 1 && pg_out.pathgrids[0].points[0].unknown == 0x1234);

    fs::remove_all(dir);
    std::cout << "world_serializer_test: PASS\n";
}
