/**
 * @file tests/plugin_binary_test.cpp
 * @brief Regression test for complete ESM/ESP binary export.
 */
#include <keening/esm_reader.hpp>
#include <keening/plugin_binary.hpp>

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
    std::uint32_t record_count = 1;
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
    if (reader.get_records().size() != 1) return 2;

    keening::PluginBinarySerializer serializer;
    if (!serializer.write(reader, binary.string())) return 3;
    if (!fs::is_regular_file(binary) || fs::file_size(binary) < 350) return 4;

    std::ifstream in(binary, std::ios::binary);
    char magic[4]{};
    in.read(magic, 4);
    if (std::string(magic, 4) != "KPLG") return 5;
    fs::remove_all(dir);
    std::cout << "PLUGIN_BINARY_PASS\n";
    return 0;
}
