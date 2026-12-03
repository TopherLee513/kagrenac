#include <wraithguard/core/tes3_content.hpp>

#include <filesystem>
#include <fstream>
#include <iostream>

namespace fs = std::filesystem;
using wraithguard::ContentIssue;

static void write_u32(std::ostream& out, std::uint32_t value) {
    for (int shift = 0; shift < 32; shift += 8)
        out.put(static_cast<char>(value >> shift));
}

static void write_string(std::ostream& out, std::string_view value) {
    write_u32(out, static_cast<std::uint32_t>(value.size()));
    out.write(value.data(), static_cast<std::streamsize>(value.size()));
}

static void write_source_texture(std::ostream& out, std::string_view path) {
    write_string(out, "NiSourceTexture");
    write_string(out, "");
    write_u32(out, UINT32_MAX);
    write_u32(out, UINT32_MAX);
    out.put(1); // External texture.
    write_string(out, path);
    write_u32(out, 0); // Pixel layout.
    write_u32(out, 0); // Mipmaps.
    write_u32(out, 0); // Alpha.
    out.put(1); // Static texture.
}

int main(int argc, char** argv) {
    if (argc != 2) return 1;
    const fs::path fixture = argv[1];
    fs::create_directories(fixture / "Meshes");
    {
        std::ofstream model(fixture / "Meshes" / "Example.NIF", std::ios::binary);
        model << "invalid test model bytes";
        if (!model) return 2;
    }

    {
        std::ofstream archive(fixture / "Broken.bsa", std::ios::binary);
        archive << "invalid archive";
        if (!archive) return 16;
    }
    fs::create_directories(fixture / "Textures");
    {
        std::ofstream nif(fixture / "Meshes" / "Dependencies.nif", std::ios::binary);
        nif << "NetImmerse File Format, Version 4.0.0.2\n";
        write_u32(nif, 0x04000002);
        write_u32(nif, 2);
        write_source_texture(nif, "Ground.tga");
        write_source_texture(nif, "Missing.tga");
        write_u32(nif, 0); // Texture-only fixture has no scene roots.
        std::ofstream texture(fixture / "Textures" / "Ground.DDS", std::ios::binary);
        texture.put(0); // Only the source association is tested.
        if (!nif || !texture) return 18;
    }
    sunder::AssetResolver assets;
    if (!assets.build(fixture, {"Base.esm", "Override.esp"})) return 3;

    if (assets.archive_errors().size() != 1 ||
        assets.archive_errors().front().find("Broken.bsa") == std::string::npos) return 17;

    keening::tes3::WorldData world;
    auto& base = world.statics.emplace_back();
    base.editor_id = "Example";
    base.model_path = "Old.nif";
    auto& override = world.statics.emplace_back();
    override.editor_id = "Example";
    override.model_path = "Example.NIF";
    auto& cell = world.cells.emplace_back();
    cell.editor_id = "Fixture";
    cell.is_interior = false;
    cell.grid_x = -1;
    auto& reference = cell.references.emplace_back();
    reference.object_id = "eXample_64";
    reference.position.x = -1;
    reference.rotation.z = 1;
    reference.scale = 3;
    reference.has_destination_grid = true;
    auto& light_record = world.lights.emplace_back();
    light_record.editor_id = "Example";
    light_record.sound_id = "ExampleLoop";
    auto& sound_record = world.sounds.emplace_back();
    sound_record.editor_id = "ExampleLoop";
    sound_record.sound_path = "test.wav";

    wraithguard::tes3::ModelIndex index;
    index.rebuild(world);
    if (index.model_path(reference.object_id) != "Example.NIF") return 4;
    if (wraithguard::tes3::find_light(world, reference.object_id) != &light_record) return 23;
    if (wraithguard::tes3::find_cell(world, "-1_0") != &cell) return 5;
    if (wraithguard::tes3::find_cell(world, "FIXTURE") != &cell) return 6;
    if (!wraithguard::tes3::has_transition(reference)) return 7;
    const auto resolved_cell = wraithguard::tes3::resolve_cell_content(world, index, cell);
    if (resolved_cell.cell != &cell || resolved_cell.references.size() != 1
        || resolved_cell.references.front().reference != &reference
        || resolved_cell.references.front().model_path != "Example.NIF"
        || resolved_cell.references.front().object_placement.scale != 1.0f
        || resolved_cell.references.front().object_placement.position.x != -1.0f
        || resolved_cell.references.front().light != &light_record
        || resolved_cell.references.front().sound != &sound_record
        || !resolved_cell.references.front().has_transition) return 22;
    auto transform = wraithguard::tes3::placement(reference);
    if (transform.scale != 1 || transform.position.x != -1 || transform.rotation.z != 1) return 8;
    reference.has_scale = true;
    if (wraithguard::tes3::placement(reference).scale != 3) return 9;
    if (wraithguard::tes3::exterior_grid(reference.position) != std::pair{-1, 0}) return 10;

    const auto model = index.prepare(assets, reference);
    if (!model.source.found() || model.source.asset_path != "meshes/example.nif"
        || model.source.source()->kind != sunder::AssetSource::Kind::Loose
        || model.source.source()->path.filename() != "Example.NIF") return 11;
    if (model.decoded || model.diagnostics.size() != 1
        || model.diagnostics[0].issue != ContentIssue::DecodeFailed) return 12;

    reference.object_id = "absent";
    const auto absent = index.prepare(assets, reference);
    if (absent.source.found() || absent.diagnostics.size() != 1
        || absent.diagnostics[0].issue != ContentIssue::MissingRecord) return 13;
    const auto missing = wraithguard::prepare_model(assets, "missing.nif");
    if (missing.source.found() || missing.diagnostics.size() != 1
        || missing.diagnostics[0].issue != ContentIssue::MissingAsset) return 14;

    const auto keys = wraithguard::asset_lookup_keys(".\\Textures\\Ground.TGA");
    if (keys != std::vector<std::string>{"textures/ground.tga", "textures/ground.dds"}) return 15;
    const auto dependencies = wraithguard::prepare_model(assets, "Dependencies.nif");
    if (!dependencies.decoded || dependencies.textures.size() != 2) {
        std::cerr << "Decoded " << dependencies.textures.size() << " texture dependencies\n";
        for (const auto& diagnostic : dependencies.diagnostics)
            std::cerr << diagnostic.subject << ": " << diagnostic.message << '\n';
        return 19;
    }
    if (!dependencies.textures.front().found()
        || dependencies.textures.front().asset_path != "textures/ground.dds"
        || dependencies.textures.back().found()) return 20;
    if (dependencies.diagnostics.size() != 1 || dependencies.diagnostics.front().subject != "missing.tga"
        || dependencies.diagnostics.front().issue != ContentIssue::MissingAsset) return 21;

    reference.object_id = "Example_64";
    override.model_path.clear();
    index.rebuild(world);
    if (!index.model_path(reference.object_id).empty()) return 24;
    override.model_path = "Example.NIF";
    index.rebuild(world);

    fs::remove(fixture / "Meshes" / "Dependencies.nif");
    fs::remove(fixture / "Textures" / "Ground.DDS");
    fs::remove(fixture / "Meshes" / "Example.NIF");
    fs::remove(fixture / "Broken.bsa");
    return 0;
}
