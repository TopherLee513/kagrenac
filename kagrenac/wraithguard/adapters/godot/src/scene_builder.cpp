#include <wraithguard/core/tes3_content.hpp>
#include <wraithguard/tes3_transform.hpp>
/**
 * @file wraithguard/src/scene_builder.cpp
 * @brief scene builder.
 */

// wraithguard/src/scene_builder.cpp
// Builds CELL content by streaming NIF bytes from BSA via Sunder (no full extract required).

#include "wraithguard/scene_builder.hpp"
#include "wraithguard/export_layout.hpp"

#include <sunder/stream.hpp>
#include <sunder/bsa_reader.hpp>
#include <wraithguard/world_scale.hpp>

#include <filesystem>
#include <cctype>
#include <fstream>
#include <algorithm>
#include <mutex>
#include <unordered_map>
#include <sstream>

namespace fs = std::filesystem;

namespace wraithguard {

struct SceneBuilder::Impl {
    ConversionContext ctx;
    std::string last_error;
    std::unique_ptr<sunder::BsaArchive> archive;
    std::mutex archive_mutex;  // Thread safety for archive access

    Impl(const ConversionContext& c) : ctx(c) {}

    bool cell_wanted(const keening::tes3::CellRecord& cell) const {
        const auto& f = ctx.filter;
        if (f.interiors_only && cell.is_exterior()) return false;
        if (f.exteriors_only && !cell.is_exterior()) return false;
        if (f.cell_names.empty()) return true;
        for (const auto& n : f.cell_names) {
            // Use editor_id instead of name
            if (n == cell.editor_id) return true;
        }
        return false;
    }

    /** Open BSA for streaming mesh bytes. */
    bool ensure_bsa(const sunder::BSAInfo* info) {
        std::lock_guard<std::mutex> lock(archive_mutex);
        
        if (archive && archive->is_open()) return true;
        std::string path;
        if (info && !info->path.empty()) path = info->path;
        else if (!ctx.bsa_path.empty()) path = ctx.bsa_path;
        else {
            fs::path p = ctx.identity.plugin_path;
            path = (p.parent_path() / (p.stem().string() + ".bsa")).string();
            if (!fs::exists(path))
                path = (p.parent_path() / "Morrowind.bsa").string();
        }
        if (!fs::exists(path)) {
            last_error = "BSA not found for cell mesh streaming: " + path;
            return false;
        }
        archive = sunder::stream_bsa(path);
        if (!archive || !archive->open(path)) {
            last_error = "Failed to open BSA stream: " + path;
            return false;
        }
        return true;
    }

    /**
     * Resolve a MODL path to bytes via Sunder stream (BSA entry or loose file).
     * Does not require prior full BSA extraction.
     */
    bool stream_mesh_bytes(const std::string& modl, std::vector<uint8_t>& out) {
        std::lock_guard<std::mutex> lock(archive_mutex);
        
        // Normalize separators for BSA internal paths
        std::string key = modl;
        for (char& c : key) if (c == '/') c = '\\';

        if (archive && archive->is_open()) {
            auto stream = archive->open_entry(key);
            if (!stream) {
                // try meshes\ prefix
                stream = archive->open_entry("meshes\\" + key);
            }
            if (stream && stream->good()) {
                out = stream->read_all();
                if (!out.empty()) {
                    return true;
                }
            }
            last_error = "Failed to stream mesh from BSA: " + modl;
            return false;
        }

        // Loose file under Data Files
        fs::path loose = fs::path(ctx.data_files_root) / modl;
        if (!fs::exists(loose))
            loose = fs::path(ctx.data_files_root) / "Meshes" / fs::path(modl).filename();
        if (fs::exists(loose)) {
            std::ifstream in(loose, std::ios::binary);
            if (in) {
                out.assign(std::istreambuf_iterator<char>(in), {});
                if (!out.empty()) {
                    return true;
                }
            }
            last_error = "Failed to read loose mesh: " + modl;
            return false;
        }
        
        last_error = "Mesh not found: " + modl;
        return false;
    }
};

static fs::path find_generated_mesh(const ConversionContext& ctx, const std::string& model_path) {
    std::string normalized = model_path;
    for (char& c : normalized) { if (c == '\\') c = '/'; c = static_cast<char>(std::tolower(static_cast<unsigned char>(c))); }
    if (normalized.rfind("meshes/", 0) == 0) normalized.erase(0, 7);
    fs::path base = ExportLayout::data_files_root(ctx);
    std::error_code ec;
    fs::path direct = base / "meshes" / normalized;
    direct.replace_extension(".gltf");
    if (fs::is_regular_file(direct, ec)) return direct;
    for (fs::directory_iterator it(base, ec), end; it != end && !ec; it.increment(ec)) {
        if (!it->is_directory(ec)) continue;
        fs::path candidate = it->path() / "meshes" / normalized;
        candidate.replace_extension(".gltf");
        if (fs::is_regular_file(candidate, ec)) return candidate;
    }
    return {};
}

static std::string tscn_string(const std::string& value) {
    std::string quoted = "\"";
    for (char c : value) {
        if (c == '\\' || c == '"') quoted.push_back('\\');
        if (c == '\n') { quoted += "\\n"; continue; }
        if (c == '\r') { quoted += "\\r"; continue; }
        quoted.push_back(c);
    }
    quoted.push_back('"');
    return quoted;
}

static std::string fold_ascii(std::string value) {
    for (char& c : value)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + ('a' - 'A'));
    return value;
}

static void write_cell_metadata(std::ostream& scene, const keening::tes3::CellRecord& cell,
                                const keening::tes3::WorldData& world) {
    scene << "metadata/kagrenac_cell = " << tscn_string(cell.is_interior ? cell.editor_id : cell.grid_key()) << '\n'
          << "metadata/kagrenac_interior = " << (cell.is_interior ? "true" : "false") << '\n'
          << "metadata/kagrenac_grid_x = " << cell.grid_x << '\n'
          << "metadata/kagrenac_grid_y = " << cell.grid_y << '\n'
          << "metadata/tes3_region = " << tscn_string(cell.region) << '\n'
          << "metadata/tes3_cell_flags = " << cell.flags << '\n'
          << "metadata/tes3_illegal_to_sleep = " << (cell.illegal_to_sleep ? "true" : "false") << '\n'
          << "metadata/tes3_behave_like_exterior = " << (cell.behave_like_exterior ? "true" : "false") << '\n'
          << "metadata/tes3_reference_count = " << cell.reference_count << '\n'
          << "metadata/tes3_has_reference_count = " << (cell.has_reference_count ? "true" : "false") << '\n'
          << "metadata/tes3_nam9 = " << cell.nam9 << '\n'
          << "metadata/tes3_map_color = " << cell.map_color << '\n'
          << "metadata/tes3_has_map_color = " << (cell.has_map_color ? "true" : "false") << '\n'
          << "metadata/tes3_has_water = " << (cell.has_water || cell.has_water_height ? "true" : "false") << '\n'
          << "metadata/tes3_cell_water_flag = " << (cell.has_water ? "true" : "false") << '\n'
          << "metadata/tes3_water_height = " << cell.water_height << '\n'
          << "metadata/tes3_has_water_height = " << (cell.has_water_height ? "true" : "false") << '\n'
          << "metadata/tes3_ambient_color = " << cell.ambient_color << '\n'
          << "metadata/tes3_sunlight_color = " << cell.sunlight_color << '\n'
          << "metadata/tes3_fog_color = " << cell.fog_color << '\n'
          << "metadata/tes3_fog_density = " << cell.fog_density << '\n'
          << "metadata/tes3_has_ambient = " << (cell.has_ambient ? "true" : "false") << '\n';
    scene << "metadata/tes3_dialogue_ids = PackedStringArray(";
    for (std::size_t i = 0; i < cell.dialogue_list.size(); ++i) {
        if (i) scene << ", ";
        scene << tscn_string(cell.dialogue_list[i]);
    }
    scene << ")\n";
    for (const auto& region : world.regions) {
        if (fold_ascii(region.editor_id) != fold_ascii(cell.region)) continue;
        scene << "metadata/tes3_region_name = " << tscn_string(region.display_name) << '\n'
              << "metadata/tes3_region_temperature = " << region.climate_temperature << '\n'
              << "metadata/tes3_region_humidity = " << region.climate_humidity << '\n'
              << "metadata/tes3_region_cloudiness = " << region.climate_cloudiness << '\n'
              << "metadata/tes3_weather_chances = PackedByteArray(";
        for (std::size_t i = 0; i < region.weather_chances.size(); ++i) {
            if (i) scene << ", ";
            scene << static_cast<unsigned>(region.weather_chances[i]);
        }
        scene << ")\nmetadata/tes3_region_sounds = PackedStringArray(";
        for (std::size_t i = 0; i < region.sounds.size(); ++i) {
            if (i) scene << ", ";
            scene << tscn_string(region.sounds[i]);
        }
        scene << ")\nmetadata/tes3_region_sound_chances = PackedByteArray(";
        for (std::size_t i = 0; i < region.sound_chances.size(); ++i) {
            if (i) scene << ", ";
            scene << static_cast<unsigned>(region.sound_chances[i]);
        }
        scene << ")\nmetadata/tes3_weather_ids = PackedStringArray(";
        for (std::size_t i = 0; i < region.weather_list.size(); ++i) {
            if (i) scene << ", ";
            scene << tscn_string(region.weather_list[i]);
        }
        scene << ")\n";
        break;
    }
}

static void write_reference_metadata(std::ostream& scene, const keening::tes3::CellReference& ref,
                                     const std::string& model_path) {
    const auto destination = tes3_point_to_godot(ref.destination_position);
    const auto destination_rotation = tes3_rotation_to_godot(ref.destination_rotation).get_euler();
    scene << "metadata/object_id = " << tscn_string(ref.object_id) << '\n'
          << "metadata/tes3_reference_index = " << ref.refr_index << '\n'
          << "metadata/tes3_refr_index = " << ref.refr_index << '\n'
          << "metadata/tes3_master_index = " << static_cast<unsigned>(ref.master_index) << '\n'
          << "metadata/tes3_ref_flags = " << ref.flags << '\n'
          << "metadata/tes3_blocked = " << (ref.blocked ? "true" : "false") << '\n'
          << "metadata/tes3_owner = " << tscn_string(ref.owner) << '\n'
          << "metadata/tes3_owner_rank = " << ref.owner_rank << '\n'
          << "metadata/tes3_script_id = " << tscn_string(ref.script_id) << '\n'
          << "metadata/tes3_sound_id = " << tscn_string(ref.sound_id) << '\n'
          << "metadata/tes3_destination_cell = " << tscn_string(ref.destination_cell) << '\n'
          << "metadata/tes3_destination_position = Vector3(" << destination.x << ", "
          << destination.y << ", " << destination.z << ")\n"
          << "metadata/tes3_destination_rotation = Vector3(" << destination_rotation.x << ", "
          << destination_rotation.y << ", " << destination_rotation.z << ")\n"
          << "metadata/tes3_has_destination = " << (ref.has_destination ? "true" : "false") << '\n'
          << "metadata/tes3_inventory_count = " << ref.inventory.size() << '\n'
          << "metadata/tes3_nam9 = " << ref.nam9 << '\n'
          << "metadata/tes3_uses_remaining = " << ref.uses_remaining << '\n'
          << "metadata/tes3_has_uses_remaining = " << (ref.has_uses_remaining ? "true" : "false") << '\n'
          << "metadata/tes3_lock_level = " << ref.lock_level << '\n'
          << "metadata/tes3_lock_id = " << tscn_string(ref.lock_id) << '\n'
          << "metadata/tes3_key_id = " << tscn_string(ref.key_id) << '\n'
          << "metadata/tes3_trap_id = " << tscn_string(ref.trap_id) << '\n'
          << "metadata/tes3_owner_faction = " << tscn_string(ref.owner_faction) << '\n'
          << "metadata/tes3_owner_disposition = " << ref.owner_disposition << '\n'
          << "metadata/modl = " << tscn_string(model_path) << '\n';
}

SceneBuilder::SceneBuilder(const ConversionContext& ctx)
    : m_impl(std::make_unique<Impl>(ctx)) {}

SceneBuilder::~SceneBuilder() = default;

const std::string& SceneBuilder::error() const {
    return m_impl->last_error;
}

bool SceneBuilder::build(const keening::tes3::WorldData& world,
                         const sunder::BSAInfo* bsa) {
    // Do not lock archive_mutex here: ensure_bsa() / stream_mesh_bytes()
    // already take it (non-recursive). Holding it across those calls deadlocks.
    ExportLayout::ensure_dirs(m_impl->ctx);
    fs::path scenes = ExportLayout::scenes_dir(m_impl->ctx);

    // Prefer live BSA streaming for mesh bytes
    m_impl->ensure_bsa(bsa);

    size_t cells_written = 0;
    size_t meshes_resolved = 0;
    size_t meshes_missing = 0;

    tes3::ModelIndex model_index;
    model_index.rebuild(world);

    for (const auto& cell : world.cells) {
            if (!m_impl->cell_wanted(cell)) continue;

            const std::string cell_id = cell.is_interior
                ? (cell.editor_id.empty() ? "unnamed" : cell.editor_id)
                : cell.grid_key();
            std::string safe = cell_id;
            std::replace(safe.begin(), safe.end(), '/', '_');
            std::replace(safe.begin(), safe.end(), '\\', '_');

            const std::string cell_kind = cell.is_interior ? "interior" : "exterior";
            fs::path cell_dir = scenes / cell_kind / safe;
            fs::create_directories(cell_dir);

                        // Vertical slice: real Godot 4 .tscn hierarchy with transforms.
            // MeshInstance3D nodes carry editor_description = relative glTF path
            // (after convert-meshes). Godot import of .gltf is a separate step.
            const fs::path tscn_path = cell_dir / "cell.tscn";
            std::ofstream scene(tscn_path);
            if (!scene) {
                m_impl->last_error = "cannot write " + tscn_path.string();
                return false;
            }

            scene << "[gd_scene format=3]\n\n";
            scene << "[node name=\"" << safe << "\" type=\"Node3D\"]\n";
            write_cell_metadata(scene, cell, world);
            scene << '\n';

            if (!cell.is_interior) {
                const fs::path terrain = fs::path(ExportLayout::terrain_land_dir(m_impl->ctx)) /
                    (std::to_string(cell.grid_x) + "_" + std::to_string(cell.grid_y) + ".gltf");
                if (fs::is_regular_file(terrain)) {
                    const std::string id = "terrain";
                    scene << "[ext_resource type=\"PackedScene\" path=\"res://"
                          << fs::relative(terrain, ExportLayout::game_root(m_impl->ctx)).generic_string()
                          << "\" id=\"" << id << "\"]\n"
                          << "[node name=\"Terrain\" parent=\".\" instance=ExtResource(\"" << id << "\")]\n\n";
                }
            }

            // Match live-cell resolution: deleted references are absent and
            // model lookup comes from the portable Wraithguard handoff.
            const auto portable_cell = tes3::resolve_cell_content(world, model_index, cell);
            size_t ref_i = 0;
            for (const auto& content : portable_cell.references) {
                if (!content.reference) continue;
                const auto& ref = *content.reference;
                std::string child = "ref_" + std::to_string(ref_i++);
                std::string label = ref.object_id.empty() ? child : std::string(ref.object_id);
                for (char& c : label) if (c == '/' || c == '\\' || c == '"' || c == '%' || c == ':') c = '_';

                std::string mesh_hint = normalize_asset_path(content.model_path);
                if (!mesh_hint.empty()) {
                    if (mesh_hint.ends_with(".nif")) mesh_hint.replace(mesh_hint.size() - 4, 4, ".gltf");
                    ++meshes_resolved;
                } else ++meshes_missing;

                const auto placement = tes3::placement(ref);
                fs::path gltf;
                if (!mesh_hint.empty()) gltf = find_generated_mesh(m_impl->ctx, mesh_hint);
                if (!gltf.empty() && fs::is_regular_file(gltf)) {
                    const fs::path game_root = fs::path(ExportLayout::game_root(m_impl->ctx));
                    std::error_code rel_ec;
                    std::string resource_path = "res://" + fs::relative(gltf, game_root, rel_ec).generic_string();
                    if (!rel_ec) {
                        scene << "[ext_resource type=\"PackedScene\" path=\"" << resource_path << "\" id=\"" << child << "\"]\n";
                        scene << "[node name=\"" << label << "\" parent=\".\" instance=ExtResource(\"" << child << "\")]\n";
                    } else {
                        scene << "[node name=\"" << label << "\" type=\"Node3D\" parent=\".\"]\n";
                    }
                } else {
                    scene << "[node name=\"" << label << "\" type=\"Node3D\" parent=\".\"]\n";
                    if (!mesh_hint.empty()) scene << "metadata/kagrenac_mesh = \"" << mesh_hint << "\"\n";
                }
                write_reference_metadata(scene, ref, content.model_path);
                const auto origin = tes3_point_to_godot(placement.translation);
                const auto basis = tes3_rotation_to_godot(placement.rotation);
                scene << "transform = Transform3D(";
                for (int axis = 0; axis < 3; ++axis) {
                    const auto column = basis.get_column(axis) * placement.scale;
                    scene << column.x << ", " << column.y << ", " << column.z << ", ";
                }
                scene << origin.x << ", " << origin.y << ", " << origin.z << ")\n\n";
            }

            ++cells_written;
        }

        // Always emit a root world scene so the generated directory is an actual
        // Godot project even when the selected plugin contains no CELL records.
        const fs::path world_scene = scenes / "world.tscn";
        std::ofstream world_out(world_scene);
        if (!world_out) { m_impl->last_error = "cannot write " + world_scene.string(); return false; }
        world_out << "[gd_scene format=3]\n\n[node name=\"World\" type=\"Node3D\"]\n\n";
        size_t world_index = 0;
        for (const auto& cell : world.cells) {
            if (!m_impl->cell_wanted(cell)) continue;
            std::string safe = cell.editor_id.empty() ? "unnamed" : cell.editor_id;
            if (!cell.is_interior) safe = cell.grid_key();
            std::replace(safe.begin(), safe.end(), '/', '_'); std::replace(safe.begin(), safe.end(), '\\', '_');
            const fs::path cell_scene = scenes / (cell.is_interior ? "interior" : "exterior") / safe / "cell.tscn";
            if (!fs::is_regular_file(cell_scene)) continue;
            std::error_code rel_ec;
            const fs::path project_root = ExportLayout::game_root(m_impl->ctx);
            const std::string resource_path = "res://" + fs::relative(cell_scene, project_root, rel_ec).generic_string();
            if (rel_ec) {
                m_impl->last_error = "cannot make cell scene path relative to project: " + rel_ec.message();
                return false;
            }
            const std::string id = "cell_" + std::to_string(world_index++);
            world_out << "[ext_resource type=\"PackedScene\" path=\"" << resource_path << "\" id=\"" << id << "\"]\n";
            world_out << "[node name=\"" << safe << "\" parent=\".\" instance=ExtResource(\"" << id << "\")]\n\n";
        }

        std::ofstream sum(scenes / "_summary.txt");
        if (!sum) {
            m_impl->last_error = "cannot write " + (scenes / "_summary.txt").string();
            return false;
        }
        sum << "cells_written=" << cells_written
            << " meshes_resolved=" << meshes_resolved
            << " meshes_missing=" << meshes_missing
            << " total_cells=" << world.cells.size() << "\n";
        return true;
}

} // namespace wraithguard
