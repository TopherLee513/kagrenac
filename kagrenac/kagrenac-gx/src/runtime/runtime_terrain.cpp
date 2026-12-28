#include "godowind/runtime.hpp"

#include <godot_cpp/core/memory.hpp>
#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/mesh.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/static_body3d.hpp>
#include <godot_cpp/classes/collision_shape3d.hpp>
#include <godot_cpp/classes/concave_polygon_shape3d.hpp>
#include <godot_cpp/classes/box_shape3d.hpp>
#include <godot_cpp/classes/omni_light3d.hpp>
#include <godot_cpp/classes/light3d.hpp>
#include <godot_cpp/classes/plane_mesh.hpp>
#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/standard_material3d.hpp>
#include <godot_cpp/classes/base_material3d.hpp>
#include <godot_cpp/classes/shader.hpp>
#include <godot_cpp/classes/shader_material.hpp>
#include <godot_cpp/classes/image_texture.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/rendering_server.hpp>
#include <godot_cpp/classes/texture2d_array.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/packed_color_array.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include <wraithguard/asset_builder.hpp>
#include <wraithguard/core/model_assets.hpp>
#include <wraithguard/core/tes4_environment.hpp>
#include <wraithguard/core/tes4_terrain.hpp>
#include <wraithguard/world_scale.hpp>

#include <sunder/dds_decoder.hpp>
#include <sunder/tga_decoder.hpp>
#include <sunder/terrain.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <limits>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

namespace godowind {
namespace {

godot::String std_to_gd(const std::string& value) {
    return godot::String::utf8(value.c_str());
}



std::string lower_copy(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}



void report_load_progress(godowind::GodowindRuntime* runtime,
                          const std::string& phase,
                          const std::string& item,
                          int current,
                          int total) {
    if (!runtime) return;
    runtime->emit_signal("load_progress", std_to_gd(phase), std_to_gd(item), current, total);
    // Streaming builds Godot objects on the main thread. Force occasional
    // redraws so the loading overlay can show progress during large CELL loads.
    if (current == 1 || current == total || current % 8 == 0) {
        if (auto* rendering_server = godot::RenderingServer::get_singleton())
            rendering_server->force_draw();
    }
}



void attach_cell_metadata(godot::Node3D* node, const keening::tes3::CellRecord& cell,
                          const keening::tes3::WorldData& world) {
    node->set_meta("kagrenac_cell", std_to_gd(cell.editor_id));
    node->set_meta("kagrenac_interior", cell.is_interior);
    node->set_meta("kagrenac_grid_x", cell.grid_x);
    node->set_meta("kagrenac_grid_y", cell.grid_y);
    node->set_meta("tes3_region", std_to_gd(cell.region));
    node->set_meta("tes3_cell_flags", static_cast<int64_t>(cell.flags));
    node->set_meta("tes3_illegal_to_sleep", cell.illegal_to_sleep);
    node->set_meta("tes3_behave_like_exterior", cell.behave_like_exterior);
    node->set_meta("tes3_reference_count", static_cast<int64_t>(cell.reference_count));
    node->set_meta("tes3_has_reference_count", cell.has_reference_count);
    node->set_meta("tes3_nam9", static_cast<int64_t>(cell.nam9));
    node->set_meta("tes3_map_color", static_cast<int64_t>(cell.map_color));
    node->set_meta("tes3_has_map_color", cell.has_map_color);
    node->set_meta("tes3_has_water", cell.has_water || cell.has_water_height);
    node->set_meta("tes3_cell_water_flag", cell.has_water);
    node->set_meta("tes3_water_height", cell.water_height);
    node->set_meta("tes3_has_water_height", cell.has_water_height);
    node->set_meta("tes3_ambient_color", static_cast<int64_t>(cell.ambient_color));
    node->set_meta("tes3_sunlight_color", static_cast<int64_t>(cell.sunlight_color));
    node->set_meta("tes3_fog_color", static_cast<int64_t>(cell.fog_color));
    node->set_meta("tes3_fog_density", cell.fog_density);
    node->set_meta("tes3_has_ambient", cell.has_ambient);
    godot::PackedStringArray dialogue_ids;
    for (const auto& dialogue_id : cell.dialogue_list)
        dialogue_ids.push_back(std_to_gd(dialogue_id));
    node->set_meta("tes3_dialogue_ids", dialogue_ids);

    for (const auto& region : world.regions) {
        if (lower_copy(region.editor_id) != lower_copy(cell.region)) continue;
        node->set_meta("tes3_region_name", std_to_gd(region.display_name));
        node->set_meta("tes3_region_temperature", region.climate_temperature);
        node->set_meta("tes3_region_humidity", region.climate_humidity);
        node->set_meta("tes3_region_cloudiness", region.climate_cloudiness);
        godot::PackedByteArray chances;
        for (const auto chance : region.weather_chances) chances.push_back(chance);
        node->set_meta("tes3_weather_chances", chances);
        godot::PackedStringArray region_sounds;
        for (const auto& sound_id : region.sounds) region_sounds.push_back(std_to_gd(sound_id));
        node->set_meta("tes3_region_sounds", region_sounds);
        godot::PackedByteArray region_sound_chances;
        for (const auto chance : region.sound_chances) region_sound_chances.push_back(chance);
        node->set_meta("tes3_region_sound_chances", region_sound_chances);
        godot::PackedStringArray weather_ids;
        for (const auto& weather_id : region.weather_list) weather_ids.push_back(std_to_gd(weather_id));
        node->set_meta("tes3_weather_ids", weather_ids);
        break;
    }
}



godot::Ref<godot::Shader> land_blend_shader(godot::Ref<godot::Shader>& shader) {
    if (shader.is_valid()) return shader;
    if (auto* loader = godot::ResourceLoader::get_singleton()) {
        godot::Ref<godot::Shader> project_shader = loader->load(
            "res://shaders/terrain_blend.gdshader");
        if (project_shader.is_valid()) {
            shader = project_shader;
            return shader;
        }
        godot::UtilityFunctions::push_warning(
            "GodowindRuntime: could not load res://shaders/terrain_blend.gdshader; using built-in terrain shader");
    }
    shader.instantiate();
    shader->set_code(
        "shader_type spatial;\n"
        "render_mode unshaded, cull_back, depth_draw_opaque;\n"
        "uniform sampler2DArray land_textures : source_color, repeat_enable, filter_linear_mipmap;\n"
        "varying vec4 v_weights;\n"
        "varying flat vec4 v_layers;\n"
        "varying vec3 v_baked;\n"
        "void vertex() {\n"
        "    v_weights = CUSTOM0;\n"
        "    v_layers = CUSTOM1;\n"
        "    v_baked = COLOR.rgb;\n"
        "}\n"
        "void fragment() {\n"
        "    vec3 col = texture(land_textures, vec3(UV, v_layers.r)).rgb * v_weights.r;\n"
        "    col += texture(land_textures, vec3(UV, v_layers.g)).rgb * v_weights.g;\n"
        "    col += texture(land_textures, vec3(UV, v_layers.b)).rgb * v_weights.b;\n"
        "    col += texture(land_textures, vec3(UV, v_layers.a)).rgb * v_weights.a;\n"
        "    vec3 light = clamp(v_baked * 1.45, vec3(0.42), vec3(1.0));\n"
        "    ALBEDO = col * light;\n"
        "}\n");
    return shader;
}



godot::Ref<godot::Image> image_texture_from_bytes(const std::vector<uint8_t>& bytes, const std::string& hint) {
    if (bytes.empty()) return {};
    godot::Ref<godot::Image> image;
    if (sunder::is_dds(bytes)) {
        int width = 0;
        int height = 0;
        int channels = 0;
        std::vector<uint8_t> rgba;
        if (!sunder::decode_dds(bytes, width, height, channels, rgba) || rgba.empty()) return {};
        godot::PackedByteArray packed;
        packed.resize(static_cast<int64_t>(rgba.size()));
        std::memcpy(packed.ptrw(), rgba.data(), rgba.size());
        image = godot::Image::create_from_data(width, height, false, godot::Image::FORMAT_RGBA8, packed);
    } else {
        godot::PackedByteArray packed;
        packed.resize(static_cast<int64_t>(bytes.size()));
        std::memcpy(packed.ptrw(), bytes.data(), bytes.size());
        image.instantiate();
        const std::string hint_low = lower_copy(hint);
        godot::Error result = godot::ERR_FILE_UNRECOGNIZED;
        if (hint_low.ends_with(".png")) result = image->load_png_from_buffer(packed);
        else if (hint_low.ends_with(".jpg") || hint_low.ends_with(".jpeg")) result = image->load_jpg_from_buffer(packed);
        else if (hint_low.ends_with(".bmp")) result = image->load_bmp_from_buffer(packed);
        else result = image->load_tga_from_buffer(packed);
        if (result != godot::OK && image->load_png_from_buffer(packed) != godot::OK) return {};
    }
    if (!image.is_valid() || image->is_empty()) return {};
    if (image->get_format() != godot::Image::FORMAT_RGBA8)
        image->convert(godot::Image::FORMAT_RGBA8);
    return image;
}



} // namespace

godot::Node3D* GodowindRuntime::load_tes4_terrain(
    keening::tes4::FormID worldspace_id, int grid_x, int grid_y,
    godot::Node3D* parent, int lod_step) {
    const std::string key = std::to_string(grid_x) + "_" + std::to_string(grid_y);
    const auto found = m_tes4_world.lands_by_world_grid.find(
        std::to_string(worldspace_id) + ":" + key);
    if (found == m_tes4_world.lands_by_world_grid.end() || !found->second) {
        m_last_error = "TES4 LAND not found: worldspace " + std::to_string(worldspace_id) + " grid " + key;
        return nullptr;
    }
    const auto& land = *found->second;
    wraithguard::tes4::CellTerrain portable_terrain;
    const auto cell_for_land = m_tes4_world.cells_by_id.find(land.cell_id);
    if (cell_for_land != m_tes4_world.cells_by_id.end() && cell_for_land->second)
        portable_terrain = wraithguard::tes4::resolve_cell_terrain(m_tes4_world, *cell_for_land->second);
    const bool has_portable_terrain = portable_terrain.land_id == land.form_id;
    const bool has_portable_mesh = has_portable_terrain &&
        portable_terrain.mesh.status == wraithguard::tes4::TerrainMeshStatus::Ready;
    constexpr int side = keening::tes4::LAND_SIZE;
    constexpr int count = side * side;
    constexpr int half = (side - 1) / 2;
    constexpr float scale = 1.0f / 70.0f;
    constexpr float cell_units = 4096.0f;
    if (land.heightmap.size() != count) {
        m_last_error = "TES4 LAND has invalid 33x33 heightmap: " + key;
        return nullptr;
    }
    lod_step = lod_step == 2 || lod_step == 4 ? lod_step : 1;

    godot::PackedVector3Array vertices, normals;
    godot::PackedColorArray colors;
    vertices.resize(count);
    normals.resize(count);
    if (land.has_colors && land.colors.size() >= count * 3) colors.resize(count);
    const float cell_step = cell_units * scale / static_cast<float>(side - 1);
    const float source_origin_x = static_cast<float>(grid_x) * wraithguard::tes4::land_cell_size;
    const float source_origin_y = static_cast<float>(grid_y) * wraithguard::tes4::land_cell_size;
    for (int z = 0; z < side; ++z) for (int x = 0; x < side; ++x) {
        const int i = z * side + x;
        if (has_portable_mesh) {
            const auto& source = portable_terrain.mesh.vertices[static_cast<size_t>(i)];
            vertices.set(i, godot::Vector3(
                (source.x - source_origin_x) * scale,
                source.z * scale,
                -(source.y - source_origin_y) * scale));
        } else {
            vertices.set(i, godot::Vector3(
                x * cell_step,
                land.heightmap[static_cast<size_t>(i)] * scale,
                -z * cell_step));
        }
        if (land.has_normals && land.normals.size() >= count * 3) {
            const size_t n = static_cast<size_t>(i) * 3;
            godot::Vector3 normal(
                static_cast<float>(static_cast<int8_t>(land.normals[n])) / 127.0f,
                static_cast<float>(static_cast<int8_t>(land.normals[n + 2])) / 127.0f,
                -static_cast<float>(static_cast<int8_t>(land.normals[n + 1])) / 127.0f);
            normals.set(i, normal.length_squared() > 0.0001f ? normal.normalized() : godot::Vector3(0, 1, 0));
        } else {
            const int xl = std::max(0, x - 1), xr = std::min(side - 1, x + 1);
            const int zn = std::max(0, z - 1), zf = std::min(side - 1, z + 1);
            const float dx = (land.heightmap[static_cast<size_t>(z * side + xr)] - land.heightmap[static_cast<size_t>(z * side + xl)]) / (xr - xl);
            const float dz = (land.heightmap[static_cast<size_t>(zf * side + x)] - land.heightmap[static_cast<size_t>(zn * side + x)]) / (zf - zn);
            normals.set(i, godot::Vector3(-dx * scale, cell_step, dz * scale).normalized());
        }
        if (!colors.is_empty()) {
            const size_t c = static_cast<size_t>(i) * 3;
            colors.set(i, godot::Color(land.colors[c] / 255.0f, land.colors[c + 1] / 255.0f, land.colors[c + 2] / 255.0f));
        }
    }

    godot::Ref<godot::ArrayMesh> mesh;
    mesh.instantiate();
    const auto texture_path_for = [&](keening::tes4::FormID texture_id) {
        if (has_portable_terrain) {
            const auto binding = portable_terrain.terrain_textures.find(texture_id);
            if (binding != portable_terrain.terrain_textures.end() &&
                !binding->second.texture_paths.empty())
                return binding->second.texture_paths.front();
        }
        std::string texture_path;
        for (const auto& ltex : m_tes4_world.ltex) {
            if (ltex.form_id != texture_id) continue;
            texture_path = ltex.texture_path;
            if (ltex.texture_set_id != 0) {
                const auto texture_set = std::find_if(m_tes4_world.texture_sets.begin(), m_tes4_world.texture_sets.end(),
                    [&](const auto& item) { return item.form_id == ltex.texture_set_id; });
                if (texture_set != m_tes4_world.texture_sets.end() && !texture_set->texture_paths.empty())
                    texture_path = texture_set->texture_paths.front();
            }
            break;
        }
        if (texture_path.empty()) return texture_path;
        if (texture_path.find_first_of("/\\") == std::string::npos)
            texture_path = "textures/landscape/" + texture_path;
        return texture_path;
    };

    std::array<wraithguard::tes4::TerrainQuadrantBlend, 4> quadrant_blends =
        portable_terrain.quadrant_blends;
    std::set<keening::tes4::FormID> texture_ids;
    for (uint8_t quadrant = 0; quadrant < quadrant_blends.size(); ++quadrant) {
        if (!has_portable_terrain)
            quadrant_blends[quadrant] = wraithguard::tes4::resolve_land_quadrant_blend(land, quadrant);
        const auto& blend = quadrant_blends[quadrant];
        if (blend.invalid_vertex_indices != 0 || blend.truncated_vertex_layers != 0) {
            godot::UtilityFunctions::push_warning("GodowindRuntime: LAND ", std_to_gd(key),
                " quadrant ", quadrant, " has invalid alpha indices=", blend.invalid_vertex_indices,
                " truncated texture weights=", blend.truncated_vertex_layers);
        }
        for (const auto& vertex : blend.vertices)
            for (const auto& layer : vertex.layers)
                if (layer.texture_id != 0 && layer.weight > 0.0f) texture_ids.insert(layer.texture_id);
    }

    constexpr int layer_size = 256;
    godot::TypedArray<godot::Image> image_layers;
    std::map<keening::tes4::FormID, float> texture_slot;
    int slot = 0;
    for (const auto texture_id : texture_ids) {
        auto image = load_asset_image(std_to_gd(texture_path_for(texture_id)));
        godot::Ref<godot::Image> prepared;
        if (image.is_valid()) prepared = image->duplicate();
        if (!prepared.is_valid() || prepared->is_empty()) {
            prepared = godot::Image::create(layer_size, layer_size, false, godot::Image::FORMAT_RGBA8);
            prepared->fill(godot::Color(0.42f, 0.38f, 0.30f));
            godot::UtilityFunctions::push_warning("GodowindRuntime: missing LAND texture ",
                std_to_gd(texture_path_for(texture_id)), " (FormID ", static_cast<int64_t>(texture_id), ")");
        } else {
            if (prepared->get_format() != godot::Image::FORMAT_RGBA8)
                prepared->convert(godot::Image::FORMAT_RGBA8);
            if (prepared->get_width() != layer_size || prepared->get_height() != layer_size)
                prepared->resize(layer_size, layer_size, godot::Image::INTERPOLATE_LANCZOS);
        }
        prepared->generate_mipmaps();
        image_layers.push_back(prepared);
        texture_slot.emplace(texture_id, static_cast<float>(slot++));
    }
    if (image_layers.is_empty()) {
        auto fallback = godot::Image::create(layer_size, layer_size, false, godot::Image::FORMAT_RGBA8);
        fallback->fill(godot::Color(0.42f, 0.38f, 0.30f));
        fallback->generate_mipmaps();
        image_layers.push_back(fallback);
    }
    godot::Ref<godot::Texture2DArray> texture_array;
    texture_array.instantiate();
    const bool textures_ready = texture_array->create_from_images(image_layers) == godot::OK;
    if (!m_land_shader.is_valid()) {
        if (auto* loader = godot::ResourceLoader::get_singleton())
            m_land_shader = loader->load("res://shaders/terrain_blend.gdshader");
    }
    if (!m_land_shader.is_valid()) {
        m_last_error = "Could not load terrain blend shader";
        return nullptr;
    }
    godot::Ref<godot::ShaderMaterial> material;
    material.instantiate();
    material->set_shader(m_land_shader);
    if (textures_ready) material->set_shader_parameter("land_textures", texture_array);

    for (int quadrant = 0; quadrant < 4; ++quadrant) {
        const int qx = quadrant % 2;
        const int qz = quadrant < 2 ? 16 : 0; // BTXT: bottom-left, bottom-right, top-left, top-right.
        std::vector<int32_t> indices;
        const int x0 = qx * half, x1 = x0 + half, z0 = qz, z1 = qz + half;
        const auto add_quad = [&](int x, int z, int nx, int nz) {
            const int a = z * side + x, b = z * side + nx;
            const int c = nz * side + x, d = nz * side + nx;
            indices.insert(indices.end(), {a, b, c, b, d, c});
        };
        for (int z = z0; z < z1; ++z) for (int x = x0; x < x1; ++x) {
            const bool edge_band = x < x0 + lod_step || x >= x1 - lod_step ||
                                   z < z0 + lod_step || z >= z1 - lod_step;
            if (lod_step == 1 || edge_band) add_quad(x, z, x + 1, z + 1);
        }
        if (lod_step > 1) {
            for (int z = z0 + lod_step; z < z1 - lod_step; z += lod_step)
                for (int x = x0 + lod_step; x < x1 - lod_step; x += lod_step)
                    add_quad(x, z, std::min(x + lod_step, x1 - lod_step),
                             std::min(z + lod_step, z1 - lod_step));
        }
        godot::PackedInt32Array packed_indices;
        packed_indices.resize(static_cast<int64_t>(indices.size()));
        for (size_t i = 0; i < indices.size(); ++i) packed_indices.set(static_cast<int64_t>(i), indices[i]);
        godot::PackedVector2Array uvs;
        uvs.resize(count);
        for (int z = 0; z < side; ++z) for (int x = 0; x < side; ++x)
            uvs.set(z * side + x, godot::Vector2(static_cast<float>(x - qx * half) / half,
                static_cast<float>(z - qz) / half));
        godot::Array arrays;
        arrays.resize(godot::Mesh::ARRAY_MAX);
        godot::PackedFloat32Array weights_a;
        godot::PackedFloat32Array weights_b;
        godot::PackedFloat32Array layer_ids_a;
        godot::PackedFloat32Array layer_ids_b;
        godot::PackedVector2Array ninth_layer_data;
        weights_a.resize(count * 4);
        weights_b.resize(count * 4);
        layer_ids_a.resize(count * 4);
        layer_ids_b.resize(count * 4);
        ninth_layer_data.resize(count);
        const auto& blend = quadrant_blends[static_cast<size_t>(quadrant)];
        const int quadrant_x = qx * half;
        for (int z = 0; z < side; ++z) for (int x = 0; x < side; ++x) {
            const int vertex_index = z * side + x;
            const int local_x = x - quadrant_x;
            const int local_y = z - qz;
            std::array<wraithguard::tes4::TerrainTextureWeight,
                wraithguard::tes4::land_max_vertex_layers> vertex_layers{};
            if (local_x >= 0 && local_x <= half && local_y >= 0 && local_y <= half) {
                const auto local_index = static_cast<size_t>(local_y * 17 + local_x);
                vertex_layers = blend.vertices[local_index].layers;
            }
            float total = 0.0f;
            for (const auto& layer : vertex_layers) total += layer.weight;
            if (total <= 0.0001f) {
                weights_a.set(vertex_index * 4, 1.0f);
                layer_ids_a.set(vertex_index * 4, 0.0f);
                ninth_layer_data.set(vertex_index, godot::Vector2());
                continue;
            }
            for (size_t i = 0; i < vertex_layers.size(); ++i) {
                const auto& layer = vertex_layers[i];
                const auto found_slot = texture_slot.find(layer.texture_id);
                const float texture_layer =
                    found_slot == texture_slot.end() ? 0.0f : found_slot->second;
                if (i == 8) {
                    ninth_layer_data.set(vertex_index,
                        godot::Vector2(layer.weight / total, texture_layer));
                    continue;
                }
                auto& weight_channel = i < 4 ? weights_a : weights_b;
                auto& layer_channel = i < 4 ? layer_ids_a : layer_ids_b;
                const auto channel_index = vertex_index * 4 + static_cast<int64_t>(i % 4);
                weight_channel.set(channel_index, layer.weight / total);
                layer_channel.set(channel_index, texture_layer);
            }
        }
        arrays[godot::Mesh::ARRAY_VERTEX] = vertices;
        arrays[godot::Mesh::ARRAY_NORMAL] = normals;
        arrays[godot::Mesh::ARRAY_TEX_UV] = uvs;
        arrays[godot::Mesh::ARRAY_INDEX] = packed_indices;
        arrays[godot::Mesh::ARRAY_CUSTOM0] = weights_a;
        arrays[godot::Mesh::ARRAY_CUSTOM1] = layer_ids_a;
        arrays[godot::Mesh::ARRAY_CUSTOM2] = weights_b;
        arrays[godot::Mesh::ARRAY_CUSTOM3] = layer_ids_b;
        arrays[godot::Mesh::ARRAY_TEX_UV2] = ninth_layer_data;
        if (!colors.is_empty()) arrays[godot::Mesh::ARRAY_COLOR] = colors;
        const uint64_t custom_flags =
            (static_cast<uint64_t>(godot::Mesh::ARRAY_CUSTOM_RGBA_FLOAT) << godot::Mesh::ARRAY_FORMAT_CUSTOM0_SHIFT) |
            (static_cast<uint64_t>(godot::Mesh::ARRAY_CUSTOM_RGBA_FLOAT) << godot::Mesh::ARRAY_FORMAT_CUSTOM1_SHIFT) |
            (static_cast<uint64_t>(godot::Mesh::ARRAY_CUSTOM_RGBA_FLOAT) << godot::Mesh::ARRAY_FORMAT_CUSTOM2_SHIFT) |
            (static_cast<uint64_t>(godot::Mesh::ARRAY_CUSTOM_RGBA_FLOAT) << godot::Mesh::ARRAY_FORMAT_CUSTOM3_SHIFT);
        mesh->add_surface_from_arrays(godot::Mesh::PRIMITIVE_TRIANGLES, arrays, {}, {},
            static_cast<godot::BitField<godot::Mesh::ArrayFormat>>(custom_flags));
        mesh->surface_set_material(quadrant, material);
    }

    auto* root = memnew(godot::Node3D);
    root->set_name(std_to_gd("TES4_Terrain_" + key));
    root->set_position(godot::Vector3(grid_x * cell_units * scale, 0, -grid_y * cell_units * scale));
    root->set_meta("kagrenac_grid_x", grid_x);
    root->set_meta("kagrenac_grid_y", grid_y);
    root->set_meta("tes4_worldspace_id", static_cast<int64_t>(worldspace_id));
    root->set_meta("tes4_lod_step", lod_step);
    auto* visual = memnew(godot::MeshInstance3D);
    visual->set_name("Landscape");
    visual->set_mesh(mesh);
    root->add_child(visual);
    auto* body = memnew(godot::StaticBody3D);
    body->set_name("TerrainCollision");
    auto* shape = memnew(godot::CollisionShape3D);
    shape->set_shape(mesh->create_trimesh_shape());
    body->add_child(shape);
    root->add_child(body);
    const auto cell_it = m_tes4_world.cells_by_id.find(land.cell_id);
    if (cell_it != m_tes4_world.cells_by_id.end() && cell_it->second && !cell_it->second->is_interior) {
        const auto& cell = *cell_it->second;
        if (cell.has_water) {
            godot::Ref<godot::PlaneMesh> water_mesh;
            water_mesh.instantiate();
            water_mesh->set_size(godot::Vector2(cell_units * scale, cell_units * scale));
            godot::Ref<godot::StandardMaterial3D> water_material;
            water_material.instantiate();
            godot::Color water_color(0.12f, 0.28f, 0.34f, 0.72f);
            float water_roughness = 0.24f;
            if (const auto surface = wraithguard::tes4::resolve_water_surface(
                    m_tes4_world, cell.water_type_id);
                surface && surface->has_visual_data) {
                const auto& shallow = surface->shallow_color;
                water_color = godot::Color(shallow.r, shallow.g, shallow.b,
                    surface->opacity * shallow.a);
                const float shininess = std::max(0.0f, surface->surface_properties[1]);
                water_roughness = 1.0f / (1.0f + shininess);
            }
            water_material->set_albedo(water_color);
            water_material->set_transparency(godot::BaseMaterial3D::TRANSPARENCY_ALPHA);
            water_material->set_roughness(water_roughness);
            water_mesh->set_material(water_material);
            auto* water = memnew(godot::MeshInstance3D);
            water->set_name("CELL_Water");
            water->set_mesh(water_mesh);
            water->set_position(godot::Vector3(cell_units * scale * 0.5f, cell.water_height * scale, -cell_units * scale * 0.5f));
            water->set_meta("tes4_water_height", cell.water_height);
            root->add_child(water);
        }
        if (auto* cell_root = load_tes4_cell_record_into(*cell_it->second, root, false))
            cell_root->set_position(-root->get_position());
    }
    if (!parent) parent = this;
    parent->add_child(root);
    m_terrain_roots.push_back(root);
    m_last_error.clear();
    return root;
}

keening::tes4::FormID GodowindRuntime::find_terrain_worldspace(int grid_x, int grid_y) const {
    using FormID = keening::tes4::FormID;
    const FormID fallback = !m_tes4_world.worldspaces.empty()
        ? m_tes4_world.worldspaces.front().form_id
        : (!m_tes4_world.lands.empty() ? m_tes4_world.lands.front().worldspace_id : 0);
    std::map<FormID, size_t> land_counts;
    for (const auto& land : m_tes4_world.lands) ++land_counts[land.worldspace_id];

    FormID best = 0;
    size_t best_land_count = 0;
    for (const auto& land : m_tes4_world.lands) {
        if (land.grid_x != grid_x || land.grid_y != grid_y) continue;
        const size_t count = land_counts[land.worldspace_id];
        if (best == 0 || count > best_land_count ||
            (count == best_land_count && land.worldspace_id == fallback)) {
            best = land.worldspace_id;
            best_land_count = count;
        }
    }
    return best != 0 ? best : fallback;
}


godot::Node3D* GodowindRuntime::load_terrain(int grid_x, int grid_y, godot::Node3D* parent) {
    if (!m_world_loaded) { m_last_error = "No plugin loaded"; return nullptr; }
    if (m_game_id == "tes4" || m_game_id == "fo3" || m_game_id == "fnv") {
        const keening::tes4::FormID worldspace_id = find_terrain_worldspace(grid_x, grid_y);
        return load_tes4_terrain(worldspace_id, grid_x, grid_y, parent);
    }
    const auto* land = find_land(grid_x, grid_y);
    if (!land) {
        const std::string cell_id = std::to_string(grid_x) + "_" + std::to_string(grid_y);
        if (find_cell(cell_id)) {
            auto* root = memnew(godot::Node3D);
            root->set_name(std_to_gd("Terrain_" + cell_id));
            root->set_meta("kagrenac_grid_x", grid_x);
            root->set_meta("kagrenac_grid_y", grid_y);
            if (const auto* cell = find_cell(cell_id)) attach_cell_metadata(root, *cell, m_world);
            if (!parent) parent = this;
            if (godot::Node3D* cell_root = load_cell_into(std_to_gd(cell_id), root)) {
                if (!m_loaded_roots.empty() && m_loaded_roots.back() == cell_root)
                    m_loaded_roots.pop_back();
                parent->add_child(root);
                m_terrain_roots.push_back(root);
                return root;
            }
            root->queue_free();
        }
        m_last_error = "LAND/CELL not found: " + cell_id;
        return nullptr;
    }

    std::vector<float> heights = land->heightmap;
    if (heights.empty() && !land->heights.empty()) {
        if (!sunder::terrain::TerrainProcessor::decompress_vhgt(land->heights, land->height_offset, heights, 8.0f)) {
            m_last_error = "Failed to decode VHGT for LAND " + land->grid_key(); return nullptr;
        }
    }
    // LAND records without VHGT are valid in practice (notably ocean-floor
    // and partially authored cells). Keep the cell renderable instead of
    // dropping it; the canonical Morrowind terrain fallback is a flat floor.
    if (heights.empty() && !land->has_heights) heights.assign(65u * 65u, -512.0f);
    if (heights.size() != 65u * 65u) { m_last_error = "LAND has invalid 65x65 heightmap: " + land->grid_key(); return nullptr; }

    auto* root = memnew(godot::Node3D);
    root->set_name(std_to_gd("Terrain_" + land->grid_key()));
    root->set_meta("kagrenac_grid_x", grid_x);
    root->set_meta("kagrenac_grid_y", grid_y);
    if (const auto* cell = find_cell(std::to_string(grid_x) + "_" + std::to_string(grid_y));
        cell) {
        attach_cell_metadata(root, *cell, m_world);
    }
    const auto* exterior_cell = find_cell(std::to_string(grid_x) + "_" + std::to_string(grid_y));
    const bool terrain_below_water = exterior_cell &&
        (exterior_cell->has_water || exterior_cell->has_water_height) &&
        std::any_of(heights.begin(), heights.end(), [&](float height) {
            return height < exterior_cell->water_height;
        });
    if (terrain_below_water) {
        godot::Ref<godot::PlaneMesh> water_mesh;
        water_mesh.instantiate();
        water_mesh->set_size(godot::Vector2(wraithguard::godot_cell_size, wraithguard::godot_cell_size));
        godot::Ref<godot::StandardMaterial3D> water_material;
        water_material.instantiate();
        water_material->set_albedo(godot::Color(0.12, 0.28, 0.34, 0.72));
        water_material->set_transparency(godot::BaseMaterial3D::TRANSPARENCY_ALPHA);
        water_material->set_roughness(0.22f);
        water_mesh->set_material(water_material);
        auto* water = memnew(godot::MeshInstance3D);
        water->set_name("CELL_Water");
        water->set_mesh(water_mesh);
        water->set_position(godot::Vector3(
            (grid_x + 0.5f) * wraithguard::godot_cell_size,
            wraithguard::to_godot(exterior_cell->water_height),
            -(grid_y + 0.5f) * wraithguard::godot_cell_size));
        water->set_meta("tes3_water_height", exterior_cell->water_height);
        root->add_child(water);
    }

    const bool have_vnml = land->has_normals && land->normals.size() >= 65u * 65u * 3u;
    const bool have_color = land->has_colors && land->colors.size() >= 65u * 65u * 3u;
    godot::PackedVector3Array vertices;
    godot::PackedVector3Array normals;
    godot::PackedVector2Array uvs;
    godot::PackedColorArray colors;
    vertices.resize(65 * 65);
    normals.resize(65 * 65);
    uvs.resize(65 * 65);
    if (have_color) colors.resize(65 * 65);
    for (int z = 0; z < 65; ++z) for (int x = 0; x < 65; ++x) {
        const int i = z * 65 + x;
        // Morrowind is Z-up and Y-north. Godot is Y-up, and north becomes -Z,
        // which reverses triangle winding unless the indices are flipped below.
        const float wx = (grid_x * wraithguard::tes3_cell_size + x * wraithguard::tes3_land_step) * wraithguard::tes3_to_godot;
        const float wz = -(grid_y * wraithguard::tes3_cell_size + z * wraithguard::tes3_land_step) * wraithguard::tes3_to_godot;
        vertices.set(i, godot::Vector3(wx, heights[static_cast<size_t>(i)] * wraithguard::tes3_to_godot, wz));
        // One LTEX square covers a 4x4 quad. Integer edges repeat as the next tile's 0.
        uvs.set(i, godot::Vector2(static_cast<float>(x) / 4.0f, static_cast<float>(z) / 4.0f));
        godot::Vector3 normal(0.0f, 1.0f, 0.0f);
        if (have_vnml) {
            const size_t n = static_cast<size_t>(i) * 3u;
            const float nx = static_cast<float>(land->normals[n]) / 127.0f;
            const float ny = static_cast<float>(land->normals[n + 1]) / 127.0f;
            const float nz = static_cast<float>(land->normals[n + 2]) / 127.0f;
            // VNML is Morrowind X east, Y north, Z up. North is -Z here, and the
            // triangle winding below faces +Y, so the up component stays positive.
            normal = godot::Vector3(nx, nz, -ny);
            if (normal.length_squared() < 0.0001f) normal = godot::Vector3(0.0f, 1.0f, 0.0f);
            else normal = normal.normalized();
        }
        normals.set(i, normal);
        if (have_color) {
            const size_t c = static_cast<size_t>(i) * 3u;
            colors.set(i, godot::Color(
                static_cast<float>(land->colors[c]) / 255.0f,
                static_cast<float>(land->colors[c + 1]) / 255.0f,
                static_cast<float>(land->colors[c + 2]) / 255.0f));
        }
    }
    if (!have_vnml) {
        for (int z = 0; z < 65; ++z) for (int x = 0; x < 65; ++x) {
            const int i = z * 65 + x;
            const int xl = std::max(0, x - 1);
            const int xr = std::min(64, x + 1);
            const int zd = std::max(0, z - 1);
            const int zu = std::min(64, z + 1);
            const float dyx = (heights[static_cast<size_t>(z * 65 + xr)] - heights[static_cast<size_t>(z * 65 + xl)]) * 0.5f;
            const float dyz = (heights[static_cast<size_t>(zu * 65 + x)] - heights[static_cast<size_t>(zd * 65 + x)]) * 0.5f;
            godot::Vector3 normal(-dyx, wraithguard::tes3_land_step, dyz);
            if (normal.length_squared() < 0.0001f) normal = godot::Vector3(0.0f, 1.0f, 0.0f);
            else normal = normal.normalized();
            normals.set(i, normal);
        }
    }
    // A vertex is a corner of up to four quads. Each quad has one LTEX, so the
    // vertex weight is how many of those quads use that texture. The shader
    // interpolates those weights, which is the blend across a texture edge.
    auto tex_at = [&](int quad_x, int quad_z) -> int {
        int cell_x = grid_x;
        int cell_z = grid_y;
        if (quad_x < 0) { quad_x += 64; --cell_x; }
        else if (quad_x >= 64) { quad_x -= 64; ++cell_x; }
        if (quad_z < 0) { quad_z += 64; --cell_z; }
        else if (quad_z >= 64) { quad_z -= 64; ++cell_z; }
        const keening::tes3::LandRecord* sample = (cell_x == grid_x && cell_z == grid_y)
            ? land : find_land(cell_x, cell_z);
        if (!sample) return -1;
        if (sample->texture_indices.size() != 16u * 16u) return 0;
        const int tx = quad_x / 4;
        const int ty = quad_z / 4;
        const size_t ti = ((ty / 4) * 4 + tx / 4) * 16 + (ty % 4) * 4 + tx % 4;
        return static_cast<int>(sample->texture_indices[ti]);
    };
    struct BlendSlot { int tex = -1; float weight = 0.0f; };
    std::vector<std::array<BlendSlot, 4>> blends(static_cast<size_t>(65 * 65));
    std::map<int, int> layer_of;
    auto note_layer = [&](int tex) {
        if (tex < 0) return;
        if (!layer_of.count(tex)) layer_of.emplace(tex, static_cast<int>(layer_of.size()));
    };
    for (int z = 0; z < 65; ++z) for (int x = 0; x < 65; ++x) {
        std::map<int, int> counts;
        auto add_quad = [&](int quad_x, int quad_z) {
            const int tex = tex_at(quad_x, quad_z);
            if (tex >= 0) ++counts[tex];
        };
        add_quad(x - 1, z - 1);
        add_quad(x, z - 1);
        add_quad(x - 1, z);
        add_quad(x, z);
        int total = 0;
        for (const auto& entry : counts) total += entry.second;
        auto& slots = blends[static_cast<size_t>(z * 65 + x)];
        int used = 0;
        if (total > 0) {
            for (const auto& entry : counts) {
                if (used >= 4) break;
                slots[static_cast<size_t>(used)].tex = entry.first;
                slots[static_cast<size_t>(used)].weight = static_cast<float>(entry.second) / static_cast<float>(total);
                note_layer(entry.first);
                ++used;
            }
        }
    }

    auto image_for = [&](int tex) -> godot::Ref<godot::Image> {
        std::string path;
        if (tex == 0) path = "textures/_land_default.dds";
        else if (tex > 0 && static_cast<size_t>(tex - 1) < m_world.ltex.size())
            path = m_world.ltex[static_cast<size_t>(tex - 1)].texture_path;
        if (path.empty()) return {};
        const std::string key = lower_copy(path);
        if (const auto it = m_land_texture_cache.find(key); it != m_land_texture_cache.end())
            return it->second;
        godot::Ref<godot::Image> image;
        auto bytes = take_prefetched_asset_bytes(path);
        if (bytes.empty()) {
            if (auto stream = open_asset_stream(path); stream && stream->good())
                bytes = stream->read_all();
        }
        if (!bytes.empty()) image = image_texture_from_bytes(bytes, path);
        if (image.is_valid()) m_land_texture_cache.emplace(key, image);
        return image;
    };

    constexpr int k_layer_size = 256;
    godot::TypedArray<godot::Image> layers;
    int missed = 0;
    godot::PackedStringArray terrain_diagnostics;
    std::vector<int> tex_by_layer(layer_of.size(), -1);
    for (const auto& entry : layer_of) tex_by_layer[static_cast<size_t>(entry.second)] = entry.first;
    for (int tex : tex_by_layer) {
        godot::Ref<godot::Image> image = image_for(tex);
        godot::Ref<godot::Image> layer;
        if (image.is_valid()) layer = image->duplicate();
        if (!layer.is_valid() || layer->is_empty()) {
            layer = godot::Image::create(k_layer_size, k_layer_size, false, godot::Image::FORMAT_RGBA8);
            layer->fill(godot::Color(0.42f, 0.38f, 0.30f));
            if (tex > 0) {
                ++missed;
                std::string diagnostic;
                if (static_cast<size_t>(tex - 1) < m_world.ltex.size()) {
                    const auto& ltex = m_world.ltex[static_cast<size_t>(tex - 1)];
                    diagnostic = "Terrain texture " + ltex.texture_path +
                        " (LTEX " + ltex.editor_id + ", cell " + std::to_string(grid_x) +
                        "_" + std::to_string(grid_y) + ")";
                } else {
                    diagnostic = "Unresolved plugin-local LTEX (cell " +
                        std::to_string(grid_x) + "_" + std::to_string(grid_y) + ")";
                }
                terrain_diagnostics.push_back(std_to_gd(diagnostic));
                godot::UtilityFunctions::push_warning("GodowindRuntime: missing ",
                                                      std_to_gd(diagnostic));
            }
        } else {
            if (layer->get_format() != godot::Image::FORMAT_RGBA8)
                layer->convert(godot::Image::FORMAT_RGBA8);
            if (layer->get_width() != k_layer_size || layer->get_height() != k_layer_size)
                layer->resize(k_layer_size, k_layer_size, godot::Image::INTERPOLATE_LANCZOS);
        }
        layer->generate_mipmaps();
        layers.push_back(layer);
    }
    if (layers.is_empty()) {
        godot::Ref<godot::Image> layer = godot::Image::create(k_layer_size, k_layer_size, false, godot::Image::FORMAT_RGBA8);
        layer->fill(godot::Color(0.42f, 0.38f, 0.30f));
        layer->generate_mipmaps();
        layers.push_back(layer);
    }
    godot::Ref<godot::Texture2DArray> array_tex;
    array_tex.instantiate();
    const godot::Error array_ok = array_tex->create_from_images(layers);

    if (!have_color) {
        colors.resize(65 * 65);
        colors.fill(godot::Color(1, 1, 1));
    }
    // Each quad gets its own four vertices. The four corners share one layer
    // assignment, so the texture index is not blended into a different layer.
    // UVs are local to that quad's 4x4 texture square.
    constexpr int k_quads = 64 * 64;
    godot::PackedVector3Array quad_vertices;
    godot::PackedVector3Array quad_normals;
    godot::PackedVector2Array quad_uvs;
    godot::PackedColorArray quad_colors;
    godot::PackedFloat32Array weights;
    godot::PackedFloat32Array layer_ids;
    godot::PackedInt32Array indices;
    quad_vertices.resize(k_quads * 4);
    quad_normals.resize(k_quads * 4);
    quad_uvs.resize(k_quads * 4);
    quad_colors.resize(k_quads * 4);
    weights.resize(k_quads * 16);
    layer_ids.resize(k_quads * 16);
    indices.resize(k_quads * 6);
    int vert = 0;
    int index_at = 0;
    for (int z = 0; z < 64; ++z) for (int x = 0; x < 64; ++x) {
        const int corners[4] = {
            z * 65 + x,
            z * 65 + x + 1,
            (z + 1) * 65 + x,
            (z + 1) * 65 + x + 1
        };
        struct TexWeight {
            int tex = -1;
            float rank = 0.0f;
            float corner[4] = {};
        };
        std::vector<TexWeight> used;
        for (int c = 0; c < 4; ++c) {
            for (const auto& slot : blends[static_cast<size_t>(corners[c])]) {
                if (slot.tex < 0 || slot.weight <= 0.0f) continue;
                auto it = std::find_if(used.begin(), used.end(), [&](const TexWeight& item) {
                    return item.tex == slot.tex;
                });
                if (it == used.end()) {
                    TexWeight item;
                    item.tex = slot.tex;
                    item.rank = slot.weight;
                    item.corner[c] = slot.weight;
                    used.push_back(item);
                } else {
                    it->rank += slot.weight;
                    it->corner[c] = slot.weight;
                }
            }
        }
        std::sort(used.begin(), used.end(), [](const TexWeight& a, const TexWeight& b) {
            return a.rank > b.rank;
        });
        if (used.size() > 4) used.resize(4);
        const int origin_x = (x / 4) * 4;
        const int origin_z = (z / 4) * 4;
        const int base = vert;
        for (int c = 0; c < 4; ++c) {
            const int src = corners[c];
            const int cx = x + ((c == 1 || c == 3) ? 1 : 0);
            const int cz = z + (c >= 2 ? 1 : 0);
            quad_vertices.set(vert, vertices[src]);
            quad_normals.set(vert, normals[src]);
            quad_colors.set(vert, colors[src]);
            quad_uvs.set(vert, godot::Vector2(
                static_cast<float>(cx - origin_x) / 4.0f,
                static_cast<float>(cz - origin_z) / 4.0f));
            float kept = 0.0f;
            for (const auto& item : used) kept += item.corner[c];
            const float scale = kept > 0.0001f ? 1.0f / kept : 0.0f;
            for (int s = 0; s < 4; ++s) {
                const float weight = (scale > 0.0f && s < static_cast<int>(used.size()))
                    ? used[static_cast<size_t>(s)].corner[c] * scale
                    : (s == 0 && scale == 0.0f ? 1.0f : 0.0f);
                weights.set(vert * 4 + s, weight);
                float layer = 0.0f;
                if (s < static_cast<int>(used.size())) {
                    const auto it = layer_of.find(used[static_cast<size_t>(s)].tex);
                    if (it != layer_of.end()) layer = static_cast<float>(it->second);
                }
                layer_ids.set(vert * 4 + s, layer);
            }
            ++vert;
        }
        indices.set(index_at++, base);
        indices.set(index_at++, base + 2);
        indices.set(index_at++, base + 1);
        indices.set(index_at++, base + 1);
        indices.set(index_at++, base + 2);
        indices.set(index_at++, base + 3);
    }

    godot::Ref<godot::ArrayMesh> mesh; mesh.instantiate();
    godot::Array arrays;
    arrays.resize(godot::Mesh::ARRAY_MAX);
    arrays[godot::Mesh::ARRAY_VERTEX] = quad_vertices;
    arrays[godot::Mesh::ARRAY_NORMAL] = quad_normals;
    arrays[godot::Mesh::ARRAY_TEX_UV] = quad_uvs;
    arrays[godot::Mesh::ARRAY_COLOR] = quad_colors;
    arrays[godot::Mesh::ARRAY_CUSTOM0] = weights;
    arrays[godot::Mesh::ARRAY_CUSTOM1] = layer_ids;
    arrays[godot::Mesh::ARRAY_INDEX] = indices;
    const uint64_t custom_flags =
        (static_cast<uint64_t>(godot::Mesh::ARRAY_CUSTOM_RGBA_FLOAT) << godot::Mesh::ARRAY_FORMAT_CUSTOM0_SHIFT) |
        (static_cast<uint64_t>(godot::Mesh::ARRAY_CUSTOM_RGBA_FLOAT) << godot::Mesh::ARRAY_FORMAT_CUSTOM1_SHIFT);
    mesh->add_surface_from_arrays(
        godot::Mesh::PRIMITIVE_TRIANGLES, arrays, {}, {},
        static_cast<godot::BitField<godot::Mesh::ArrayFormat>>(custom_flags));

    godot::Ref<godot::ShaderMaterial> material;
    material.instantiate();
    material->set_shader(land_blend_shader(m_land_shader));
    if (array_ok == godot::OK) material->set_shader_parameter("land_textures", array_tex);
    if (mesh->get_surface_count() > 0) mesh->surface_set_material(0, material);
    else m_last_error = "Godot rejected the terrain mesh arrays";
    godot::UtilityFunctions::print(
        "GodowindRuntime: terrain ", std_to_gd(land->grid_key()),
        " layers=", static_cast<int64_t>(layers.size()),
        " missed=", missed);

    auto* mi = memnew(godot::MeshInstance3D);
    mi->set_name("LAND"); mi->set_mesh(mesh);
    root->add_child(mi);
    root->set_meta("kagrenac_missing_assets", terrain_diagnostics);

    auto* body = memnew(godot::StaticBody3D);
    body->set_name("TerrainCollision");
    auto* shape_node = memnew(godot::CollisionShape3D);
    shape_node->set_meta("kagrenac_debug_collision", true);
    shape_node->set_visible(m_debug_mode);
    godot::Ref<godot::ConcavePolygonShape3D> shape; shape.instantiate();
    shape->set_faces(mesh->get_faces());
    shape_node->set_shape(shape); body->add_child(shape_node); root->add_child(body);

    if (!parent) parent = this;
    parent->add_child(root);
    const std::string cell_id = std::to_string(grid_x) + "_" + std::to_string(grid_y);
    if (find_cell(cell_id)) {
        if (godot::Node3D* cell_root = load_cell_into(std_to_gd(cell_id), root)) {
            if (!m_loaded_roots.empty() && m_loaded_roots.back() == cell_root)
                m_loaded_roots.pop_back();
        }
    }
    m_terrain_roots.push_back(root);
    return root;
}



int GodowindRuntime::load_terrain_region(int grid_x, int grid_y, int radius, godot::Node3D* parent) {
    if (!m_world_loaded) {
        m_last_error = "No terrain data loaded";
        return 0;
    }
    if (m_game_id == "tes4" || m_game_id == "fo3" || m_game_id == "fnv") {
        const keening::tes4::FormID worldspace_id = find_terrain_worldspace(grid_x, grid_y);
        return load_terrain_region_world(worldspace_id, grid_x, grid_y, radius, parent);
    }
    if (radius < 0) radius = 0;
    if (radius > 8) radius = 8;
    if (!parent) parent = this;
    const auto inside_region = [&](int x, int y) {
        return std::abs(x - grid_x) <= radius && std::abs(y - grid_y) <= radius;
    };
    for (auto it = m_terrain_roots.begin(); it != m_terrain_roots.end();) {
        godot::Node3D* root = *it;
        const bool has_grid = root && root->has_meta("kagrenac_grid_x") && root->has_meta("kagrenac_grid_y");
        const int root_x = has_grid ? static_cast<int>(root->get_meta("kagrenac_grid_x")) : 0;
        const int root_y = has_grid ? static_cast<int>(root->get_meta("kagrenac_grid_y")) : 0;
        if (root && has_grid && inside_region(root_x, root_y) && root->get_parent() == parent) {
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
    int tile_index = 0;
    const int tile_total = (radius * 2 + 1) * (radius * 2 + 1);
    for (int y = grid_y - radius; y <= grid_y + radius; ++y) {
        for (int x = grid_x - radius; x <= grid_x + radius; ++x) {
            report_load_progress(this, "Exterior CELL", std::to_string(x) + "_" + std::to_string(y),
                                 ++tile_index, tile_total);
            const bool already_loaded = std::any_of(m_terrain_roots.begin(), m_terrain_roots.end(),
                [&](const godot::Node3D* root) {
                    return root && static_cast<int>(root->get_meta("kagrenac_grid_x", 2147483647)) == x &&
                        static_cast<int>(root->get_meta("kagrenac_grid_y", 2147483647)) == y &&
                        root->get_parent() == parent;
                });
            if (already_loaded) {
                ++loaded;
                continue;
            }
            m_last_error.clear();
            if (load_terrain(x, y, parent)) ++loaded;
            else if (!m_last_error.empty()) saved_error = m_last_error;
        }
    }
    if (loaded == 0) {
        m_last_error = saved_error.empty()
            ? "No LAND records in range " + std::to_string(grid_x) + "_" + std::to_string(grid_y)
            : saved_error;
        return 0;
    }
    m_last_error.clear();
    return loaded;
}



void GodowindRuntime::unload_terrain() {
    for (auto* root : m_terrain_roots) {
        if (!root) continue;
        godot::Node* parent = root->get_parent();
        if (parent) parent->remove_child(root);
        root->queue_free();
    }
    m_terrain_roots.clear();
}

} // namespace godowind
