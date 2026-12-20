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

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <limits>
#include <map>
#include <set>
#include <string>
#include <unordered_map>

namespace godowind {
namespace {

godot::String std_to_gd(const std::string& value) {
    return godot::String::utf8(value.c_str());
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
    for (int z = 0; z < side; ++z) for (int x = 0; x < side; ++x) {
        const int i = z * side + x;
        vertices.set(i, godot::Vector3(x * cell_step, land.heightmap[static_cast<size_t>(i)] * scale, -z * cell_step));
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

    std::array<wraithguard::tes4::TerrainQuadrantBlend, 4> quadrant_blends;
    std::set<keening::tes4::FormID> texture_ids;
    for (uint8_t quadrant = 0; quadrant < quadrant_blends.size(); ++quadrant) {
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
        godot::PackedFloat32Array weights;
        godot::PackedFloat32Array layer_ids;
        weights.resize(count * 4);
        layer_ids.resize(count * 4);
        const auto& blend = quadrant_blends[static_cast<size_t>(quadrant)];
        const int quadrant_x = qx * half;
        for (int z = 0; z < side; ++z) for (int x = 0; x < side; ++x) {
            const int vertex_index = z * side + x;
            const int local_x = x - quadrant_x;
            const int local_y = z - qz;
            std::array<wraithguard::tes4::TerrainTextureWeight, 4> vertex_layers{};
            if (local_x >= 0 && local_x <= half && local_y >= 0 && local_y <= half) {
                const auto local_index = static_cast<size_t>(local_y * 17 + local_x);
                vertex_layers = blend.vertices[local_index].layers;
            }
            float total = 0.0f;
            for (const auto& layer : vertex_layers) total += layer.weight;
            if (total <= 0.0001f) {
                weights.set(vertex_index * 4, 1.0f);
                layer_ids.set(vertex_index * 4, 0.0f);
                continue;
            }
            for (size_t i = 0; i < vertex_layers.size(); ++i) {
                const auto& layer = vertex_layers[i];
                const auto found_slot = texture_slot.find(layer.texture_id);
                weights.set(vertex_index * 4 + static_cast<int64_t>(i), layer.weight / total);
                layer_ids.set(vertex_index * 4 + static_cast<int64_t>(i),
                    found_slot == texture_slot.end() ? 0.0f : found_slot->second);
            }
        }
        arrays[godot::Mesh::ARRAY_VERTEX] = vertices;
        arrays[godot::Mesh::ARRAY_NORMAL] = normals;
        arrays[godot::Mesh::ARRAY_TEX_UV] = uvs;
        arrays[godot::Mesh::ARRAY_INDEX] = packed_indices;
        arrays[godot::Mesh::ARRAY_CUSTOM0] = weights;
        arrays[godot::Mesh::ARRAY_CUSTOM1] = layer_ids;
        if (!colors.is_empty()) arrays[godot::Mesh::ARRAY_COLOR] = colors;
        const uint64_t custom_flags =
            (static_cast<uint64_t>(godot::Mesh::ARRAY_CUSTOM_RGBA_FLOAT) << godot::Mesh::ARRAY_FORMAT_CUSTOM0_SHIFT) |
            (static_cast<uint64_t>(godot::Mesh::ARRAY_CUSTOM_RGBA_FLOAT) << godot::Mesh::ARRAY_FORMAT_CUSTOM1_SHIFT);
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

} // namespace godowind
