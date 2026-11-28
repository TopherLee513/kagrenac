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
#include <sunder/world_scale.hpp>

#include <filesystem>
#include <cctype>
#include <fstream>
#include <algorithm>
#include <mutex>
#include <unordered_map>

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

    // Build one effective object->MODL index for every TES3 definition class.
    // CELL references are not limited to STAT records.
    std::unordered_map<std::string, std::string> model_by_id;
    auto add_models = [&](const auto& values) {
        for (const auto& value : values) {
            if (!value.editor_id.empty() && !value.model_path.empty())
                model_by_id[value.editor_id] = value.model_path;
        }
    };
    add_models(world.statics); add_models(world.containers); add_models(world.doors);
    add_models(world.activators); add_models(world.lights); add_models(world.weapons);
    add_models(world.armors); add_models(world.clothings); add_models(world.books);
    add_models(world.alchemies); add_models(world.ingredients); add_models(world.misc_items);
    add_models(world.keys); add_models(world.apparatuses); add_models(world.repair_items);
    add_models(world.lockpicks); add_models(world.probes); add_models(world.body_parts);
    add_models(world.npcs); add_models(world.creatures);

    for (const auto& cell : world.cells) {
            if (!m_impl->cell_wanted(cell)) continue;

            // Use editor_id instead of name
            std::string safe = cell.editor_id.empty() ? "unnamed" : cell.editor_id;
            std::replace(safe.begin(), safe.end(), '/', '_');
            std::replace(safe.begin(), safe.end(), '\\', '_');

            fs::path cell_dir = scenes / safe;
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
            scene << "metadata/kagrenac_cell = \"" << cell.editor_id << "\"\n\n";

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

            size_t ref_i = 0;
            for (const auto& ref : cell.references) {
                std::string child = "ref_" + std::to_string(ref_i++);
                std::string label = ref.object_id.empty() ? child : std::string(ref.object_id);
                for (char& c : label) if (c == '/' || c == '\\' || c == '"' || c == '%' || c == ':') c = '_';

                std::string mesh_hint;
                auto model_it = model_by_id.find(ref.object_id);
                if (model_it != model_by_id.end()) {
                    mesh_hint = model_it->second;
                    for (char& c : mesh_hint) { if (c == '\\') c = '/'; c = static_cast<char>(std::tolower(static_cast<unsigned char>(c))); }
                    if (mesh_hint.size() > 4 && mesh_hint.ends_with(".nif")) mesh_hint.replace(mesh_hint.size()-4,4,".gltf");
                    ++meshes_resolved;
                } else ++meshes_missing;

                const float sx = ref.has_scale ? ref.scale : 1.0f;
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
                scene << "transform = Transform3D(" << sx << ", 0, 0, 0, " << sx << ", 0, 0, 0, " << sx << ", "
                      << ref.position.x * sunder::tes3_to_godot << ", "
                      << ref.position.z * sunder::tes3_to_godot << ", "
                      << -ref.position.y * sunder::tes3_to_godot << ")\n\n";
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
            std::replace(safe.begin(), safe.end(), '/', '_'); std::replace(safe.begin(), safe.end(), '\\', '_');
            const fs::path cell_scene = scenes / safe / "cell.tscn";
            if (!fs::is_regular_file(cell_scene)) continue;
            std::error_code rel_ec;
            const std::string resource_path = "res://data_files/" + m_impl->ctx.identity.plugin_name + "/scenes/" + safe + "/cell.tscn";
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
