#include <wraithguard/pipeline.hpp>

#include <cassert>
#include <cstdint>
#include <filesystem>
#include <cstring>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

static void write_u32(std::ofstream& out, std::uint32_t v) {
    out.write(reinterpret_cast<const char*>(&v), sizeof(v));
}

static void write_tag(std::ofstream& out, const char* tag) {
    out.write(tag, 4);
}

static void make_minimal_tes3(const fs::path& path) {
    std::vector<std::uint8_t> hedr(300, 0);
    const float version = 1.2f;
    const std::uint32_t file_type = 1;
    std::memcpy(hedr.data(), &version, sizeof(version));
    std::memcpy(hedr.data() + 4, &file_type, sizeof(file_type));

    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    assert(out);
    write_tag(out, "TES3");
    write_u32(out, 308);
    write_u32(out, 0);
    write_u32(out, 0);
    write_tag(out, "HEDR");
    write_u32(out, 300);
    out.write(reinterpret_cast<const char*>(hedr.data()), static_cast<std::streamsize>(hedr.size()));
}

int main() {
    const fs::path root = fs::temp_directory_path() / "kagrenac_wraithguard_cli_smoke";
    fs::remove_all(root);
    fs::create_directories(root / "Data Files");
    fs::create_directories(root / "export");
    const fs::path plugin = root / "Data Files" / "Smoke.esm";
    make_minimal_tes3(plugin);

    wraithguard::Pipeline pipeline;
    wraithguard::ConversionContext context;
    context.data_files_root = (root / "Data Files").string();
    context.export_root = (root / "export").string();
    context.identity.game_id = "tes3";
    context.identity.plugin_name = "Smoke.esm";
    // Match the TUI: the selected plugin is normally just a filename.
    context.identity.plugin_path = "Smoke.esm";
    pipeline.set_context(context);

    if (!pipeline.run({wraithguard::Stage::Parse, wraithguard::Stage::Tres})) {
        std::cerr << pipeline.error() << '\n';
        return 1;
    }
    assert(fs::exists(root / "export" / "tes3" / "data_files" / "Smoke.esm" / "_world_summary.json"));

    fs::remove_all(root);
    return 0;
}
