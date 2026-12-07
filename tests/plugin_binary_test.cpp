/**
 * @file tests/plugin_binary_test.cpp
 * @brief Regression test for complete ESM/ESP binary export.
 */
#include <keening/esm_reader.hpp>
#include <keening/core/game_reader.hpp>
#include <keening/plugin_binary.hpp>
#include <keening/tes3/record_parser.hpp>
#include <keening/tes3/record_serializer.hpp>

#include <filesystem>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <vector>

namespace fs = std::filesystem;

static void write_u32(std::ofstream& out, std::uint32_t v) {
    out.write(reinterpret_cast<const char*>(&v), sizeof(v));
}

static void write_tes3_fixture(const fs::path& path) {
    std::ofstream out(path, std::ios::binary);
    std::vector<std::uint8_t> hedr(300, 0);
    std::uint32_t version = 1;
    std::uint32_t file_type = 0;
    std::uint32_t record_count = 2;
    std::memcpy(hedr.data(), &version, 4);
    std::memcpy(hedr.data() + 4, &file_type, 4);
    std::memcpy(hedr.data() + 296, &record_count, 4);
    const std::string author = "Kagrenac";
    std::copy(author.begin(), author.end(), hedr.begin() + 8);
    const std::string desc = "binary regression";
    std::copy(desc.begin(), desc.end(), hedr.begin() + 40);

    out.write("TES3", 4);
    write_u32(out, 308); write_u32(out, 0); write_u32(out, 0);
    out.write("HEDR", 4); write_u32(out, 300);
    out.write(reinterpret_cast<const char*>(hedr.data()), 300);
    out.write("GMST", 4); write_u32(out, 12); write_u32(out, 0); write_u32(out, 0);
    out.write("NAME", 4); write_u32(out, 4); out.write("TEST", 4);

    std::vector<std::uint8_t> ligh;
    const auto append_u32 = [&](std::uint32_t v) {
        for (int shift = 0; shift < 32; shift += 8)
            ligh.push_back(static_cast<std::uint8_t>(v >> shift));
    };
    const auto append_subrecord = [&](const char* type, const std::vector<std::uint8_t>& bytes) {
        ligh.insert(ligh.end(), type, type + 4);
        append_u32(static_cast<std::uint32_t>(bytes.size()));
        ligh.insert(ligh.end(), bytes.begin(), bytes.end());
    };
    const auto text_bytes = [](const char* text) {
        const auto* begin = reinterpret_cast<const std::uint8_t*>(text);
        return std::vector<std::uint8_t>(begin, begin + std::strlen(text) + 1);
    };
    append_subrecord("NAME", text_bytes("fixture_light"));
    append_subrecord("MODL", text_bytes("lights\\fixture.nif"));
    append_subrecord("SNAM", text_bytes("FireCrackle"));
    std::vector<std::uint8_t> data(24, 0);
    const float radius = 256.0f;
    std::memcpy(data.data() + 12, &radius, sizeof(radius));
    data[16] = 255; data[17] = 180; data[18] = 90;
    append_subrecord("LHDT", data);
    out.write("LIGH", 4);
    write_u32(out, static_cast<std::uint32_t>(ligh.size()));
    write_u32(out, 0); write_u32(out, 0);
    out.write(reinterpret_cast<const char*>(ligh.data()), static_cast<std::streamsize>(ligh.size()));
}

int main() {
    const fs::path dir = fs::temp_directory_path() / "kagrenac-plugin-binary-test";
    fs::remove_all(dir);
    fs::create_directories(dir);
    const fs::path plugin = dir / "Fixture.esm";
    const fs::path binary = dir / "Fixture.km";
    write_tes3_fixture(plugin);

    keening::ESMReader reader;
    if (!reader.load(plugin.string())) return 1;
    if (reader.format() != keening::EsmFormat::TES3 || reader.game_id() != keening::GameId::Tes3)
        return 9;
    if (reader.get_records().size() != 2) return 2;
    keening::GameAwareReader detected_reader;
    if (!detected_reader.load(plugin.string()) || detected_reader.game_id() != keening::GameId::Tes3)
        return 10;
    keening::ESMReader incompatible_reader;
    if (incompatible_reader.load(plugin.string(), keening::GameId::Fnv)) return 11;
    const fs::path misleading_extension = dir / "Fixture.esp";
    fs::copy_file(plugin, misleading_extension, fs::copy_options::overwrite_existing);
    keening::ESMReader header_selected_reader;
    if (!header_selected_reader.load(misleading_extension.string()) ||
        header_selected_reader.format() != keening::EsmFormat::TES3) return 12;
    keening::tes3::WorldData world;
    keening::tes3::RecordParser record_parser;
    if (!record_parser.parse_all(reader, world) || world.lights.size() != 1
        || world.lights.front().editor_id != "fixture_light"
        || world.lights.front().sound_id != "FireCrackle") return 6;
    keening::tes3::WorldData json_roundtrip;
    if (!keening::RecordSerializer::world_from_json(
            keening::RecordSerializer::world_to_json(world), json_roundtrip)
        || json_roundtrip.lights.size() != 1
        || json_roundtrip.lights.front().sound_id != "FireCrackle") return 7;

    keening::PluginBinarySerializer serializer;
    if (!serializer.write(reader, binary.string())) return 3;
    if (!fs::is_regular_file(binary) || fs::file_size(binary) < 350) return 4;

    std::ifstream in(binary, std::ios::binary);
    char magic[4]{};
    in.read(magic, 4);
    if (std::string(magic, 4) != "KPLG") return 5;
    std::uint32_t container_version = 0;
    in.read(reinterpret_cast<char*>(&container_version), sizeof(container_version));
    if (container_version != keening::PluginBinarySerializer::VERSION) return 8;
    fs::remove_all(dir);
    std::cout << "PLUGIN_BINARY_PASS\n";
    return 0;
}
