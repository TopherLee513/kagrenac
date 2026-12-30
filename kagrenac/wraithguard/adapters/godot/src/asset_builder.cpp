/**
 * @file wraithguard/src/asset_builder.cpp
 * @brief asset builder.
 */

#include "wraithguard/asset_builder.hpp"
#include <wraithguard/godot_types.hpp>
#include <sunder/nif_converter.hpp>
#include <sunder/kf_converter.hpp>
#include <sunder/dds_decoder.hpp>
#include <wraithguard/world_scale.hpp>
#include <sunder/scene.hpp>
#include <sunder/scene_json.hpp>
#include <nlohmann/json.hpp>
#include <godot_cpp/classes/mesh.hpp>
#include <godot_cpp/classes/standard_material3d.hpp>
#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/image_texture.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/skeleton3d.hpp>
#include <godot_cpp/classes/skin.hpp>
#include <godot_cpp/classes/animation.hpp>
#include <godot_cpp/classes/animation_library.hpp>
#include <godot_cpp/classes/animation_player.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/packed_vector2_array.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/memory.hpp>
#include <cstring>
#include <cctype>
#include <map>
#include <set>
#include <unordered_set>
#include <functional>
#include <algorithm>
#include <cmath>
#include <limits>

namespace wraithguard {

void AssetBuilder::_bind_methods() {
    godot::ClassDB::bind_method(godot::D_METHOD("build_nif", "path"), &AssetBuilder::build_nif);
    godot::ClassDB::bind_method(godot::D_METHOD("build_nif_bytes", "bytes", "name"), &AssetBuilder::build_nif_bytes);
    godot::ClassDB::bind_method(godot::D_METHOD("last_error"), &AssetBuilder::last_error);
    godot::ClassDB::bind_method(godot::D_METHOD("build_scene_json", "json_text"), &AssetBuilder::build_scene_json);
    godot::ClassDB::bind_method(godot::D_METHOD("build_scene_json_file", "path"), &AssetBuilder::build_scene_json_file);
    godot::ClassDB::bind_method(godot::D_METHOD("build_rigged_scene_json", "json_text"),
        &AssetBuilder::build_rigged_scene_json);
    godot::ClassDB::bind_method(godot::D_METHOD("build_skeleton_nif_bytes", "bytes", "name"),
        &AssetBuilder::build_skeleton_nif_bytes);
}

godot::String AssetBuilder::last_error() const { return godot::String(m_last_error.c_str()); }

static godot::Vector3 nif_point_to_godot(const godot::Vector3& nif);

static godot::Transform3D scene_node_transform(const sunder::scene::Node& n) {
    const types::Transform3 transform{
        {n.translation[0], n.translation[1], n.translation[2]},
        {n.rotation[0], n.rotation[1], n.rotation[2], n.rotation[3]},
        {n.scale, n.scale, n.scale}};
    return godot_types::to_godot(transform);
}

static godot::Transform3D nif_transform_to_godot(const sunder::scene::Transform& source) {
    const godot::Basis axis_map(godot::Vector3(1, 0, 0),
                                godot::Vector3(0, 0, -1),
                                godot::Vector3(0, 1, 0));
    godot::Basis basis(godot::Vector3(source.rotation[0], source.rotation[3], source.rotation[6]),
                       godot::Vector3(source.rotation[1], source.rotation[4], source.rotation[7]),
                       godot::Vector3(source.rotation[2], source.rotation[5], source.rotation[8]));
    basis *= source.scale;
    basis = axis_map * basis * axis_map.inverse();
    const godot::Vector3 origin(source.translation[0], source.translation[1], source.translation[2]);
    return godot::Transform3D(basis, nif_point_to_godot(origin));
}

static godot::Transform3D nif_node_transform_to_godot(const sunder::scene::Node& source) {
    godot::Transform3D transform = scene_node_transform(source);
    const godot::Basis axis_map(godot::Vector3(1, 0, 0),
                                godot::Vector3(0, 0, -1),
                                godot::Vector3(0, 1, 0));
    transform.basis = axis_map * transform.basis * axis_map.inverse();
    transform.origin = nif_point_to_godot(transform.origin);
    return transform;
}

// Hierarchy stays in NIF Z-up space. The finished point is then mapped the
// same way reference positions are: (x, z, -y). Conjugating the node
// transform and applying it to an unconverted vertex leaves identity nodes
// on their side, which is why the prison hull never stood around the clutter.
static godot::Vector3 nif_point_to_godot(const godot::Vector3& nif) {
    const types::Vector3 source = godot_types::from_godot(nif);
    return godot_types::to_godot(types::Vector3{source.x, source.z, -source.y}) * wraithguard::tes3_to_godot;
}

static godot::Vector3 nif_normal_to_godot(const godot::Vector3& nif) {
    const godot::Vector3 n(nif.x, nif.z, -nif.y);
    return n.length_squared() > 0.000001f ? n.normalized() : godot::Vector3(0.0f, 1.0f, 0.0f);
}

static std::string normalize_texture_key(std::string value) {
    for (char& c : value) {
        if (c == '\\') c = '/';
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    while (value.rfind("./", 0) == 0) value.erase(0, 2);
    return value;
}

static godot::Node3D* build_skeleton_root(const sunder::scene::Scene& scene,
                                          const godot::String& name) {
    if (scene.nodes.empty()) return nullptr;
    auto* root = memnew(godot::Node3D);
    root->set_name(name.is_empty() ? godot::String("SkeletonRoot") : name);
    auto* skeleton = memnew(godot::Skeleton3D);
    skeleton->set_name("Skeleton3D");
    root->add_child(skeleton);

    std::vector<int32_t> parent_of(scene.nodes.size(), -1);
    for (size_t parent = 0; parent < scene.nodes.size(); ++parent) {
        for (const int32_t child : scene.nodes[parent].children) {
            if (child >= 0 && static_cast<size_t>(child) < parent_of.size() &&
                parent_of[static_cast<size_t>(child)] < 0)
                parent_of[static_cast<size_t>(child)] = static_cast<int32_t>(parent);
        }
    }
    std::unordered_set<std::string> used_names;
    for (size_t i = 0; i < scene.nodes.size(); ++i) {
        std::string bone_name = scene.nodes[i].name.empty()
            ? "NIFNode_" + std::to_string(i) : scene.nodes[i].name;
        if (!used_names.insert(bone_name).second) {
            bone_name += "_" + std::to_string(i);
            used_names.insert(bone_name);
        }
        skeleton->add_bone(godot::String(bone_name.c_str()));
    }
    for (size_t i = 0; i < scene.nodes.size(); ++i) {
        const int32_t parent = parent_of[i];
        if (parent >= 0) skeleton->set_bone_parent(static_cast<int32_t>(i), parent);
        skeleton->set_bone_rest(static_cast<int32_t>(i), nif_node_transform_to_godot(scene.nodes[i]));
    }
    return root;
}

static godot::Ref<godot::ArrayMesh> build_mesh(
    const sunder::scene::Scene& scene,
    std::string& error,
    const std::function<std::vector<uint8_t>(const std::string&)>& texture_loader = {},
    godot::Ref<godot::Skin>* out_skin = nullptr) {
    if (scene.meshes.empty()) { error = "Sunder scene contains no meshes"; return {}; }
    godot::Ref<godot::ArrayMesh> mesh;
    mesh.instantiate();

    std::vector<godot::Ref<godot::StandardMaterial3D>> materials;
    materials.resize(scene.materials.size());
    for (size_t i = 0; i < scene.materials.size(); ++i) {
        const auto& src = scene.materials[i];
        godot::Ref<godot::StandardMaterial3D> mat;
        mat.instantiate();
        godot::Color albedo = godot_types::to_godot(types::Color{
            src.base_color[0], src.base_color[1], src.base_color[2], src.base_color[3]});
        if (!src.base_color_texture.empty() && albedo.r < 0.02f && albedo.g < 0.02f && albedo.b < 0.02f)
            albedo = godot::Color(1, 1, 1, albedo.a);
        mat->set_albedo(albedo);
        if (src.alpha_mode == sunder::scene::AlphaMode::Mask) {
            mat->set_transparency(godot::BaseMaterial3D::TRANSPARENCY_ALPHA_SCISSOR);
            mat->set_alpha_scissor_threshold(src.alpha_cutoff);
        } else if (src.alpha_mode == sunder::scene::AlphaMode::Blend || albedo.a < 0.999f) {
            mat->set_transparency(godot::BaseMaterial3D::TRANSPARENCY_ALPHA);
        }
        mat->set_metallic(src.metallic);
        mat->set_roughness(src.roughness);
        // Interior walls are viewed from inside the hull. Morrowind does not
        // cull those faces; culling them leaves only the loose props visible.
        mat->set_cull_mode(godot::BaseMaterial3D::CULL_DISABLED);
        mat->set_emission(godot_types::to_godot(types::Color{
            src.emissive[0], src.emissive[1], src.emissive[2], 1.0f}));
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
                const bool dds_bytes = bytes.size() >= 4
                    && bytes[0] == 'D' && bytes[1] == 'D' && bytes[2] == 'S' && bytes[3] == ' ';
                if (dds_bytes || texture_key.ends_with(".dds")) {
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

    godot::Ref<godot::Skin> combined_skin;
    std::map<std::pair<int32_t, int32_t>, std::vector<int32_t>> skin_bind_indices;
    if (out_skin) {
        combined_skin.instantiate();
        // Each skin instance carries its own root-parent-to-skin transform and
        // per-bone skin-to-bone transform. Preserve those per shape: their
        // product is the model-root-to-bone inverse bind expected by Godot.
        for (size_t node_index = 0; node_index < scene.nodes.size(); ++node_index) {
            for (int32_t mesh_index : scene.nodes[node_index].meshes) {
                if (mesh_index < 0 || static_cast<size_t>(mesh_index) >= scene.meshes.size()) continue;
                const int32_t skin_index = scene.meshes[static_cast<size_t>(mesh_index)].skin;
                if (skin_index < 0 || static_cast<size_t>(skin_index) >= scene.skins.size()) continue;
                auto& remap = skin_bind_indices[{static_cast<int32_t>(node_index), mesh_index}];
                const auto& source_skin = scene.skins[static_cast<size_t>(skin_index)];
                remap.reserve(source_skin.bones.size());
                const godot::Transform3D root_parent_to_skin = nif_transform_to_godot(source_skin.transform);
                for (const auto& bone : source_skin.bones) {
                    if (bone.node < 0 || static_cast<size_t>(bone.node) >= scene.nodes.size()) {
                        error = "NIF skin references a missing skeleton bone";
                        return {};
                    }
                    const godot::Transform3D bone_bind =
                        nif_transform_to_godot(bone.bind_transform) * root_parent_to_skin;
                    const float determinant = bone_bind.basis.determinant();
                    if (!std::isfinite(determinant) || std::abs(determinant) < 0.000001f) {
                        error = "NIF skin bone has a singular bind-pose transform";
                        return {};
                    }
                    const int32_t bind_index = combined_skin->get_bind_count();
                    combined_skin->add_bind(bone.node, bone_bind);
                    remap.push_back(bind_index);
                }
            }
        }
    }

    godot::PackedVector3Array collision_faces;
    const bool has_collision_object = std::any_of(scene.nodes.begin(), scene.nodes.end(),
        [](const sunder::scene::Node& node) { return node.has_collision_object; });
    std::vector<int32_t> parent_of(scene.nodes.size(), -1);
    for (size_t i = 0; i < scene.nodes.size(); ++i) {
        for (int32_t child : scene.nodes[i].children) {
            if (child >= 0 && static_cast<size_t>(child) < parent_of.size() && parent_of[static_cast<size_t>(child)] < 0)
                parent_of[static_cast<size_t>(child)] = static_cast<int32_t>(i);
        }
    }
    auto flag_here = [&](int32_t index, bool sunder::scene::Node::*flag) {
        for (int32_t i = index; i >= 0 && static_cast<size_t>(i) < scene.nodes.size(); i = parent_of[static_cast<size_t>(i)]) {
            if (scene.nodes[static_cast<size_t>(i)].*flag) return true;
        }
        return false;
    };

    // Godot 4 allows 256 surfaces on one mesh. A ship interior is hundreds of
    // NiTriShapes, so shapes that share a material become one surface. Node
    // transforms are already baked into the vertices.
    struct SurfaceBatch {
        godot::PackedVector3Array vertices;
        godot::PackedVector3Array normals;
        godot::PackedVector2Array uvs;
        godot::PackedInt32Array indices;
        godot::PackedInt32Array bones;
        godot::PackedFloat32Array weights;
    };
    std::map<std::pair<int, int>, SurfaceBatch> batches;
    constexpr int k_max_surfaces = 256;

    auto add_surface = [&](const sunder::scene::Mesh& src, const godot::Transform3D& local,
                           int32_t node_index, int32_t mesh_index, bool collision) {
        if (src.positions.empty() || src.indices.empty()) return;
        if (collision) {
            for (size_t t = 0; t + 2 < src.indices.size(); t += 3) {
                const uint32_t ids[3] = {src.indices[t], src.indices[t + 1], src.indices[t + 2]};
                godot::Vector3 tri[3];
                bool ok = true;
                for (int k = 0; k < 3; ++k) {
                    const size_t base = static_cast<size_t>(ids[k]) * 3u;
                    if (base + 2 >= src.positions.size()) { ok = false; break; }
                    tri[k] = nif_point_to_godot(local.xform(godot::Vector3(
                        src.positions[base], src.positions[base + 1], src.positions[base + 2])));
                }
                if (!ok) continue;
                for (int k = 0; k < 3; ++k) collision_faces.push_back(tri[k]);
            }
            return;
        }
        int material_key = src.material;
        if (material_key < 0 || static_cast<size_t>(material_key) >= materials.size()) material_key = -1;
        const auto bind_it = skin_bind_indices.find({node_index, mesh_index});
        const bool has_skin = out_skin && src.skin >= 0 && bind_it != skin_bind_indices.end();
        const int skin_key = has_skin ? 0 : -1;
        auto key = std::make_pair(material_key, skin_key);
        if (static_cast<int>(batches.size()) >= k_max_surfaces && !batches.count(key)) {
            if (!out_skin) {
                key = batches.begin()->first;
            } else {
                const auto compatible = std::find_if(batches.begin(), batches.end(),
                    [skin_key](const auto& entry) { return entry.first.second == skin_key; });
                if (compatible == batches.end()) {
                    error = "NIF has more skin rigs than Godot supports on one mesh";
                    return;
                }
                key = compatible->first;
            }
        }
        SurfaceBatch& batch = batches[key];
        const int count = static_cast<int>(src.positions.size() / 3);
        const int base = batch.vertices.size();
        const bool src_normals = src.normals.size() == src.positions.size();
        const bool src_uvs = src.uvs.size() == static_cast<size_t>(count) * 2u;
        const godot::Basis normal_basis = local.basis.inverse().transposed();
        for (int i = 0; i < count; ++i) {
            const types::Vector3 portable_position{
                src.positions[i * 3], src.positions[i * 3 + 1], src.positions[i * 3 + 2]};
            const godot::Vector3 p = godot_types::to_godot(portable_position);
            batch.vertices.push_back(nif_point_to_godot(local.xform(p)));
            if (src_normals) {
                const types::Vector3 portable_normal{
                    src.normals[i * 3], src.normals[i * 3 + 1], src.normals[i * 3 + 2]};
                const godot::Vector3 n = godot_types::to_godot(portable_normal);
                batch.normals.push_back(nif_normal_to_godot(normal_basis.xform(n)));
            } else {
                batch.normals.push_back(godot::Vector3(0, 1, 0));
            }
            if (src_uvs) batch.uvs.push_back(godot::Vector2(src.uvs[i * 2], src.uvs[i * 2 + 1]));
            else batch.uvs.push_back(godot::Vector2());
            if (skin_key >= 0) {
                std::vector<sunder::scene::SkinInfluence> influences;
                if (static_cast<size_t>(i) < src.skin_weights.size())
                    influences = src.skin_weights[static_cast<size_t>(i)];
                const auto& remap = bind_it->second;
                std::erase_if(influences, [&remap](const auto& influence) {
                    return influence.bone >= remap.size() || !std::isfinite(influence.weight)
                        || influence.weight <= 0.0f;
                });
                std::stable_sort(influences.begin(), influences.end(), [](const auto& a, const auto& b) {
                    return a.weight > b.weight;
                });
                if (influences.size() > 4) influences.resize(4);
                float total_weight = 0.0f;
                for (const auto& influence : influences) total_weight += influence.weight;
                for (size_t slot = 0; slot < 4; ++slot) {
                    if (slot < influences.size() && total_weight > 0.0f) {
                        const auto& influence = influences[slot];
                        batch.bones.push_back(remap[influence.bone]);
                        batch.weights.push_back(influence.weight / total_weight);
                    } else {
                        batch.bones.push_back(0);
                        batch.weights.push_back(0.0f);
                    }
                }
            }
        }
        for (uint32_t index : src.indices) {
            if (static_cast<int>(index) < count) batch.indices.push_back(base + static_cast<int32_t>(index));
        }
    };

    std::unordered_set<int32_t> referenced;
    for (size_t i = 0; i < scene.nodes.size(); ++i) {
        const auto& node = scene.nodes[i];
        const bool collision = flag_here(static_cast<int32_t>(i), &sunder::scene::Node::collision);
        const bool hidden = flag_here(static_cast<int32_t>(i), &sunder::scene::Node::hidden);
        const auto transform = global_for(static_cast<int32_t>(i));
        for (const auto mesh_index : node.meshes) {
            if (mesh_index >= 0 && static_cast<size_t>(mesh_index) < scene.meshes.size()) {
                referenced.insert(mesh_index);
                if (!hidden || collision)
                    add_surface(scene.meshes[static_cast<size_t>(mesh_index)], transform,
                                static_cast<int32_t>(i), mesh_index, collision);
            }
        }
    }
    // Some Sunder scenes contain geometry without an explicit node. Preserve
    // it rather than silently producing an empty mesh.
    if (referenced.empty()) {
        const godot::Transform3D identity;
        for (size_t i = 0; i < scene.meshes.size(); ++i)
            add_surface(scene.meshes[i], identity, -1, static_cast<int32_t>(i), false);
    }
    godot::Ref<godot::StandardMaterial3D> untextured;
    for (auto& entry : batches) {
        SurfaceBatch& batch = entry.second;
        if (batch.vertices.is_empty() || batch.indices.is_empty()) continue;
        godot::Array arrays;
        arrays.resize(godot::Mesh::ARRAY_MAX);
        arrays[godot::Mesh::ARRAY_VERTEX] = batch.vertices;
        arrays[godot::Mesh::ARRAY_NORMAL] = batch.normals;
        arrays[godot::Mesh::ARRAY_TEX_UV] = batch.uvs;
        arrays[godot::Mesh::ARRAY_INDEX] = batch.indices;
        if (entry.first.second >= 0) {
            arrays[godot::Mesh::ARRAY_BONES] = batch.bones;
            arrays[godot::Mesh::ARRAY_WEIGHTS] = batch.weights;
        }
        mesh->add_surface_from_arrays(godot::Mesh::PRIMITIVE_TRIANGLES, arrays);
        const int surface = mesh->get_surface_count() - 1;
        if (surface < 0) continue;
        godot::Ref<godot::Material> surface_mat;
        if (entry.first.first >= 0 && static_cast<size_t>(entry.first.first) < materials.size())
            surface_mat = materials[static_cast<size_t>(entry.first.first)];
        if (!surface_mat.is_valid()) {
            if (!untextured.is_valid()) {
                untextured.instantiate();
                untextured->set_cull_mode(godot::BaseMaterial3D::CULL_DISABLED);
            }
            surface_mat = untextured;
        }
        mesh->surface_set_material(surface, surface_mat);
    }
    if (!collision_faces.is_empty()) mesh->set_meta("kagrenac_collision", collision_faces);
    if (has_collision_object) mesh->set_meta("kagrenac_has_collision_object", true);
    if (mesh->get_surface_count() == 0 && collision_faces.is_empty()) {
        error = "No valid mesh surfaces in Sunder scene";
        return {};
    }
    if (out_skin) {
        *out_skin = combined_skin;
    }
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

godot::Node3D* AssetBuilder::build_rigged_nif_bytes_with_textures(
    const godot::PackedByteArray& bytes,
    const godot::String& name,
    const std::function<std::vector<uint8_t>(const std::string&)>& texture_loader) {
    m_last_error.clear();
    std::vector<std::uint8_t> data(bytes.ptr(), bytes.ptr() + bytes.size());
    sunder::NIFConverter converter;
    sunder::scene::Scene scene;
    if (!converter.parse_scene(data, scene)) {
        m_last_error = converter.last_error();
        return nullptr;
    }
    return build_rigged_scene(scene, name, texture_loader);
}

godot::Node3D* AssetBuilder::build_skeleton_nif_bytes(const godot::PackedByteArray& bytes,
                                                      const godot::String& name) {
    m_last_error.clear();
    std::vector<std::uint8_t> data(bytes.ptr(), bytes.ptr() + bytes.size());
    sunder::NIFConverter converter;
    sunder::scene::Scene scene;
    if (!converter.parse_scene(data, scene)) {
        m_last_error = converter.last_error();
        return nullptr;
    }
    auto* root = build_skeleton_root(scene, name);
    if (!root) m_last_error = "NIF contains no skeleton nodes";
    return root;
}

godot::Node3D* AssetBuilder::build_rigged_scene_json(const godot::String& json_text) {
    m_last_error.clear();
    sunder::scene::Scene scene;
    std::string error;
    const auto json = nlohmann::json::parse(json_text.utf8().get_data(), nullptr, false);
    if (json.is_discarded()) {
        m_last_error = "JSON parse error";
        return nullptr;
    }
    if (!sunder::scene::from_json(json, scene, error)) {
        m_last_error = error;
        return nullptr;
    }
    return build_rigged_scene(scene, "RiggedScene", {});
}

godot::Node3D* AssetBuilder::build_rigged_scene(
        const sunder::scene::Scene& scene,
        const godot::String& name,
        const std::function<std::vector<uint8_t>(const std::string&)>& texture_loader) {
    godot::Ref<godot::Skin> skin;
    auto mesh = build_mesh(scene, m_last_error, texture_loader, &skin);
    if (!mesh.is_valid() || !skin.is_valid()) {
        if (m_last_error.empty()) m_last_error = "NIF rig construction failed";
        return nullptr;
    }
    if (scene.skins.empty()) {
        m_last_error = "NIF contains no skin instances";
        return nullptr;
    }
    if (skin->get_bind_count() == 0) {
        m_last_error = "NIF has no usable skin bone binds";
        return nullptr;
    }

    auto* root = build_skeleton_root(scene, name.is_empty() ? godot::String("RiggedModel") : name);
    if (!root) {
        m_last_error = "NIF contains no skeleton nodes";
        return nullptr;
    }
    auto* instance = memnew(godot::MeshInstance3D);
    instance->set_name("SkinnedMesh");
    instance->set_mesh(mesh);
    instance->set_skin(skin);
    instance->set_skeleton_path(godot::NodePath("../Skeleton3D"));
    root->add_child(instance);
    return root;
}

bool AssetBuilder::add_kf_animations(godot::Node3D* rigged_model,
                                     const godot::PackedByteArray& bytes,
                                     const godot::String& autoplay_clip) {
    m_last_error.clear();
    auto* skeleton = rigged_model
        ? godot::Object::cast_to<godot::Skeleton3D>(rigged_model->get_node_or_null("Skeleton3D"))
        : nullptr;
    if (!skeleton || bytes.is_empty()) {
        m_last_error = !skeleton ? "Rig has no Skeleton3D" : "KF byte buffer is empty";
        return false;
    }

    std::vector<std::uint8_t> data(bytes.ptr(), bytes.ptr() + bytes.size());
    sunder::KFInfo info;
    sunder::KFConverter converter;
    if (!converter.parse(data, info)) {
        m_last_error = converter.last_error();
        return false;
    }

    struct ClipWindow { std::string name; float start = 0.0f; float stop = 0.0f; };
    const auto trim = [](std::string value) {
        const auto first = value.find_first_not_of(" \t\r\n");
        if (first == std::string::npos) return std::string{};
        const auto last = value.find_last_not_of(" \t\r\n");
        return value.substr(first, last - first + 1);
    };
    const auto lower = [](std::string value) {
        std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        });
        return value;
    };
    std::vector<ClipWindow> clips;
    for (const auto& key : info.text_keys) {
        const auto colon = key.text.find(':');
        if (colon == std::string::npos) continue;
        const std::string name = trim(key.text.substr(0, colon));
        const std::string event = lower(trim(key.text.substr(colon + 1)));
        if (name.empty()) continue;
        if (event.starts_with("start")) {
            clips.push_back({name, key.time, key.time});
        } else if (event.starts_with("stop") || event.starts_with("end")) {
            const auto found = std::find_if(clips.rbegin(), clips.rend(), [&](const ClipWindow& clip) {
                return lower(clip.name) == lower(name) && clip.stop == clip.start;
            });
            if (found != clips.rend() && key.time > found->start) found->stop = key.time;
        }
    }
    std::erase_if(clips, [](const ClipWindow& clip) {
        return !std::isfinite(clip.start) || !std::isfinite(clip.stop) || clip.stop <= clip.start;
    });
    if (clips.empty() && info.stop_time > info.start_time) {
        const std::string name = info.name.empty() ? "Default" : info.name;
        clips.push_back({name, info.start_time, info.stop_time});
    }
    if (clips.empty()) {
        m_last_error = "KF contains no usable timed animation clips";
        return false;
    }

    godot::Ref<godot::AnimationLibrary> library;
    library.instantiate();
    const auto sample_vector = [](const std::vector<sunder::KFKeyVec3>& keys, float time,
                                  bool& valid) {
        valid = false;
        if (keys.empty()) return godot::Vector3();
        const auto value = [](const sunder::KFKeyVec3& key) {
            return godot::Vector3(key.x, key.y, key.z);
        };
        if (time <= keys.front().time) { valid = true; return value(keys.front()); }
        if (time >= keys.back().time) { valid = true; return value(keys.back()); }
        const auto upper = std::upper_bound(keys.begin(), keys.end(), time,
            [](float t, const sunder::KFKeyVec3& key) { return t < key.time; });
        if (upper == keys.begin() || upper == keys.end()) return godot::Vector3();
        const auto& right = *upper;
        const auto& left = *(upper - 1);
        const float span = right.time - left.time;
        if (!(span > 0.0f)) return value(right);
        valid = true;
        return value(left).lerp(value(right), (time - left.time) / span);
    };
    const auto sample_rotation = [](const std::vector<sunder::KFKeyQuat>& keys, float time,
                                    bool& valid) {
        valid = false;
        if (keys.empty()) return godot::Quaternion();
        const auto value = [](const sunder::KFKeyQuat& key) {
            return godot::Quaternion(key.x, key.y, key.z, key.w).normalized();
        };
        if (time <= keys.front().time) { valid = true; return value(keys.front()); }
        if (time >= keys.back().time) { valid = true; return value(keys.back()); }
        const auto upper = std::upper_bound(keys.begin(), keys.end(), time,
            [](float t, const sunder::KFKeyQuat& key) { return t < key.time; });
        if (upper == keys.begin() || upper == keys.end()) return godot::Quaternion();
        const auto& right = *upper;
        const auto& left = *(upper - 1);
        const float span = right.time - left.time;
        if (!(span > 0.0f)) return value(right);
        valid = true;
        return value(left).slerp(value(right), (time - left.time) / span);
    };
    const auto sample_scale = [](const std::vector<sunder::KFKeyFloat>& keys, float time,
                                 bool& valid) {
        valid = false;
        if (keys.empty()) return 1.0f;
        if (time <= keys.front().time) { valid = true; return keys.front().value; }
        if (time >= keys.back().time) { valid = true; return keys.back().value; }
        const auto upper = std::upper_bound(keys.begin(), keys.end(), time,
            [](float t, const sunder::KFKeyFloat& key) { return t < key.time; });
        if (upper == keys.begin() || upper == keys.end()) return 1.0f;
        const auto& right = *upper;
        const auto& left = *(upper - 1);
        const float span = right.time - left.time;
        if (!(span > 0.0f)) return right.value;
        valid = true;
        return left.value + (right.value - left.value) * ((time - left.time) / span);
    };

    const auto make_times = [](float start, float stop, const auto& keys) {
        std::vector<float> times{start, stop};
        for (const auto& key : keys)
            if (std::isfinite(key.time) && key.time > start && key.time < stop)
                times.push_back(key.time);
        std::sort(times.begin(), times.end());
        times.erase(std::unique(times.begin(), times.end(), [](float a, float b) {
            return std::abs(a - b) < 0.00001f;
        }), times.end());
        return times;
    };
    const auto mapped_rotation = [](const godot::Quaternion& source) {
        const godot::Basis axis_map(godot::Vector3(1, 0, 0), godot::Vector3(0, 0, -1),
                                    godot::Vector3(0, 1, 0));
        const godot::Basis mapped = axis_map * godot::Basis(source) * axis_map.inverse();
        return mapped.get_rotation_quaternion();
    };
    const auto track_interpolation = [](uint32_t source) {
        return source == 5 ? godot::Animation::INTERPOLATION_NEAREST
                           : godot::Animation::INTERPOLATION_LINEAR;
    };
    std::unordered_set<std::string> used_names;
    std::string default_name;
    for (const auto& clip : clips) {
        std::string clip_name = clip.name;
        std::string unique_name = clip_name;
        for (uint32_t suffix = 2; !used_names.insert(lower(unique_name)).second; ++suffix)
            unique_name = clip_name + "_" + std::to_string(suffix);
        godot::Ref<godot::Animation> animation;
        animation.instantiate();
        animation->set_length(static_cast<double>(clip.stop - clip.start));
        animation->set_loop_mode(godot::Animation::LOOP_LINEAR);

        for (const auto& channel : info.channels) {
            const int32_t bone = skeleton->find_bone(godot::String(channel.target_name.c_str()));
            if (bone < 0) continue;
            // Godot's transform tracks address a Skeleton3D bone by bone name;
            // the track type selects position, rotation, or scale.
            const godot::String bone_path = "Skeleton3D:" + skeleton->get_bone_name(bone);
            if (!channel.translations.empty()) {
                const int32_t track = animation->add_track(godot::Animation::TYPE_POSITION_3D);
                animation->track_set_path(track, godot::NodePath(bone_path));
                animation->track_set_interpolation_type(track,
                    track_interpolation(channel.translation_interpolation));
                for (const float time : make_times(clip.start, clip.stop, channel.translations)) {
                    bool valid = false;
                    const auto value = sample_vector(channel.translations, time, valid);
                    if (valid && std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z))
                        animation->position_track_insert_key(track, time - clip.start,
                            nif_point_to_godot(value));
                }
            }
            if (!channel.rotations.empty()) {
                const int32_t track = animation->add_track(godot::Animation::TYPE_ROTATION_3D);
                animation->track_set_path(track, godot::NodePath(bone_path));
                animation->track_set_interpolation_type(track,
                    track_interpolation(channel.rotation_interpolation));
                for (const float time : make_times(clip.start, clip.stop, channel.rotations)) {
                    bool valid = false;
                    const auto value = sample_rotation(channel.rotations, time, valid);
                    if (valid) animation->rotation_track_insert_key(track, time - clip.start,
                        mapped_rotation(value));
                }
            }
            if (!channel.scales.empty()) {
                const int32_t track = animation->add_track(godot::Animation::TYPE_SCALE_3D);
                animation->track_set_path(track, godot::NodePath(bone_path));
                animation->track_set_interpolation_type(track,
                    track_interpolation(channel.scale_interpolation));
                for (const float time : make_times(clip.start, clip.stop, channel.scales)) {
                    bool valid = false;
                    const float value = sample_scale(channel.scales, time, valid);
                    if (valid && std::isfinite(value))
                        animation->scale_track_insert_key(track, time - clip.start,
                            godot::Vector3(value, value, value));
                }
            }
        }
        if (animation->get_track_count() == 0) continue;
        if (library->add_animation(godot::StringName(unique_name.c_str()), animation) != godot::OK) {
            m_last_error = "Godot rejected animation clip " + unique_name;
            return false;
        }
        if (default_name.empty()) default_name = unique_name;
        if (lower(clip.name) == lower(autoplay_clip.utf8().get_data())) default_name = unique_name;
    }
    if (default_name.empty()) {
        m_last_error = "KF animation channels do not match any Skeleton3D bones";
        return false;
    }

    auto* player = memnew(godot::AnimationPlayer);
    player->set_name("AnimationPlayer");
    player->set_root(godot::NodePath(".."));
    player->add_animation_library(godot::StringName(), library);
    player->set_autoplay(godot::String(default_name.c_str()));
    rigged_model->add_child(player);
    return true;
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
