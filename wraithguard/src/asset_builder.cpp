/**
 * @file wraithguard/src/asset_builder.cpp
 * @brief asset builder.
 */

#include "wraithguard/asset_builder.hpp"
#include <sunder/nif_converter.hpp>
#include <sunder/dds_decoder.hpp>
#include <sunder/world_scale.hpp>
#include <sunder/scene.hpp>
#include <sunder/scene_json.hpp>
#include <nlohmann/json.hpp>
#include <godot_cpp/classes/mesh.hpp>
#include <godot_cpp/classes/standard_material3d.hpp>
#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/image_texture.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/packed_vector2_array.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <cstring>
#include <cctype>
#include <unordered_set>
#include <functional>
#include <algorithm>

namespace wraithguard {

void AssetBuilder::_bind_methods() {
    godot::ClassDB::bind_method(godot::D_METHOD("build_nif", "path"), &AssetBuilder::build_nif);
    godot::ClassDB::bind_method(godot::D_METHOD("build_nif_bytes", "bytes", "name"), &AssetBuilder::build_nif_bytes);
    godot::ClassDB::bind_method(godot::D_METHOD("last_error"), &AssetBuilder::last_error);
    godot::ClassDB::bind_method(godot::D_METHOD("build_scene_json", "json_text"), &AssetBuilder::build_scene_json);
    godot::ClassDB::bind_method(godot::D_METHOD("build_scene_json_file", "path"), &AssetBuilder::build_scene_json_file);
}

godot::String AssetBuilder::last_error() const { return godot::String(m_last_error.c_str()); }

static godot::Transform3D scene_node_transform(const sunder::scene::Node& n) {
    godot::Quaternion q(n.rotation[0], n.rotation[1], n.rotation[2], n.rotation[3]);
    return godot::Transform3D(godot::Basis(q).scaled(godot::Vector3(n.scale, n.scale, n.scale)),
                              godot::Vector3(n.translation[0], n.translation[1], n.translation[2]));
}

// NIF/TES3 coordinates are Z-up. Godot is Y-up. Convert the completed NIF
// transform rather than trying to patch individual Euler angles. This also
// preserves nested NIF node transforms.
static godot::Transform3D nif_to_godot_transform(const godot::Transform3D& t) {
    const godot::Basis c(
        godot::Vector3(1, 0, 0),
        godot::Vector3(0, 0, -1),
        godot::Vector3(0, 1, 0));
    const godot::Transform3D convert(c, godot::Vector3());
    const godot::Transform3D inverse(c.inverse(), godot::Vector3());
    return convert * t * inverse;
}


static godot::Vector3 nif_to_godot_normal(const godot::Vector3& n) {
    return godot::Vector3(n.x, n.z, -n.y).normalized();
}

static std::string normalize_texture_key(std::string value) {
    for (char& c : value) {
        if (c == '\\') c = '/';
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    while (value.rfind("./", 0) == 0) value.erase(0, 2);
    return value;
}

static godot::Ref<godot::ArrayMesh> build_mesh(
    const sunder::scene::Scene& scene,
    std::string& error,
    const std::function<std::vector<uint8_t>(const std::string&)>& texture_loader = {}) {
    if (scene.meshes.empty()) { error = "Sunder scene contains no meshes"; return {}; }
    godot::Ref<godot::ArrayMesh> mesh;
    mesh.instantiate();

    std::vector<godot::Ref<godot::StandardMaterial3D>> materials;
    materials.resize(scene.materials.size());
    for (size_t i = 0; i < scene.materials.size(); ++i) {
        const auto& src = scene.materials[i];
        godot::Ref<godot::StandardMaterial3D> mat;
        mat.instantiate();
        mat->set_albedo(godot::Color(src.base_color[0], src.base_color[1], src.base_color[2], src.base_color[3]));
        mat->set_metallic(src.metallic);
        mat->set_roughness(src.roughness);
        mat->set_emission(godot::Color(src.emissive[0], src.emissive[1], src.emissive[2], 1.0f));
        mat->set_emission_energy_multiplier(1.0f);

        if (texture_loader && !src.base_color_texture.empty()) {
            const std::string texture_key = normalize_texture_key(src.base_color_texture);
            auto bytes = texture_loader(texture_key);
            if (!bytes.empty()) {
                godot::PackedByteArray packed;
                packed.resize(static_cast<int64_t>(bytes.size()));
                std::memcpy(packed.ptrw(), bytes.data(), bytes.size());
                godot::Ref<godot::Image> image;
                godot::Error e = godot::ERR_FILE_UNRECOGNIZED;
                if (texture_key.ends_with(".dds")) {
                    int width = 0, height = 0;
                    [[maybe_unused]] int channels = 0;
                    std::vector<uint8_t> rgba;
                    if (sunder::decode_dds(bytes, width, height, channels, rgba)) {
                        packed.resize(static_cast<int64_t>(rgba.size()));
                        std::memcpy(packed.ptrw(), rgba.data(), rgba.size());
                        image = godot::Image::create_from_data(
                            width, height, false, godot::Image::FORMAT_RGBA8, packed);
                        if (image.is_valid()) e = godot::OK;
                    }
                } else {
                    image.instantiate();
                    if (texture_key.ends_with(".tga")) e = image->load_tga_from_buffer(packed);
                    else if (texture_key.ends_with(".jpg") || texture_key.ends_with(".jpeg")) e = image->load_jpg_from_buffer(packed);
                    else if (texture_key.ends_with(".webp")) e = image->load_webp_from_buffer(packed);
                    else if (texture_key.ends_with(".png")) e = image->load_png_from_buffer(packed);
                }
                if (e == godot::OK) {
                    godot::Ref<godot::ImageTexture> tex = godot::ImageTexture::create_from_image(image);
                    if (tex.is_valid()) mat->set_texture(godot::BaseMaterial3D::TEXTURE_ALBEDO, tex);
                }
            }
        }
        materials[i] = mat;
    }

    // A NIF geometry block may be referenced by a hierarchy of nodes. Build
    // one Godot surface per node/mesh pair and apply the complete accumulated
    // transform. This is essential for interiors, furniture and animated
    // scene hierarchies; simply dumping raw geometry loses node transforms.
    std::vector<godot::Transform3D> globals(scene.nodes.size(), godot::Transform3D());
    std::vector<bool> computed(scene.nodes.size(), false);
    std::function<godot::Transform3D(int32_t)> global_for = [&](int32_t index) -> godot::Transform3D {
        if (index < 0 || static_cast<size_t>(index) >= scene.nodes.size()) return godot::Transform3D();
        if (computed[static_cast<size_t>(index)]) return globals[static_cast<size_t>(index)];
        const auto& node = scene.nodes[static_cast<size_t>(index)];
        godot::Transform3D t = scene_node_transform(node);
        // NIF scene children are stored as child indices. Find the parent
        // deterministically once; small NIF hierarchies make this inexpensive.
        int32_t parent = -1;
        for (size_t i = 0; i < scene.nodes.size() && parent < 0; ++i) {
            const auto& candidate = scene.nodes[i];
            if (std::find(candidate.children.begin(), candidate.children.end(), index) != candidate.children.end())
                parent = static_cast<int32_t>(i);
        }
        if (parent >= 0) t = global_for(parent) * t;
        globals[static_cast<size_t>(index)] = t;
        computed[static_cast<size_t>(index)] = true;
        return t;
    };

    auto add_surface = [&](const sunder::scene::Mesh& src, const godot::Transform3D& local) {
        if (src.positions.empty() || src.indices.empty()) return;
        godot::PackedVector3Array vertices;
        vertices.resize(static_cast<int>(src.positions.size() / 3));
        for (int i = 0; i < vertices.size(); ++i) {
            const godot::Vector3 p(src.positions[i*3], src.positions[i*3+1], src.positions[i*3+2]);
            vertices.set(i, nif_to_godot_transform(local).xform(p) * sunder::tes3_to_godot);
        }
        godot::PackedVector3Array normals;
        if (src.normals.size() == src.positions.size()) {
            normals.resize(vertices.size());
            const godot::Basis normal_basis = nif_to_godot_transform(local).basis.inverse().transposed();
            for (int i = 0; i < normals.size(); ++i) {
                const godot::Vector3 n(src.normals[i*3], src.normals[i*3+1], src.normals[i*3+2]);
                normals.set(i, nif_to_godot_normal(normal_basis.xform(n)));
            }
        }
        godot::PackedVector2Array uvs;
        if (src.uvs.size() == static_cast<size_t>(vertices.size()) * 2u) {
            uvs.resize(vertices.size());
            for (int i = 0; i < uvs.size(); ++i) uvs.set(i, godot::Vector2(src.uvs[i*2], src.uvs[i*2+1]));
        }
        godot::PackedInt32Array indices;
        indices.resize(static_cast<int>(src.indices.size()));
        for (int i = 0; i < indices.size(); ++i) indices.set(i, static_cast<int32_t>(src.indices[i]));
        godot::Array arrays; arrays.resize(godot::Mesh::ARRAY_MAX);
        arrays[godot::Mesh::ARRAY_VERTEX] = vertices;
        if (!normals.is_empty()) arrays[godot::Mesh::ARRAY_NORMAL] = normals;
        if (!uvs.is_empty()) arrays[godot::Mesh::ARRAY_TEX_UV] = uvs;
        arrays[godot::Mesh::ARRAY_INDEX] = indices;
        mesh->add_surface_from_arrays(godot::Mesh::PRIMITIVE_TRIANGLES, arrays);
        const int surface = mesh->get_surface_count() - 1;
        if (src.material >= 0 && static_cast<size_t>(src.material) < materials.size() && surface >= 0)
            mesh->surface_set_material(surface, materials[static_cast<size_t>(src.material)]);
    };

    std::unordered_set<int32_t> referenced;
    for (size_t i = 0; i < scene.nodes.size(); ++i) {
        const auto& node = scene.nodes[i];
        const auto transform = global_for(static_cast<int32_t>(i));
        for (const auto mesh_index : node.meshes) {
            if (mesh_index >= 0 && static_cast<size_t>(mesh_index) < scene.meshes.size()) {
                referenced.insert(mesh_index);
                add_surface(scene.meshes[static_cast<size_t>(mesh_index)], transform);
            }
        }
    }
    // Some Sunder scenes contain geometry without an explicit node. Preserve
    // it rather than silently producing an empty mesh.
    if (referenced.empty()) {
        const godot::Transform3D identity;
        for (const auto& src : scene.meshes) add_surface(src, identity);
    }
    if (mesh->get_surface_count() == 0) { error = "No valid mesh surfaces in Sunder scene"; return {}; }
    return mesh;
}

godot::Ref<godot::ArrayMesh> AssetBuilder::build_nif(const godot::String& path) {
    m_last_error.clear(); sunder::NIFConverter converter; sunder::scene::Scene scene;
    if (!converter.parse_scene(path.utf8().get_data(), scene)) { m_last_error = converter.last_error(); return {}; }
    return build_mesh(scene, m_last_error);
}

godot::Ref<godot::ArrayMesh> AssetBuilder::build_nif_bytes(const godot::PackedByteArray& bytes, const godot::String&) {
    m_last_error.clear(); std::vector<std::uint8_t> data(bytes.ptr(), bytes.ptr() + bytes.size());
    sunder::NIFConverter converter; sunder::scene::Scene scene;
    if (!converter.parse_scene(data, scene)) { m_last_error = converter.last_error(); return {}; }
    return build_mesh(scene, m_last_error);
}

godot::Ref<godot::ArrayMesh> AssetBuilder::build_nif_bytes_with_textures(
    const godot::PackedByteArray& bytes,
    const godot::String&,
    const std::function<std::vector<uint8_t>(const std::string&)>& texture_loader) {
    m_last_error.clear();
    std::vector<std::uint8_t> data(bytes.ptr(), bytes.ptr() + bytes.size());
    sunder::NIFConverter converter;
    sunder::scene::Scene scene;
    if (!converter.parse_scene(data, scene)) { m_last_error = converter.last_error(); return {}; }
    return build_mesh(scene, m_last_error, texture_loader);
}

godot::Ref<godot::ArrayMesh> AssetBuilder::build_scene_json(const godot::String& json_text) {
    m_last_error.clear(); sunder::scene::Scene scene; std::string error;
    auto j = nlohmann::json::parse(json_text.utf8().get_data(), nullptr, false);
    if (j.is_discarded()) { m_last_error = "JSON parse error"; return {}; }
    if(!sunder::scene::from_json(j,scene,error)){m_last_error=error;return{};}
    return build_mesh(scene,m_last_error);
}

godot::Ref<godot::ArrayMesh> AssetBuilder::build_scene_json_file(const godot::String& path) {
    m_last_error.clear(); sunder::scene::Scene scene; std::string error;
    if(!sunder::scene::load_json_file(path.utf8().get_data(),scene,error)){m_last_error=error;return{};}
    return build_mesh(scene,m_last_error);
}

} // namespace wraithguard
