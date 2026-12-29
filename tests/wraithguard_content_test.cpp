#include <wraithguard/core/tes3_content.hpp>
#include <keening/core/esm_writer.hpp>
#include <keening/tes3/record_parser.hpp>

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

static keening::SubRecord words(const std::string& type, std::initializer_list<uint32_t> values) {
    keening::SubRecord sub;
    sub.type = type;
    for (uint32_t value : values) {
        for (int shift = 0; shift < 32; shift += 8)
            sub.data.push_back(static_cast<uint8_t>(value >> shift));
    }
    return sub;
}

static keening::SubRecord name(const std::string& type, std::string_view value) {
    keening::SubRecord sub;
    sub.type = type;
    sub.data.assign(value.begin(), value.end());
    sub.data.push_back(0);
    return sub;
}

static bool check_cell_layers(const fs::path& fixture) {
    keening::ESMRecord header;
    header.type = "TES3";
    header.subrecords.push_back(words("HEDR", {0x3fa66666}));
    header.subrecords.front().data.resize(300);

    keening::ESMRecord base;
    base.type = "CELL";
    base.subrecords = {
        name("NAME", "Test Room"), words("DATA", {1, 0, 0}),
        words("INTV", {42}), words("AMBI", {0x332211, 0, 0, 0}),
        words("FRMR", {1}), name("NAME", "original"), words("INTV", {9}),
        words("FRMR", {2}), name("NAME", "retained"), words("NAM9", {3}),
        words("NAM0", {1}), words("FRMR", {3}), name("NAME", "deleted"),
    };
    keening::ESMRecord light;
    light.type = "LIGH";
    light.subrecords = {name("NAME", "lamp"), words("LHDT", {0, 5, 30, 256, 0x332211, 0})};

    keening::ESMRecord outside;
    outside.type = "CELL";
    outside.subrecords = {
        name("NAME", "Test District"), words("DATA", {0, 0, 0}),
        words("FRMR", {4}), name("NAME", "moved"),
    };

    std::string error;
    const auto master = fixture / "Cells.esm";
    if (!keening::ESMWriter::write_tes3(master.string(), header, {base, light, outside}, error)) return false;
    header.subrecords.push_back(name("MAST", "CELLS.ESM"));
    header.subrecords.push_back(words("DATA", {0, 0}));

    keening::ESMRecord layer;
    layer.type = "CELL";
    layer.subrecords = {
        name("NAME", "test room"), words("DATA", {1, 0, 0}),
        words("FRMR", {0x01000001}), name("NAME", "overridden"),
        words("FRMR", {0x01000003}), words("DELE", {0}),
        words("FRMR", {1}), name("NAME", "new"),
    };
    keening::ESMRecord move;
    move.type = "CELL";
    move.subrecords = {
        name("NAME", "Test District"), words("DATA", {0, 0, 0}),
        words("MVRF", {0x01000004}), words("CNDT", {1, 0}),
        words("FRMR", {0x01000004}), name("NAME", "moved"),
    };
    keening::ESMRecord destination;
    destination.type = "CELL";
    destination.subrecords = {name("NAME", "Test District"), words("DATA", {0, 1, 0})};
    const auto plugin = fixture / "Cells.esp";
    if (!keening::ESMWriter::write_tes3(plugin.string(), header, {layer, move, destination}, error))
        return false;

    keening::tes3::WorldData result;
    keening::tes3::RecordParser parser;
    keening::ESMReader reader;
    if (!reader.load(master.string()) || !parser.parse_all(reader, result)
        || !reader.load(plugin.string()) || !parser.parse_layer(reader, result)) return false;
    const auto* cell = wraithguard::tes3::find_cell(result, "TEST ROOM");
    if (!cell || cell->references.size() != 3 || !cell->has_ambient
        || cell->ambient_color != 0x332211 || !cell->has_water_height
        || cell->water_height != 42 || cell->nam9 != 0) return false;
    const auto* source = wraithguard::tes3::find_cell(result, "0_0");
    const auto* target = wraithguard::tes3::find_cell(result, "1_0");
    if (!source || !source->references.empty() || !target || target->references.size() != 1
        || target->references.front().object_id != "moved"
        || wraithguard::tes3::has_transition(target->references.front())) return false;
    return cell->references[0].object_id == "overridden" && cell->references[0].master_index == 1
        && cell->references[1].object_id == "retained" && cell->references[1].nam9 == 3
        && cell->references[2].object_id == "new" && cell->references[2].master_index == 0
        && result.lights.size() == 1 && result.lights[0].radius == 256
        && result.lights[0].time == 30 && result.lights[0].value == 5;
}

int main(int argc, char** argv) {
    if (argc != 2) return 1;
    const fs::path fixture = argv[1];
    fs::create_directories(fixture / "Meshes");
    if (!check_cell_layers(fixture)) {
        std::cerr << "Layered CELL references or TES3 lighting fields did not match the fixture\n";
        return 24;
    }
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
    sound_record.min_distance = 17;
    sound_record.max_distance = 222;
    sound_record.volume = 0.5f;

    wraithguard::tes3::ModelIndex index;
    index.rebuild(world);
    if (index.model_path(reference.object_id) != "Example.NIF") return 4;
    if (wraithguard::tes3::find_light(world, reference.object_id) != &light_record) return 23;
    if (wraithguard::tes3::find_cell(world, "-1_0") != &cell) return 5;
    if (wraithguard::tes3::find_cell(world, "FIXTURE") != &cell) return 6;
    if (!index.indexes_records() || index.find_cell("-1_0") != &cell || index.find_cell("FIXTURE") != &cell)
        return 25;
    if (index.find_light(reference.object_id) != &light_record || index.find_sound("exampleloop") != &sound_record)
        return 26;
    if (!wraithguard::tes3::has_transition(reference)) return 7;
    const auto resolved_cell = wraithguard::tes3::resolve_cell_content(world, index, cell);
    if (resolved_cell.cell_editor_id != cell.editor_id || resolved_cell.is_interior != cell.is_interior
        || resolved_cell.grid_x != cell.grid_x || resolved_cell.grid_y != cell.grid_y
        || resolved_cell.references.size() != 1
        || resolved_cell.references.front().reference.object_id != reference.object_id
        || resolved_cell.references.front().model_path != "Example.NIF"
        || resolved_cell.references.front().object_placement.scale != 1.0f
        || resolved_cell.references.front().object_placement.translation.x != -1.0f
        || !resolved_cell.references.front().light
        || resolved_cell.references.front().light->editor_id != light_record.editor_id
        || !resolved_cell.references.front().sound
        || resolved_cell.references.front().sound->asset_path != sound_record.sound_path
        || resolved_cell.references.front().sound->trigger != wraithguard::tes3::SoundTrigger::Light
        || resolved_cell.references.front().sound->min_distance != 17
        || resolved_cell.references.front().sound->max_distance != 222
        || resolved_cell.references.front().sound->volume != 0.5f
        || !resolved_cell.references.front().has_transition) return 22;
    auto other_world = world;
    other_world.statics.back().model_path = "Other.nif";
    const auto other_cell = wraithguard::tes3::resolve_cell_content(
        other_world, index, other_world.cells.front());
    if (other_cell.references.size() != 1 ||
        other_cell.references.front().model_path != "Other.nif" ||
        !other_cell.references.front().light ||
        other_cell.references.front().light->editor_id != other_world.lights.front().editor_id ||
        !other_cell.references.front().sound ||
        other_cell.references.front().sound->asset_path != other_world.sounds.front().sound_path) return 27;
    auto changing_world = world;
    wraithguard::tes3::ModelIndex changing_index;
    changing_index.rebuild(changing_world);
    auto stable_cell = wraithguard::tes3::resolve_cell_content(
        changing_world, changing_index, changing_world.cells.front());
    changing_world.cells.front().editor_id = "replaced cell";
    changing_world.cells.front().references.front().object_id = "replaced object";
    changing_world.lights.front().sound_id = "replaced sound";
    changing_world.sounds.front().sound_path = "replaced.wav";
    if (stable_cell.cell_editor_id != "Fixture" || stable_cell.references.size() != 1
        || stable_cell.references.front().reference.object_id != "eXample_64"
        || !stable_cell.references.front().sound
        || stable_cell.references.front().sound->asset_path != "test.wav") {
        std::cerr << "Owned cell snapshot changed with its source world\n";
        return 28;
    }
    if (wraithguard::tes3::marker_model_path(keening::tes3::EditorMarkerPurpose::Door)
            != "meshes\\marker_arrow.nif"
        || !wraithguard::tes3::marker_model_path(keening::tes3::EditorMarkerPurpose::Sound).empty()) return 29;
    keening::tes3::WorldData marker_world;
    auto& custom_door_marker = marker_world.statics.emplace_back();
    custom_door_marker.editor_id = "DoorMarker";
    custom_door_marker.model_path = "Meshes\\CustomDoorMarker.nif";
    auto& marker_cell = marker_world.cells.emplace_back();
    marker_cell.editor_id = "Markers";
    for (const auto* id : {"DoorMarker", "XMarker", "COCMarker", "SoundMarker"}) {
        auto& marker_reference = marker_cell.references.emplace_back();
        marker_reference.object_id = id;
    }
    wraithguard::tes3::ModelIndex marker_index;
    marker_index.rebuild(marker_world);
    const auto marker_content = wraithguard::tes3::resolve_cell_content(
        marker_world, marker_index, marker_cell);
    if (marker_content.references.size() != 4
        || marker_content.references[0].model_path != "Meshes\\CustomDoorMarker.nif"
        || marker_content.references[1].model_path != "meshes\\editormarker.nif"
        || marker_content.references[2].model_path != "meshes\\editormarker.nif"
        || !marker_content.references[3].model_path.empty()
        || marker_content.references[0].marker_purpose != keening::tes3::EditorMarkerPurpose::Door
        || marker_content.references[3].marker_purpose != keening::tes3::EditorMarkerPurpose::Sound) return 30;
    auto direct_sound_world = world;
    direct_sound_world.cells.front().references.front().sound_id = "ExampleLoop";
    wraithguard::tes3::ModelIndex direct_sound_index;
    direct_sound_index.rebuild(direct_sound_world);
    const auto direct_sound_cell = wraithguard::tes3::resolve_cell_content(
        direct_sound_world, direct_sound_index, direct_sound_world.cells.front());
    if (!direct_sound_cell.references.front().sound
        || direct_sound_cell.references.front().sound->trigger != wraithguard::tes3::SoundTrigger::Reference)
        return 31;
    auto activator_sound_world = world;
    auto& activator = activator_sound_world.activators.emplace_back();
    activator.editor_id = "SoundActivator";
    activator.sound_id = "ExampleLoop";
    activator_sound_world.cells.front().references.front().object_id = "SoundActivator";
    activator_sound_world.lights.clear();
    wraithguard::tes3::ModelIndex activator_sound_index;
    activator_sound_index.rebuild(activator_sound_world);
    const auto activator_sound_cell = wraithguard::tes3::resolve_cell_content(
        activator_sound_world, activator_sound_index, activator_sound_world.cells.front());
    if (!activator_sound_cell.references.front().sound
        || activator_sound_cell.references.front().sound->trigger != wraithguard::tes3::SoundTrigger::Activator)
        return 32;
    auto transform = wraithguard::tes3::placement(reference);
    if (transform.scale != 1 || transform.translation.x != -1 || transform.rotation.z != 1) return 8;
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
