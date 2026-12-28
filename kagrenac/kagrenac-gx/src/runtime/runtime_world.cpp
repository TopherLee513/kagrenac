#include "godowind/runtime.hpp"

#include <godot_cpp/core/memory.hpp>
#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/mesh.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/static_body3d.hpp>
#include <godot_cpp/classes/collision_shape3d.hpp>
#include <godot_cpp/classes/concave_polygon_shape3d.hpp>
#include <godot_cpp/classes/box_shape3d.hpp>
#include <godot_cpp/classes/capsule_shape3d.hpp>
#include <godot_cpp/classes/omni_light3d.hpp>
#include <godot_cpp/classes/light3d.hpp>
#include <godot_cpp/classes/plane_mesh.hpp>
#include <godot_cpp/classes/standard_material3d.hpp>
#include <godot_cpp/classes/base_material3d.hpp>
#include <godot_cpp/classes/shader.hpp>
#include <godot_cpp/classes/shader_material.hpp>
#include <godot_cpp/classes/image_texture.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/packed_color_array.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include <wraithguard/asset_builder.hpp>
#include <wraithguard/core/model_assets.hpp>
#include <wraithguard/core/tes4_actor.hpp>
#include <wraithguard/tes4_environment_builder.hpp>

#include <keening/esm_reader.hpp>
#include <keening/tes4/record_parser.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <limits>
#include <set>
#include <string>
#include <unordered_map>
#include <utility>

namespace godowind {
namespace {

godot::String std_to_gd(const std::string& value) {
    return godot::String::utf8(value.c_str());
}

std::string lower_copy(std::string value) {
    for (char& ch : value) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return value;
}

std::string sanitize_node_name(std::string value) {
    for (char& ch : value) {
        if (ch == '/' || ch == '\\' || ch == ':' || ch == '%' || ch == '\"' || ch == '.' || ch == ' ') ch = '_';
    }
    if (value.empty()) value = "ref";
    if (value.size() > 48) value.resize(48);
    return value;
}

godot::PackedVector3Array collision_faces_for(const godot::Ref<godot::Mesh>& mesh) {
    if (!mesh.is_valid() || !mesh->has_meta("kagrenac_collision")) return {};
    return mesh->get_meta("kagrenac_collision");
}

} // namespace

godot::Dictionary GodowindRuntime::get_tes4_cell_environment(int64_t cell_form_id) const {
    if (cell_form_id <= 0 || cell_form_id > std::numeric_limits<keening::tes4::FormID>::max())
        return {};
    return wraithguard::godot::build_tes4_cell_environment(
        m_tes4_world, static_cast<keening::tes4::FormID>(cell_form_id));
}

godot::Dictionary GodowindRuntime::get_tes4_weather_data(int64_t weather_form_id) const {
    if (weather_form_id <= 0 || weather_form_id > std::numeric_limits<keening::tes4::FormID>::max())
        return {};
    return wraithguard::godot::build_tes4_weather(
        m_tes4_world, static_cast<keening::tes4::FormID>(weather_form_id));
}

godot::PackedStringArray GodowindRuntime::list_terrain_worldspaces() const {
    godot::PackedStringArray result;
    std::set<keening::tes4::FormID> ids;
    for (const auto& land : m_tes4_world.lands)
        if (land.worldspace_id != 0) ids.insert(land.worldspace_id);
    for (const auto id : ids) result.push_back(std_to_gd(std::to_string(id)));
    return result;
}

godot::PackedStringArray GodowindRuntime::list_terrain_grids(int64_t worldspace_id) const {
    godot::PackedStringArray result;
    if (worldspace_id < 0 || worldspace_id > std::numeric_limits<keening::tes4::FormID>::max())
        return result;
    const std::string prefix = std::to_string(worldspace_id) + ":";
    for (const auto& entry : m_tes4_world.lands_by_world_grid) {
        if (entry.first.starts_with(prefix)) result.push_back(std_to_gd(entry.first.substr(prefix.size())));
    }
    return result;
}

int64_t GodowindRuntime::get_terrain_worldspace_id(int grid_x, int grid_y) const {
    if (!m_world_loaded || m_game_id == "tes3" || m_tes4_world.lands.empty()) return -1;
    return static_cast<int64_t>(find_terrain_worldspace(grid_x, grid_y));
}

bool GodowindRuntime::prepare_terrain_region_world(
        int64_t worldspace_id, int grid_x, int grid_y, int radius) {
    if (!m_world_loaded) {
        m_last_error = "No terrain data loaded";
        return false;
    }
    if (m_game_id == "tes3") {
        m_last_error = "Worldspace-qualified terrain is only available for TES4-family games.";
        return false;
    }
    if (worldspace_id < 0 || worldspace_id > std::numeric_limits<keening::tes4::FormID>::max()) {
        m_last_error = "Invalid TES4 worldspace FormID.";
        return false;
    }
    radius = std::clamp(radius, 0, 8);
    return load_tes4_region_cell_content(
        static_cast<keening::tes4::FormID>(worldspace_id), grid_x, grid_y, radius);
}

godot::Node3D* GodowindRuntime::load_terrain_world(
    int64_t worldspace_id, int grid_x, int grid_y, godot::Node3D* parent, int lod_step) {
    m_last_error.clear();
    if (!m_world_loaded) {
        m_last_error = "No terrain data loaded";
        return nullptr;
    }
    if (m_game_id == "tes3") {
        m_last_error = "Worldspace-qualified terrain is only available for TES4-family games.";
        return nullptr;
    }
    if (worldspace_id < 0 || worldspace_id > std::numeric_limits<keening::tes4::FormID>::max()) {
        m_last_error = "Invalid TES4 worldspace FormID.";
        return nullptr;
    }
    if (!prepare_terrain_region_world(worldspace_id, grid_x, grid_y, 0))
        return nullptr;
    return load_tes4_terrain(static_cast<keening::tes4::FormID>(worldspace_id),
                             grid_x, grid_y, parent, lod_step);
}

bool GodowindRuntime::load_tes4_region_cell_content(
    keening::tes4::FormID worldspace_id, int grid_x, int grid_y, int radius) {
    std::set<keening::tes4::FormID> target_cells;
    for (int y = grid_y - radius; y <= grid_y + radius; ++y) {
        for (int x = grid_x - radius; x <= grid_x + radius; ++x) {
            const auto land = m_tes4_world.lands_by_world_grid.find(
                std::to_string(worldspace_id) + ":" + std::to_string(x) + "_" + std::to_string(y));
            if (land != m_tes4_world.lands_by_world_grid.end() && land->second && land->second->cell_id != 0)
                target_cells.insert(land->second->cell_id);
        }
    }
    for (const auto loaded : m_loaded_tes4_reference_cells) target_cells.erase(loaded);
    if (target_cells.empty()) return true;

    static const std::set<std::string> cell_content_types = {"CELL", "REFR", "ACHR", "ACRE"};
    keening::tes4::WorldData scoped_world;
    keening::tes4::RecordParser parser;
    bool semantic_ok = true;
    const auto game = m_game_id == "tes4" ? keening::GameId::Tes4
        : m_game_id == "fo3" ? keening::GameId::Fo3 : keening::GameId::Fnv;
    for (const auto& name : m_plugin_load_order) {
        const std::filesystem::path path = std::filesystem::path(m_data_files) / name;
        keening::ESMReader reader;
        if (!reader.load_types_for_cell_ids(path.string(), cell_content_types, target_cells, game)) {
            m_last_error = "Failed to read placed references for exterior region from " + name + ": " + reader.last_error();
            return false;
        }
        semantic_ok = parser.parse_layer(reader, scoped_world, false) && semantic_ok;
    }

    for (auto& scoped_cell : scoped_world.cells) {
        const auto cell = m_tes4_world.cells_by_id.find(scoped_cell.form_id);
        if (cell == m_tes4_world.cells_by_id.end() || !cell->second) continue;
        cell->second->references = std::move(scoped_cell.references);
        cell->second->creature_ids = std::move(scoped_cell.creature_ids);
        m_loaded_tes4_reference_cells.insert(scoped_cell.form_id);
    }
    keening::tes4::RecordParser::build_indexes(m_tes4_world);
    if (!semantic_ok)
        godot::UtilityFunctions::push_warning("GodowindRuntime: some exterior CELL reference fields were malformed; supported references remain available.");
    m_last_error.clear();
    return true;
}

int GodowindRuntime::load_terrain_region_world(
    int64_t worldspace_id, int grid_x, int grid_y, int radius, godot::Node3D* parent) {
    if (!m_world_loaded) {
        m_last_error = "No terrain data loaded";
        return 0;
    }
    if (m_game_id == "tes3") {
        m_last_error = "Worldspace-qualified terrain is only available for TES4-family games.";
        return 0;
    }
    if (worldspace_id < 0 || worldspace_id > std::numeric_limits<keening::tes4::FormID>::max()) {
        m_last_error = "Invalid TES4 worldspace FormID.";
        return 0;
    }
    const auto world = static_cast<keening::tes4::FormID>(worldspace_id);
    if (radius < 0) radius = 0;
    if (radius > 8) radius = 8;
    if (!prepare_terrain_region_world(world, grid_x, grid_y, radius)) return 0;
    const auto lod_for = [&](int x, int y) {
        const int distance = std::max(std::abs(x - grid_x), std::abs(y - grid_y));
        return distance >= 5 ? 4 : distance >= 2 ? 2 : 1;
    };
    if (!parent) parent = this;
    const auto inside = [&](int x, int y) {
        return std::abs(x - grid_x) <= radius && std::abs(y - grid_y) <= radius;
    };
    for (auto it = m_terrain_roots.begin(); it != m_terrain_roots.end();) {
        auto* root = *it;
        const bool same_parent = root && root->get_parent() == parent;
        const bool has_grid = root && root->has_meta("kagrenac_grid_x") && root->has_meta("kagrenac_grid_y");
        const bool has_world = root && root->has_meta("tes4_worldspace_id");
        const auto root_world = has_world
            ? static_cast<keening::tes4::FormID>(static_cast<int64_t>(root->get_meta("tes4_worldspace_id")))
            : world;
        const int root_x = has_grid ? static_cast<int>(root->get_meta("kagrenac_grid_x")) : 0;
        const int root_y = has_grid ? static_cast<int>(root->get_meta("kagrenac_grid_y")) : 0;
        const int root_lod = root && root->has_meta("tes4_lod_step")
            ? static_cast<int>(root->get_meta("tes4_lod_step")) : 1;
        if (!same_parent || (has_world && root_world == world && has_grid && inside(root_x, root_y)
            && root_lod == lod_for(root_x, root_y))) {
            ++it;
            continue;
        }
        if (root) {
            if (godot::Node* owner = root->get_parent()) owner->remove_child(root);
            root->queue_free();
        }
        it = m_terrain_roots.erase(it);
    }

    int loaded = 0;
    std::string saved_error;
    const int total = (radius * 2 + 1) * (radius * 2 + 1);
    int current = 0;
    for (int y = grid_y - radius; y <= grid_y + radius; ++y) {
        for (int x = grid_x - radius; x <= grid_x + radius; ++x) {
            godot::UtilityFunctions::print("GodowindRuntime: TES4 terrain world=", world,
                " grid=", x, "_", y, " (", ++current, "/", total, ")");
            const int lod_step = lod_for(x, y);
            const bool already = std::any_of(m_terrain_roots.begin(), m_terrain_roots.end(),
                [&](const godot::Node3D* root) {
                    return root && root->get_parent() == parent && root->has_meta("tes4_worldspace_id") &&
                        static_cast<int64_t>(root->get_meta("tes4_worldspace_id")) == world &&
                        static_cast<int>(root->get_meta("kagrenac_grid_x", 2147483647)) == x &&
                        static_cast<int>(root->get_meta("kagrenac_grid_y", 2147483647)) == y &&
                        static_cast<int>(root->get_meta("tes4_lod_step", 1)) == lod_step;
                });
            if (already) { ++loaded; continue; }
            m_last_error.clear();
            if (load_tes4_terrain(world, x, y, parent, lod_step)) ++loaded;
            else if (!m_last_error.empty()) saved_error = m_last_error;
        }
    }
    if (loaded == 0) {
        m_last_error = saved_error.empty() ? "No TES4 LAND records in requested worldspace/range." : saved_error;
        return 0;
    }
    m_last_error.clear();
    return loaded;
}

godot::Node3D* GodowindRuntime::load_tes4_cell_record_into(
    const keening::tes4::CellRecord& cell, godot::Node3D* parent, bool register_for_unload) {
    auto* cell_root = memnew(godot::Node3D);
    cell_root->set_name(std_to_gd("Cell_" + sanitize_node_name(cell.editor_id)));
    cell_root->set_meta("kagrenac_cell", std_to_gd(cell.editor_id));
    cell_root->set_meta("kagrenac_interior", cell.is_interior);
    cell_root->set_meta("tes4_form_id", static_cast<int64_t>(cell.form_id));
    // Retain TES4 CELL environment data on the realized cell. The shared
    // launcher still creates its TES3 CellData snapshot for common references,
    // but that snapshot does not carry Oblivion/FO3 XCLL or climate fields.
    cell_root->set_meta("tes4_ambient_color", static_cast<int64_t>(cell.ambient_color));
    cell_root->set_meta("tes4_sunlight_color", static_cast<int64_t>(cell.sunlight_color));
    cell_root->set_meta("tes4_fog_color", static_cast<int64_t>(cell.fog_color));
    cell_root->set_meta("tes4_fog_near", cell.fog_near);
    cell_root->set_meta("tes4_fog_far", cell.fog_far);
    cell_root->set_meta("tes4_fog_clip_distance", cell.fog_clip_distance);
    cell_root->set_meta("tes4_directional_rotation_xy", cell.directional_rotation_xy);
    cell_root->set_meta("tes4_directional_rotation_z", cell.directional_rotation_z);
    cell_root->set_meta("tes4_directional_fade", cell.directional_fade);
    cell_root->set_meta("tes4_fog_power", cell.fog_power);
    cell_root->set_meta("tes4_climate_id", static_cast<int64_t>(cell.climate_id));
    cell_root->set_meta("tes4_region_id", static_cast<int64_t>(cell.region_id));
    cell_root->set_meta("tes4_acoustic_space_id", static_cast<int64_t>(cell.acoustic_space_id));
    cell_root->set_meta("tes4_music_type_id", static_cast<int64_t>(cell.music_type_id));
    cell_root->set_meta("tes4_environment", get_tes4_cell_environment(cell.form_id));
    if (parent != nullptr) parent->add_child(cell_root);

    godot::Ref<wraithguard::AssetBuilder> builder;
    builder.instantiate();
    const auto load_tes4_mesh = [&](const std::string& asset_path) -> godot::Ref<godot::ArrayMesh> {
        if (asset_path.empty() || !builder.is_valid()) return {};
        const auto cache_key = wraithguard::normalize_asset_path(asset_path);
        if (const auto cached = m_nif_mesh_cache.find(cache_key); cached != m_nif_mesh_cache.end())
            return cached->second;
        auto stream = open_asset_stream(asset_path);
        if (!stream || !stream->good()) return {};
        const auto bytes = stream->read_all();
        if (bytes.empty()) return {};
        godot::PackedByteArray packed;
        packed.resize(static_cast<int64_t>(bytes.size()));
        std::memcpy(packed.ptrw(), bytes.data(), bytes.size());
        auto mesh = builder->build_nif_bytes_with_textures(packed, std_to_gd(asset_path),
            [&](const std::string& texture_path) {
                auto texture_stream = open_asset_stream(texture_path);
                return texture_stream && texture_stream->good()
                    ? texture_stream->read_all() : std::vector<uint8_t>{};
            });
        if (mesh.is_valid()) m_nif_mesh_cache.emplace(cache_key, mesh);
        return mesh;
    };
    std::unordered_map<keening::tes4::FormID, std::string> models;
    std::unordered_map<keening::tes4::FormID, std::string> names;
    std::unordered_map<keening::tes4::FormID, std::string> editor_ids;
    std::unordered_map<keening::tes4::FormID, float> actor_scales;
    std::set<keening::tes4::FormID> creature_ids;
    std::set<keening::tes4::FormID> npc_ids;
    std::unordered_map<keening::tes4::FormID, wraithguard::tes4::ActorAppearance> npc_appearances;
    std::set<keening::tes4::FormID> door_ids;
    std::set<keening::tes4::FormID> light_ids;
    std::set<keening::tes4::FormID> player_heading_ids;
    for (const auto& record : m_tes4_world.statics) {
        models[record.form_id] = record.model_path;
        names[record.form_id] = record.display_name.empty() ? record.editor_id : record.display_name;
        editor_ids[record.form_id] = record.editor_id;
        if (lower_copy(record.editor_id) == "xmarkerheading") player_heading_ids.insert(record.form_id);
    }
    for (const auto& record : m_tes4_world.static_collections) {
        models[record.form_id] = record.model_path;
        names[record.form_id] = record.editor_id;
        editor_ids[record.form_id] = record.editor_id;
    }
    for (const auto& record : m_tes4_world.movable_statics) {
        models[record.form_id] = record.model_path;
        names[record.form_id] = record.display_name.empty() ? record.editor_id : record.display_name;
        editor_ids[record.form_id] = record.editor_id;
    }
    for (const auto& record : m_tes4_world.key_items) {
        models[record.form_id] = record.model_path;
        names[record.form_id] = record.display_name.empty() ? record.editor_id : record.display_name;
        editor_ids[record.form_id] = record.editor_id;
    }
    for (const auto& record : m_tes4_world.trees) {
        models[record.form_id] = record.model_path;
        names[record.form_id] = record.editor_id;
        editor_ids[record.form_id] = record.editor_id;
    }
    for (const auto& record : m_tes4_world.creatures) {
        const auto actor = wraithguard::tes4::actor_definition(record);
        models[actor.form_id] = actor.model_path;
        names[actor.form_id] = actor.display_name.empty() ? actor.editor_id : actor.display_name;
        editor_ids[actor.form_id] = actor.editor_id;
        actor_scales[actor.form_id] = actor.has_base_scale ? actor.base_scale : 1.0f;
        creature_ids.insert(actor.form_id);
    }
    for (const auto& record : m_tes4_world.npcs) {
        const auto actor = wraithguard::tes4::actor_definition(record);
        names[actor.form_id] = actor.display_name.empty() ? actor.editor_id : actor.display_name;
        editor_ids[actor.form_id] = actor.editor_id;
        if (!actor.model_path.empty()) models[actor.form_id] = actor.model_path;
        npc_ids.insert(actor.form_id);
        auto appearance = wraithguard::tes4::resolve_npc_appearance(m_tes4_world, record);
        if (actor.model_path.empty() && !appearance.model_parts.empty())
            npc_appearances.emplace(actor.form_id, std::move(appearance));
        actor_scales[actor.form_id] = actor.has_base_scale && actor.base_scale > 0.0f
            ? actor.base_scale : 1.0f;
    }
    for (const auto& record : m_tes4_world.furniture) {
        models[record.form_id] = record.model_path;
        names[record.form_id] = record.display_name.empty() ? record.editor_id : record.display_name;
        editor_ids[record.form_id] = record.editor_id;
    }
    for (const auto& record : m_tes4_world.containers) { models[record.form_id] = record.model_path; names[record.form_id] = record.display_name.empty() ? record.editor_id : record.display_name; editor_ids[record.form_id] = record.editor_id; }
    for (const auto& record : m_tes4_world.doors) { models[record.form_id] = record.model_path; names[record.form_id] = record.display_name.empty() ? record.editor_id : record.display_name; editor_ids[record.form_id] = record.editor_id; door_ids.insert(record.form_id); }
    for (const auto& record : m_tes4_world.activators) { models[record.form_id] = record.model_path; names[record.form_id] = record.display_name.empty() ? record.editor_id : record.display_name; editor_ids[record.form_id] = record.editor_id; }
    for (const auto& record : m_tes4_world.lights) { models[record.form_id] = record.model_path; names[record.form_id] = record.display_name.empty() ? record.editor_id : record.display_name; editor_ids[record.form_id] = record.editor_id; light_ids.insert(record.form_id); }
    for (const auto& record : m_tes4_world.weapons) { models[record.form_id] = record.model_path; names[record.form_id] = record.display_name.empty() ? record.editor_id : record.display_name; editor_ids[record.form_id] = record.editor_id; }
    for (const auto& record : m_tes4_world.armors) { models[record.form_id] = record.model_path; names[record.form_id] = record.display_name.empty() ? record.editor_id : record.display_name; editor_ids[record.form_id] = record.editor_id; }
    for (const auto& record : m_tes4_world.clothings) { models[record.form_id] = record.model_path; names[record.form_id] = record.display_name.empty() ? record.editor_id : record.display_name; editor_ids[record.form_id] = record.editor_id; }

    godot::Vector3 player_start(0.0f, 1.8f, 0.0f);
    float player_yaw = 0.0f;
    bool has_player_start = false;
    int player_start_priority = 0;
    std::string player_start_marker;
    int placed = 0;
    int rendered = 0;
    int colliders = 0;
    for (const auto& ref : cell.references) {
        // Disabled references remain in Keening's lossless world model so
        // enable-parent/script consumers can inspect them. They must not be
        // rendered, collide, or become a TES4 player start in the runtime.
        constexpr uint32_t kDisabledReferenceFlag = 0x00000800u;
        if ((ref.record_flags & kDisabledReferenceFlag) != 0) continue;

        const auto name_it = names.find(ref.base_form_id);
        const auto model_it = models.find(ref.base_form_id);
        const auto editor_it = editor_ids.find(ref.base_form_id);
        const std::string object_name = name_it == names.end() ? ref.object_id : name_it->second;
        const std::string model_path = model_it == models.end() ? std::string{} : model_it->second;
        const auto model_key = lower_copy(model_path);
        const std::string editor_id = editor_it == editor_ids.end() ? std::string{} : lower_copy(editor_it->second);
        const bool marker = model_key.find("marker") != std::string::npos;
        const bool door = door_ids.count(ref.base_form_id) != 0;
        const bool light = light_ids.count(ref.base_form_id) != 0;
        const godot::Vector3 position(ref.position.x / 70.0f, ref.position.z / 70.0f,
                                      -ref.position.y / 70.0f);
        const godot::Vector3 euler(ref.rotation.x, ref.rotation.z, -ref.rotation.y);
        float object_scale = ref.scale > 0.0f ? ref.scale : 1.0f;
        const auto actor_scale = actor_scales.find(ref.base_form_id);
        if (actor_scale != actor_scales.end()) {
            object_scale *= actor_scale->second;
        }
        godot::Basis basis = godot::Basis::from_euler(euler).scaled(godot::Vector3(object_scale, object_scale, object_scale));
        const godot::Transform3D transform(basis, position);

        const std::string ref_key = lower_copy(ref.object_id);
        int start_priority = 0;
        std::string start_marker;
        if (editor_id == "cocmarker" || ref_key == "cocmarker" || lower_copy(object_name) == "cocmarker") {
            start_priority = 20;
            start_marker = "COCMarker";
        }
        if (m_game_id == "fo3" && (ref_key.find("vaultexitmarker") != std::string::npos ||
            ref_key.find("vaultexitdoor") != std::string::npos ||
            editor_id.find("vaultexitmarker") != std::string::npos ||
            editor_id.find("vaultexitdoor") != std::string::npos ||
            lower_copy(object_name).find("vault exit") != std::string::npos)) {
            start_priority = 30;
            start_marker = "VaultExitMarker";
        }
        if (player_heading_ids.count(ref.base_form_id) != 0 || editor_id == "xmarkerheading" ||
            ref_key == "xmarkerheading" || lower_copy(object_name) == "xmarkerheading" ||
            model_key.find("xmarkerheading") != std::string::npos) {
            start_priority = std::max(start_priority, 10);
            if (start_marker.empty()) start_marker = "XMarkerHeading";
        }
        // Oblivion's prison opening contains many XMarkerHeading references
        // for scripted scene actors. The player must start at the uniquely
        // named CGPlayerStartMarker, not whichever generic marker appears first.
        if (m_game_id == "tes4" && ref_key == "cgplayerstartmarker") {
            start_priority = 40;
            start_marker = "CGPlayerStartMarker";
        }
        if (start_priority > player_start_priority) {
            // XMarkerHeading is authored at the player start position. The player
            // controller's collision capsule is already offset above its feet.
            player_start = position;
            player_yaw = euler.y;
            has_player_start = true;
            player_start_priority = start_priority;
            player_start_marker = start_marker;
        }
        if (marker && !m_debug_mode) continue;

        auto* object_root = memnew(godot::Node3D);
        object_root->set_name(std_to_gd("Ref_" + sanitize_node_name(ref.object_id)));
        object_root->set_transform(transform);
        object_root->set_meta("tes4_ref_form_id", static_cast<int64_t>(ref.ref_form_id));
        object_root->set_meta("tes4_base_form_id", static_cast<int64_t>(ref.base_form_id));
        if (creature_ids.count(ref.base_form_id) != 0) {
            object_root->set_meta("tes4_creature", true);
            object_root->set_meta("tes4_creature_scale", actor_scale->second);
        } else if (npc_ids.count(ref.base_form_id) != 0) {
            object_root->set_meta("tes4_npc", true);
        }
        const auto npc_appearance = npc_appearances.find(ref.base_form_id);
        if (npc_appearance != npc_appearances.end()) {
            object_root->set_meta("tes4_npc", true);
            object_root->set_meta("tes4_appearance_female", npc_appearance->second.female);
        }

        bool collection_parts_realized = false;
        const auto collection_it = m_tes4_world.static_collections_by_id.find(ref.base_form_id);
        if (collection_it != m_tes4_world.static_collections_by_id.end() && collection_it->second &&
            !collection_it->second->parts.empty()) {
            struct ResolvedPart {
                keening::tes4::FormID static_id = 0;
                const keening::tes4::StaticCollectionPlacement* placement = nullptr;
                godot::Ref<godot::ArrayMesh> mesh;
                std::string model_path;
            };
            std::vector<ResolvedPart> resolved_parts;
            bool complete = true;
            for (const auto& part : collection_it->second->parts) {
                const auto static_it = m_tes4_world.statics_by_id.find(part.static_id);
                if (static_it == m_tes4_world.statics_by_id.end() || !static_it->second ||
                    static_it->second->model_path.empty()) {
                    complete = false;
                    break;
                }
                const auto& part_path = static_it->second->model_path;
                const auto part_mesh = load_tes4_mesh(part_path);
                if (!part_mesh.is_valid() || part_mesh->get_surface_count() == 0) {
                    complete = false;
                    break;
                }
                for (const auto& placement : part.placements)
                    resolved_parts.push_back({part.static_id, &placement, part_mesh, part_path});
            }
            if (complete && !resolved_parts.empty()) {
                for (size_t part_index = 0; part_index < resolved_parts.size(); ++part_index) {
                    const auto& part = resolved_parts[part_index];
                    const auto& placement = *part.placement;
                    const godot::Vector3 part_position(placement.position.x / 70.0f,
                        placement.position.z / 70.0f, -placement.position.y / 70.0f);
                    const godot::Vector3 part_euler(placement.rotation.x,
                        placement.rotation.z, -placement.rotation.y);
                    const float part_scale = placement.scale > 0.0f ? placement.scale : 1.0f;
                    godot::Basis part_basis = godot::Basis::from_euler(part_euler).scaled(
                        godot::Vector3(part_scale, part_scale, part_scale));
                    auto* part_root = memnew(godot::Node3D);
                    part_root->set_name(std_to_gd("Part_" + std::to_string(part_index)));
                    part_root->set_transform(godot::Transform3D(part_basis, part_position));
                    part_root->set_meta("tes4_static_form_id",
                        static_cast<int64_t>(part.static_id));
                    auto* part_visual = memnew(godot::MeshInstance3D);
                    part_visual->set_name("Visual");
                    part_visual->set_mesh(part.mesh);
                    part_visual->set_meta("nif_decoded", true);
                    part_visual->set_meta("modl", std_to_gd(part.model_path));
                    part_root->add_child(part_visual);

                    const auto faces = collision_faces_for(part.mesh);
                    const bool has_collision_link = part.mesh->has_meta("kagrenac_has_collision_object");
                    const auto part_bounds = part.mesh->get_aabb();
                    const auto part_bounds_size = part_bounds.size;
                    const float part_bounds_largest = std::max({part_bounds_size.x,
                        part_bounds_size.y, part_bounds_size.z});
                    const bool has_collision_proxy = has_collision_link &&
                        part_bounds_size.x > 0.01f && part_bounds_size.y > 0.01f &&
                        part_bounds_size.z > 0.01f && std::isfinite(part_bounds_largest) &&
                        part_bounds_largest <= 100.0f;
                    if (!faces.is_empty() || has_collision_proxy) {
                        auto* body = memnew(godot::StaticBody3D);
                        body->set_name("CollisionAndInteraction");
                        body->set_collision_layer(3);
                        body->set_collision_mask(0);
                        body->set_meta("kagrenac_debug_collision", true);
                        body->set_meta("tes4_ref_form_id", static_cast<int64_t>(ref.ref_form_id));
                        auto* collision = memnew(godot::CollisionShape3D);
                        collision->set_name("CollisionShape3D");
                        collision->set_meta("kagrenac_debug_collision", true);
                        collision->set_visible(m_debug_mode);
                        if (!faces.is_empty()) {
                            godot::Ref<godot::ConcavePolygonShape3D> shape;
                            shape.instantiate();
                            shape->set_faces(faces);
                            collision->set_shape(shape);
                        } else {
                            godot::Ref<godot::BoxShape3D> shape;
                            shape.instantiate();
                            shape->set_size(part_bounds_size);
                            collision->set_position(part_bounds.position + part_bounds_size * 0.5f);
                            collision->set_shape(shape);
                        }
                        body->add_child(collision);
                        part_root->add_child(body);
                        ++colliders;
                    }
                    object_root->add_child(part_root);
                    ++rendered;
                }
                collection_parts_realized = true;
            }
        }

        godot::Ref<godot::ArrayMesh> mesh;
        if (!collection_parts_realized) mesh = load_tes4_mesh(model_path);

        if (!collection_parts_realized && mesh.is_valid() && mesh->get_surface_count() > 0) {
            auto* visual = memnew(godot::MeshInstance3D);
            visual->set_name("Visual");
            visual->set_mesh(mesh);
            visual->set_meta("nif_decoded", true);
            visual->set_meta("modl", std_to_gd(model_path));
            object_root->add_child(visual);
            ++rendered;
        } else if (!collection_parts_realized && !model_path.empty()) {
            object_root->set_meta("nif_decode_error", "Asset missing, unreadable, or unsupported: " + std_to_gd(model_path));
        }

        godot::AABB actor_appearance_bounds;
        bool has_actor_appearance_bounds = false;
        if (npc_appearance != npc_appearances.end()) {
            int part_index = 0;
            for (const auto& part : npc_appearance->second.model_parts) {
                const auto part_mesh = load_tes4_mesh(part.model_path);
                if (!part_mesh.is_valid() || part_mesh->get_surface_count() == 0) continue;
                auto* part_visual = memnew(godot::MeshInstance3D);
                part_visual->set_name(std_to_gd("Appearance_" + std::to_string(part_index++)));
                part_visual->set_mesh(part_mesh);
                part_visual->set_meta("nif_decoded", true);
                part_visual->set_meta("modl", std_to_gd(part.model_path));
                part_visual->set_meta("tes4_appearance_kind", static_cast<int>(part.kind));
                part_visual->set_meta("tes4_appearance_source", static_cast<int64_t>(part.source_form_id));
                part_visual->set_meta("tes4_appearance_part_index", static_cast<int64_t>(part.part_index));
                object_root->add_child(part_visual);
                const auto part_bounds = part_mesh->get_aabb();
                if (!has_actor_appearance_bounds) {
                    actor_appearance_bounds = part_bounds;
                    has_actor_appearance_bounds = true;
                } else {
                    actor_appearance_bounds = actor_appearance_bounds.merge(part_bounds);
                }
                ++rendered;
            }
            if (part_index == 0)
                object_root->set_meta("tes4_appearance_error", "No resolved NPC appearance mesh could be loaded.");
        }

        if (light) {
            for (const auto& record : m_tes4_world.lights) {
                if (record.form_id != ref.base_form_id) continue;
                auto* point = memnew(godot::OmniLight3D);
                point->set_name("PointLight");
                point->set_color(godot::Color(record.color.r, record.color.g, record.color.b, 1.0f));
                point->set_param(godot::Light3D::PARAM_RANGE, std::max(record.radius / 70.0f, 0.1f));
                object_root->add_child(point);
                break;
            }
        }

        const godot::PackedVector3Array faces = !collection_parts_realized && mesh.is_valid()
            ? collision_faces_for(mesh) : godot::PackedVector3Array{};
        const bool has_havok_link = mesh.is_valid() && mesh->has_meta("kagrenac_has_collision_object");
        const godot::AABB nif_bounds = mesh.is_valid() ? mesh->get_aabb() : godot::AABB{};
        const godot::Vector3 nif_bounds_size = nif_bounds.size;
        const float nif_bounds_largest = std::max({nif_bounds_size.x, nif_bounds_size.y, nif_bounds_size.z});
        const bool has_proxy_bounds = has_havok_link && nif_bounds_size.x > 0.01f
            && nif_bounds_size.y > 0.01f && nif_bounds_size.z > 0.01f
            && std::isfinite(nif_bounds_largest) && nif_bounds_largest <= 100.0f;
        const bool has_creature_bounds = creature_ids.count(ref.base_form_id) != 0 && mesh.is_valid()
            && nif_bounds_size.x > 0.01f && nif_bounds_size.y > 0.01f && nif_bounds_size.z > 0.01f
            && std::isfinite(nif_bounds_largest) && nif_bounds_largest <= 100.0f;
        const godot::AABB actor_bounds = has_actor_appearance_bounds ? actor_appearance_bounds : nif_bounds;
        const godot::Vector3 actor_bounds_size = actor_bounds.size;
        const float actor_bounds_largest = std::max({actor_bounds_size.x, actor_bounds_size.y, actor_bounds_size.z});
        const bool has_npc_bounds = npc_ids.count(ref.base_form_id) != 0 &&
            (has_actor_appearance_bounds || mesh.is_valid())
            && actor_bounds_size.x > 0.01f && actor_bounds_size.y > 0.01f && actor_bounds_size.z > 0.01f
            && std::isfinite(actor_bounds_largest) && actor_bounds_largest <= 100.0f;
        const bool solid = !collection_parts_realized && !marker &&
            (door || !faces.is_empty() || has_proxy_bounds || has_creature_bounds || has_npc_bounds);
        if (solid) {
            auto* body = memnew(godot::StaticBody3D);
            body->set_name("CollisionAndInteraction");
            body->set_collision_layer(3);
            body->set_collision_mask(0);
            body->set_meta("kagrenac_debug_collision", true);
            auto* collision = memnew(godot::CollisionShape3D);
            collision->set_meta("kagrenac_debug_collision", true);
            collision->set_visible(m_debug_mode);
            if (!faces.is_empty()) {
                godot::Ref<godot::ConcavePolygonShape3D> shape;
                shape.instantiate();
                shape->set_faces(faces);
                collision->set_shape(shape);
            } else if (has_proxy_bounds) {
                // Preserve physical blocking when the NIF identifies an
                // attached Havok body but this reader cannot yet decode its
                // shape block. This AABB is deliberately a proxy; the
                // portable collision model will replace it with exact shapes.
                godot::Ref<godot::BoxShape3D> shape;
                shape.instantiate();
                shape->set_size(nif_bounds_size);
                collision->set_position(nif_bounds.position + nif_bounds_size * 0.5f);
                collision->set_shape(shape);
            } else if (has_creature_bounds) {
                // Some creature NIF variants do not expose a decoded Havok
                // shape. Use a bounds-derived capsule for basic blocking while
                // keeping the authored collision mesh as the preferred shape.
                const float radius = std::max(nif_bounds_size.x, nif_bounds_size.z) * 0.5f;
                godot::Ref<godot::CapsuleShape3D> shape;
                shape.instantiate();
                shape->set_radius(radius);
                shape->set_height(std::max(nif_bounds_size.y, radius * 2.0f));
                collision->set_position(nif_bounds.position + nif_bounds_size * 0.5f);
                collision->set_shape(shape);
            } else if (has_npc_bounds) {
                const float radius = std::max(actor_bounds_size.x, actor_bounds_size.z) * 0.5f;
                godot::Ref<godot::CapsuleShape3D> shape;
                shape.instantiate();
                shape->set_radius(radius);
                shape->set_height(std::max(actor_bounds_size.y, radius * 2.0f));
                collision->set_position(actor_bounds.position + actor_bounds_size * 0.5f);
                collision->set_shape(shape);
            } else {
                godot::Ref<godot::BoxShape3D> shape;
                shape.instantiate();
                shape->set_size(godot::Vector3(0.8f, 1.8f, 0.15f));
                collision->set_position(godot::Vector3(0.0f, 0.9f, 0.0f));
                collision->set_shape(shape);
            }
            body->add_child(collision);
            if (door) {
                godot::Dictionary detail;
                detail["kind"] = "door";
                detail["name"] = std_to_gd(object_name);
                detail["id"] = std_to_gd(ref.object_id);
                detail["lock_id"] = std_to_gd(std::to_string(ref.ref_form_id));
                detail["locked"] = ref.lock_level > 0;
                detail["lock_level"] = ref.lock_level;
                detail["key_id"] = static_cast<int64_t>(ref.lock_key_id);
                body->set_meta("kagrenac_inspection", detail);
                body->set_meta("kagrenac_door_mesh", object_root->get_node_or_null("Visual"));
                body->set_meta("kagrenac_closed_yaw", euler.y);
                body->set_meta("kagrenac_open", false);
                body->set_meta("kagrenac_door_busy", false);
                if (ref.has_destination) {
                    const auto destination_parent = m_tes4_world.reference_parent_by_id.find(
                        ref.destination_reference_id);
                    const auto destination = destination_parent == m_tes4_world.reference_parent_by_id.end()
                        ? m_tes4_world.cells_by_id.end()
                        : m_tes4_world.cells_by_id.find(destination_parent->second);
                    if (destination != m_tes4_world.cells_by_id.end() && destination->second) {
                        const auto& target_cell = *destination->second;
                        const godot::Vector3 target_position(
                            ref.destination_position.x / 70.0f,
                            ref.destination_position.z / 70.0f,
                            -ref.destination_position.y / 70.0f);
                        const godot::Vector3 target_rotation(
                            ref.destination_rotation.x,
                            ref.destination_rotation.z,
                            -ref.destination_rotation.y);
                        body->set_meta("kagrenac_dest_cell", std_to_gd(target_cell.editor_id));
                        body->set_meta("kagrenac_dest_pos", target_position);
                        body->set_meta("kagrenac_dest_yaw", target_rotation.y);
                        body->set_meta("kagrenac_dest_interior", target_cell.is_interior);
                        body->set_meta("kagrenac_dest_grid_x", target_cell.grid_x);
                        body->set_meta("kagrenac_dest_grid_y", target_cell.grid_y);
                        body->set_meta("kagrenac_source_cell", std_to_gd(cell.editor_id));
                        body->set_meta("kagrenac_door_object_id", std_to_gd(ref.object_id));
                    }
                }
            }
            object_root->add_child(body);
            object_root->set_meta("kagrenac_collision", true);
            ++colliders;
        }
        if (marker) {
            object_root->set_meta("kagrenac_marker", true);
            object_root->set_visible(m_debug_mode);
        }
        cell_root->add_child(object_root);
        ++placed;
    }
    cell_root->set_meta("kagrenac_player_start_position", player_start);
    cell_root->set_meta("kagrenac_player_start_yaw", player_yaw);
    cell_root->set_meta("kagrenac_has_player_start", has_player_start);
    cell_root->set_meta("kagrenac_player_start_marker", std_to_gd(player_start_marker));
    if (register_for_unload && std::find(m_loaded_roots.begin(), m_loaded_roots.end(), cell_root) == m_loaded_roots.end())
        m_loaded_roots.push_back(cell_root);
    godot::UtilityFunctions::print("GodowindRuntime: built TES4 test cell ", std_to_gd(cell.editor_id),
        " placed=", placed, " rendered=", rendered, " colliders=", colliders,
        " start_marker=", has_player_start);
    m_last_error.clear();
    return cell_root;
}

} // namespace godowind
