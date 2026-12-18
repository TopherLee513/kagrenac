#include <wraithguard/pipeline.hpp>
#include <wraithguard/tes3_transform.hpp>
#include <wraithguard/export_layout.hpp>
#include <wraithguard/world_scale.hpp>

#include <cassert>
#include <numbers>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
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
    hedr[296] = 1; // Record count.
    std::ofstream out(path, std::ios::binary);
    out.write("TES3", 4); u32(out, 308); u32(out, 0); u32(out, 0);
    out.write("HEDR", 4); u32(out, 300);
    out.write(reinterpret_cast<const char*>(hedr.data()), 300);
    out.write("STAT", 4); u32(out, 16); u32(out, 0); u32(out, 0);
    out.write("NAME", 4); u32(out, 8); out.write("Fixture", 8);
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
    const auto point = wraithguard::tes3_point_to_godot(keening::tes3::Vector3{1.0f, 2.0f, 3.0f});
    assert(point.is_equal_approx(godot::Vector3(1.0f, 3.0f, -2.0f) * wraithguard::tes3_to_godot));
    const auto basis = wraithguard::tes3_rotation_to_godot(
        keening::tes3::Vector3{0.0f, 0.0f, std::numbers::pi_v<float> / 2});
    const auto rotated = basis.xform(godot::Vector3(1.0f, 0.0f, 0.0f));
    assert((rotated - godot::Vector3(0.0f, 0.0f, 1.0f)).length() < 0.0001f);

    const fs::path root = fs::temp_directory_path() / "kagrenac-godot-build-modes";
    fs::remove_all(root);
    fs::create_directories(root / "Data Files");
    make_tes3(root / "Data Files" / "Smoke.esm");

    wraithguard::ConversionContext engine_data;
    engine_data.build_mode = wraithguard::BuildMode::EngineData;
    engine_data.export_root = (root / "chosen-data-files").string();
    engine_data.identity.game_id = "tes3";
    engine_data.identity.plugin_name = "Smoke.esm";
    assert(wraithguard::ExportLayout::data_files_root(engine_data) ==
        (root / "chosen-data-files" / "tes3").string());
    assert(wraithguard::ExportLayout::plugin_root(engine_data) ==
        (root / "chosen-data-files" / "tes3" / "Smoke.esm").string());

    // Streamed mode must not parse or create any converted data products.
    {
        const fs::path project = root / "stream";
        wraithguard::Pipeline p;
        p.set_context(context(root / "Data Files", project, wraithguard::BuildMode::GodotStream));
        if (!p.run()) {
            std::cerr << p.error() << '\n';
            return 1;
        }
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

    // Baked and hybrid projects emit canonical plugin binaries and aggregate resources.
    for (auto mode : {wraithguard::BuildMode::GodotProject, wraithguard::BuildMode::GodotHybrid}) {
        const fs::path project = root / (mode == wraithguard::BuildMode::GodotProject ? "baked" : "hybrid");
        wraithguard::Pipeline p;
        p.set_context(context(root / "Data Files", project, mode));
        if (!p.run()) {
            std::cerr << p.error() << '\n';
            return 1;
        }
        const fs::path plugin_root = project / "data_files/tes3/Smoke.esm";
        assert(fs::is_regular_file(plugin_root / "Smoke.km"));
        assert(fs::is_regular_file(project / "addons/godowind/godowind.gdextension"));
        assert(fs::is_regular_file(project / "addons/godowind/bin/libgodowind.so") ||
               fs::is_regular_file(project / "addons/godowind/bin/libgodowind.android.arm64.so"));
        assert(fs::is_regular_file(plugin_root / "resources" / "STAT.tres"));
        assert(fs::is_regular_file(plugin_root / "Smoke.esm.header.json"));
        assert(fs::is_regular_file(project / "project.godot"));
        {
            std::ifstream project_config(project / "project.godot");
            const std::string config((std::istreambuf_iterator<char>(project_config)), {});
            assert(config.find("res://data_files/tes3/Smoke.esm/scenes/world.tscn") != std::string::npos);
        }
        assert(!fs::exists(plugin_root / "records"));
        assert(!fs::exists(plugin_root / "terrain/combined"));
        assert(!fs::exists(plugin_root / "terrain/atlas"));
        assert(!fs::exists(plugin_root / "terrain/heightmaps"));
    }

    fs::remove_all(root);
    return 0;
}
