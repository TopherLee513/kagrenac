#include <wraithguard/pipeline.hpp>

#include <cassert>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

static void u32(std::ofstream& out, std::uint32_t v) { out.write(reinterpret_cast<const char*>(&v), 4); }

static void make_tes3(const fs::path& path) {
    std::vector<std::uint8_t> hedr(300, 0);
    float version = 1.2f;
    std::uint32_t type = 0;
    std::memcpy(hedr.data(), &version, 4);
    std::memcpy(hedr.data() + 4, &type, 4);
    std::ofstream out(path, std::ios::binary);
    out.write("TES3", 4); u32(out, 308); u32(out, 0); u32(out, 0);
    out.write("HEDR", 4); u32(out, 300);
    out.write(reinterpret_cast<const char*>(hedr.data()), 300);
}

static wraithguard::ConversionContext context(const fs::path& data, const fs::path& project,
                                               wraithguard::BuildMode mode) {
    wraithguard::ConversionContext c;
    c.data_files_root = data.string();
    c.godot_project_root = project.string();
    c.export_root = (project / "export").string();
    c.identity.game_id = "tes3";
    c.identity.plugin_name = "Smoke.esm";
    c.identity.plugin_path = (data / "Smoke.esm").string();
    c.build_mode = mode;
    return c;
}

int main() {
    const fs::path root = fs::temp_directory_path() / "kagrenac-godot-build-modes";
    fs::remove_all(root);
    fs::create_directories(root / "Data Files");
    make_tes3(root / "Data Files" / "Smoke.esm");

    // Streamed mode must not parse or create any converted data products.
    {
        const fs::path project = root / "stream";
        wraithguard::Pipeline p;
        p.set_context(context(root / "Data Files", project, wraithguard::BuildMode::GodotStream));
        assert(p.run());
        assert(fs::is_regular_file(project / "project.godot"));
        assert(fs::is_regular_file(project / "addons/godowind/godowind.gdextension"));
        assert(fs::is_directory(project / "addons/godowind/bin"));
        assert(!fs::exists(project / "tes3"));
        assert(!fs::exists(project / "textures"));
        assert(!fs::exists(project / "meshes"));
        assert(!fs::exists(project / "audio"));
        assert(!fs::exists(project / "video"));
        assert(!fs::exists(project / "scenes/world.tscn"));
    }

    // Baked mode gets the canonical plugin binary and aggregate resources, but
    // never a .tres named after each individual record.
    {
        const fs::path project = root / "baked";
        wraithguard::Pipeline p;
        p.set_context(context(root / "Data Files", project, wraithguard::BuildMode::GodotProject));
        assert(p.run());
        const fs::path plugin_root = project / "tes3/data_files/Smoke.esm";
        assert(fs::is_regular_file(plugin_root / "Smoke.km"));
        assert(fs::is_regular_file(project / "addons/godowind/godowind.gdextension"));
        assert(fs::is_regular_file(project / "addons/godowind/bin/libgodowind.so") ||
               fs::is_regular_file(project / "addons/godowind/bin/libgodowind.android.arm64.so"));
        assert(fs::is_directory(plugin_root / "resources"));
        assert(fs::is_regular_file(plugin_root / "Smoke.esm.header.json"));
        assert(!fs::exists(plugin_root / "records"));
        assert(!fs::exists(plugin_root / "terrain/combined"));
        assert(!fs::exists(plugin_root / "terrain/atlas"));
        assert(!fs::exists(plugin_root / "terrain/heightmaps"));
    }

    fs::remove_all(root);
    return 0;
}
