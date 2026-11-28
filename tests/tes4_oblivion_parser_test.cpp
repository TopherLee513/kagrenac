/** @file tests/tes4_oblivion_parser_test.cpp
 *  @brief Synthetic TES4/Oblivion parser regression test.
 */
#include "keening/tes4/record_parser.hpp"
#include "keening/core/esm_reader.hpp"
#include <cassert>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <vector>

namespace fs = std::filesystem;

static void u16(std::vector<uint8_t>& b, uint16_t v) { b.push_back(v & 0xff); b.push_back(v >> 8); }
static void u32(std::vector<uint8_t>& b, uint32_t v) { for (int i=0;i<4;++i) b.push_back(static_cast<uint8_t>(v >> (8*i))); }
static void tag(std::vector<uint8_t>& b, const char* s) { b.insert(b.end(), s, s+4); }
static void sub(std::vector<uint8_t>& b, const char* t, const std::vector<uint8_t>& p) { tag(b,t); u16(b, static_cast<uint16_t>(p.size())); b.insert(b.end(),p.begin(),p.end()); }
static std::vector<uint8_t> str(const char* s) { return std::vector<uint8_t>(s, s+std::strlen(s)+1); }

static std::vector<uint8_t> record(const char* type, uint32_t form, const std::vector<uint8_t>& payload,
                                    uint32_t flags = 0) {
    std::vector<uint8_t> b; tag(b,type); u32(b, static_cast<uint32_t>(payload.size()));
    u32(b,flags); u32(b,form); u32(b,0); b.insert(b.end(),payload.begin(),payload.end()); return b;
}

static std::vector<uint8_t> grup(const char* label, const std::vector<uint8_t>& children) {
    std::vector<uint8_t> b; tag(b,"GRUP"); u32(b, static_cast<uint32_t>(20+children.size()));
    tag(b,label); u32(b,0); u32(b,0); b.insert(b.end(),children.begin(),children.end()); return b;
}

int main() {
    const fs::path path = fs::temp_directory_path() / "kagrenac_tes4_oblivion_test.esp";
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
    auto stat = record("STAT",0x01000001,stat_payload);

    // A common TES4 record outside our semantic registry proves that unknown
    // types remain visible to the coverage report rather than being discarded.
    std::vector<uint8_t> key_payload; sub(key_payload,"EDID",str("TestKey"));
    auto key = record("KEYM",0x01000002,key_payload);
    stat.insert(stat.end(), key.begin(), key.end());
    auto world_group = grup("STAT", stat); file.insert(file.end(),world_group.begin(),world_group.end());

    std::ofstream out(path,std::ios::binary); out.write(reinterpret_cast<const char*>(file.data()),file.size()); out.close();

    keening::ESMReader reader;
    assert(reader.load(path.string()));
    assert(reader.format() == keening::EsmFormat::TES4);
    assert(reader.get_hedr().masters.size() == 1);
    assert(reader.get_hedr().masters[0].name == "Oblivion.esm");
    assert(reader.count_of("STAT") == 1);
    assert(reader.count_of("KEYM") == 1);

    keening::tes4::WorldData world;
    keening::tes4::RecordParser parser;
    assert(parser.parse_all(reader, world));
    assert(world.statics.size() == 1);
    assert(world.statics[0].editor_id == "TestStatic");
    assert(world.statics[0].model_path == "Meshes\\Test\\Test.nif");
    assert(world.unhandled_type_counts.at("KEYM") == 1);
    assert(world.unhandled_type_counts.find("STAT") == world.unhandled_type_counts.end());

    fs::remove(path);
    return 0;
}
