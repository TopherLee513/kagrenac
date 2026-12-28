/**
 * @file sunder/src/nif_scene_convert.cpp
 * @brief Convert parsed NIF scene data into portable and legacy scene forms.
 */
#include "sunder/nif_scene.hpp"
#include "sunder/nif_structs.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <iterator>
#include <unordered_map>
#include <unordered_set>

namespace sunder::nif {

bool Scene::to_legacy_info(NIFInfo& info, std::string& error) const {
    (void)error;
    info = NIFInfo{};
    info.version = document_->header_string();
    info.version_number = document_->version();
    info.user_version = document_->user_version();
    info.num_blocks = static_cast<uint32_t>(document_->blocks().size());
    info.root = std::make_unique<NIFNode>();
    info.root->name = "Root";

    std::unordered_set<int32_t> parented;
    for(size_t i=0;i<nodes_.size();++i) for(int32_t c:nodes_[i].children) if(c>=0) parented.insert(c);
    std::unordered_set<int32_t> active;
    std::function<std::unique_ptr<NIFNode>(int32_t)> build = [&](int32_t idx)->std::unique_ptr<NIFNode>{
        if(idx<0||idx>=static_cast<int32_t>(nodes_.size())||active.count(idx))return nullptr;
        active.insert(idx);
        const auto& b=document_->blocks()[idx];
        const auto& src=nodes_[idx];
        auto out=std::make_unique<NIFNode>();out->name=src.name.empty()?b.type:src.name;
        std::copy(src.translation,src.translation+3,out->translation);std::copy(src.rotation,src.rotation+4,out->rotation);out->scale=src.scale;
        out->is_collision = src.collision || b.type == "RootCollisionNode" || b.type == "AvoidNode";
        if(src.geometry && src.geometry_data>=0 && src.geometry_data<static_cast<int32_t>(geometry_by_block_.size())){
            int32_t gi=geometry_by_block_[src.geometry_data];
            if(gi>=0){const auto& g=geometries_[gi];NIFMesh m;m.name=g.name;m.vertices=g.positions;m.normals=g.normals;m.uvs=g.uvs;m.colors=g.colors;m.indices=g.indices;m.has_skin=src.skin_instance>=0;out->is_skin=m.has_skin;
                for(int32_t p:src.properties){
                    if(p<0||p>=static_cast<int32_t>(document_->blocks().size()))continue;
                    const auto& pt=document_->blocks()[p].type;
                    if(pt=="NiMaterialProperty"){
                        int32_t mi=material_by_block_[p];
                        if(mi>=0){const auto& sm=materials_[mi];NIFMaterial nm;nm.name=sm.name;std::copy(sm.ambient,sm.ambient+3,nm.ambient);std::copy(sm.diffuse,sm.diffuse+3,nm.diffuse);std::copy(sm.specular,sm.specular+3,nm.specular);std::copy(sm.emissive,sm.emissive+3,nm.emissive);nm.alpha=sm.alpha;nm.specular_power=sm.glossiness;m.materials.push_back(nm);}
                    } else if(pt=="NiTexturingProperty"||pt=="NiMultiTextureProperty"){
                        auto it=base_texture_by_property_.find(static_cast<uint32_t>(p));
                        if(it!=base_texture_by_property_.end() && it->second>=0 && it->second<static_cast<int32_t>(texture_by_block_.size())){
                            int32_t ti=texture_by_block_[it->second];
                            if(ti>=0 && ti<static_cast<int32_t>(textures_.size()) && !textures_[ti].path.empty()){
                                const std::string& tex=textures_[ti].path;
                                m.texture_paths.push_back(tex);
                                if(m.materials.empty())m.materials.emplace_back();
                                m.materials[0].base_texture=tex;
                                info.texture_lookup[tex]=tex;
                            }
                        }
                    }
                }
                if(src.skin_instance>=0 && src.skin_instance<static_cast<int32_t>(skin_by_block_.size())){
                    const int32_t si=skin_by_block_[src.skin_instance];
                    if(si>=0 && si<static_cast<int32_t>(skins_.size())){
                        const Skin& inst=skins_[si];
                        const int32_t sd_block=inst.data;
                        if(sd_block>=0 && sd_block<static_cast<int32_t>(skin_by_block_.size())){
                            const int32_t sd=skin_by_block_[sd_block];
                            if(sd>=0 && sd<static_cast<int32_t>(skins_.size())){
                                const Skin& sk=skins_[sd];
                                const size_t vertex_count=m.vertices.size()/3, max_influences=4;
                                m.bone_weights.assign(vertex_count*max_influences,0.0f);
                                m.bone_indices.assign(vertex_count*max_influences,0);
                                for(size_t bi=0;bi<sk.bone_data.size() && bi<inst.bones.size();++bi){
                                    const auto& bd=sk.bone_data[bi];
                                    for(size_t wi=0;wi<bd.vertex_indices.size();++wi){
                                        size_t vi=bd.vertex_indices[wi];if(vi>=vertex_count)continue;
                                        for(size_t slot=0;slot<max_influences;++slot)if(m.bone_weights[vi*max_influences+slot]==0.0f){m.bone_weights[vi*max_influences+slot]=bd.weights[wi];m.bone_indices[vi*max_influences+slot]=static_cast<uint32_t>(bi);break;}
                                    }
                                    const int32_t bn=inst.bones[bi];if(bn>=0&&bn<static_cast<int32_t>(nodes_.size()))m.bone_names.push_back(nodes_[bn].name);
                                }
                            }
                        }
                    }
                }
                out->meshes.push_back(std::move(m));
            }
        }
        for(int32_t c:src.children){auto child=build(c);if(child)out->children.push_back(std::move(child));}
        active.erase(idx);return out;
    };
    std::vector<int32_t> roots=document_->roots();
    if(roots.empty()){for(size_t i=0;i<nodes_.size();++i)if(!parented.count(static_cast<int32_t>(i))&&(is_node_type(document_->blocks()[i].type)||nodes_[i].geometry)){auto n=build(static_cast<int32_t>(i));if(n)info.root->children.push_back(std::move(n));}}
    else for(int32_t r:roots){auto n=build(r);if(n)info.root->children.push_back(std::move(n));}
    info.has_skin=!skins_.empty();info.has_animation=!controllers_.empty();
    info.has_collision=false;
    for (const auto& n : nodes_) {
        if (n.collision) { info.has_collision = true; break; }
    }
    return true;
}


bool Scene::to_scene(sunder::scene::Scene& out, std::string& error) const {
    out = sunder::scene::Scene{};
    bool has_morrowind_markers = false;
    for (const int32_t root : document_->roots()) {
        if (root < 0 || static_cast<size_t>(root) >= nodes_.size()) continue;
        std::vector<int32_t> pending = nodes_[static_cast<size_t>(root)].extra_data;
        std::unordered_set<int32_t> visited_extras;
        while (!pending.empty()) {
            const int32_t extra = pending.back();
            pending.pop_back();
            if (extra < 0 || static_cast<size_t>(extra) >= document_->blocks().size()
                || !visited_extras.insert(extra).second) continue;
            const auto& type = document_->blocks()[static_cast<size_t>(extra)].type;
            if (type == "NiIntegerExtraData" && static_cast<size_t>(extra) < integer_extra_data_.size()
                && (integer_extra_data_[static_cast<size_t>(extra)] & 32u) != 0)
                has_morrowind_markers = true;
            if (type == "NiStringExtraData") {
                const auto value = diagnostics_.find(static_cast<uint32_t>(extra));
                if (value != diagnostics_.end() && value->second == "MRK")
                    has_morrowind_markers = true;
            }
            if (static_cast<size_t>(extra) < next_extra_data_.size())
                pending.push_back(next_extra_data_[static_cast<size_t>(extra)]);
        }
    }
    out.nodes.reserve(nodes_.size());
    out.meshes.reserve(geometries_.size());
    out.materials.reserve(materials_.size());
    out.textures.reserve(textures_.size());

    for (const auto& m : materials_) {
        sunder::scene::Material dst;
        dst.name = m.name;
        dst.base_color[0] = m.diffuse[0]; dst.base_color[1] = m.diffuse[1];
        dst.base_color[2] = m.diffuse[2]; dst.base_color[3] = m.alpha;
        dst.emissive[0] = m.emissive[0]; dst.emissive[1] = m.emissive[1]; dst.emissive[2] = m.emissive[2];
        dst.roughness = m.glossiness > 0.0f ? std::clamp(1.0f - m.glossiness / 100.0f, 0.05f, 1.0f) : 1.0f;
        out.materials.push_back(std::move(dst));
    }
    for (const auto& t : textures_) out.textures.push_back(sunder::scene::Texture{t.path});
    for (const auto& g : geometries_) {
        sunder::scene::Mesh dst;
        dst.name = g.name;
        dst.positions = g.positions; dst.normals = g.normals; dst.uvs = g.uvs;
        dst.colors = g.colors; dst.indices = g.indices;
        out.meshes.push_back(std::move(dst));
    }
    std::vector<bool> base_geometry_used(out.meshes.size(), false);
    std::unordered_map<int32_t, int32_t> portable_skin_by_instance;
    const auto copy_transform = [](const NiTransform& source) {
        sunder::scene::Transform result;
        result.rotation[0] = source.Rotation.m11; result.rotation[1] = source.Rotation.m12;
        result.rotation[2] = source.Rotation.m13; result.rotation[3] = source.Rotation.m21;
        result.rotation[4] = source.Rotation.m22; result.rotation[5] = source.Rotation.m23;
        result.rotation[6] = source.Rotation.m31; result.rotation[7] = source.Rotation.m32;
        result.rotation[8] = source.Rotation.m33;
        result.translation[0] = source.Translation.x;
        result.translation[1] = source.Translation.y;
        result.translation[2] = source.Translation.z;
        result.scale = source.Scale;
        return result;
    };
    const auto portable_skin_for = [&](int32_t instance_block) -> int32_t {
        if (instance_block < 0 || static_cast<size_t>(instance_block) >= skin_by_block_.size()) return -1;
        const auto cached = portable_skin_by_instance.find(instance_block);
        if (cached != portable_skin_by_instance.end()) return cached->second;
        const int32_t instance_index = skin_by_block_[static_cast<size_t>(instance_block)];
        if (instance_index < 0 || static_cast<size_t>(instance_index) >= skins_.size()) return -1;
        const auto& instance = skins_[static_cast<size_t>(instance_index)];
        if (instance.data < 0 || static_cast<size_t>(instance.data) >= skin_by_block_.size()) return -1;
        const int32_t data_index = skin_by_block_[static_cast<size_t>(instance.data)];
        if (data_index < 0 || static_cast<size_t>(data_index) >= skins_.size()) return -1;
        const auto& data = skins_[static_cast<size_t>(data_index)];

        sunder::scene::Skin portable;
        portable.skeleton_root = instance.skeleton_root;
        portable.transform = copy_transform(data.transform);
        const size_t bone_count = data.bone_data.size();
        portable.bones.reserve(bone_count);
        for (size_t bone_index = 0; bone_index < bone_count; ++bone_index) {
            sunder::scene::SkinBone bone;
            const int32_t node = bone_index < instance.bones.size() ? instance.bones[bone_index] : -1;
            bone.node = node >= 0 && static_cast<size_t>(node) < nodes_.size() ? node : -1;
            bone.bind_transform = copy_transform(data.bone_data[bone_index].transform);
            portable.bones.push_back(std::move(bone));
        }
        const int32_t result = static_cast<int32_t>(out.skins.size());
        out.skins.push_back(std::move(portable));
        portable_skin_by_instance.emplace(instance_block, result);
        return result;
    };
    // NiMaterialProperty and NiTexturingProperty hang off the shape node, not
    // the geometry data. A shared data block can also be used by two shapes
    // with different textures, so the material is chosen per node.
    std::unordered_map<std::string, int32_t> material_cache;
    auto material_for_node = [&](const Node& node) -> int32_t {
        int32_t material_index = -1;
        std::string base_texture;
        auto alpha_mode = sunder::scene::AlphaMode::Opaque;
        float alpha_cutoff = 0.5f;
        for (int32_t property : node.properties) {
            if (property < 0 || static_cast<size_t>(property) >= document_->blocks().size()) continue;
            const auto& type = document_->blocks()[static_cast<size_t>(property)].type;
            if (type == "NiAlphaProperty") {
                const auto alpha = alpha_by_property_.find(static_cast<uint32_t>(property));
                if (alpha != alpha_by_property_.end()) {
                    alpha_mode = alpha->second.first;
                    alpha_cutoff = alpha->second.second;
                }
            } else if (type == "NiMaterialProperty" && static_cast<size_t>(property) < material_by_block_.size()) {
                material_index = material_by_block_[static_cast<size_t>(property)];
            } else if (type == "NiTexturingProperty" || type == "NiMultiTextureProperty") {
                auto ti_it = base_texture_by_property_.find(static_cast<uint32_t>(property));
                if (ti_it == base_texture_by_property_.end()) continue;
                const int32_t block = ti_it->second;
                if (block >= 0 && static_cast<size_t>(block) < texture_by_block_.size()) {
                    const int32_t ti = texture_by_block_[static_cast<size_t>(block)];
                    if (ti >= 0 && static_cast<size_t>(ti) < textures_.size())
                        base_texture = textures_[static_cast<size_t>(ti)].path;
                }
            }
        }
        if (material_index < 0 && base_texture.empty() && alpha_mode == sunder::scene::AlphaMode::Opaque) return -1;
        const std::string key = std::to_string(material_index) + "\n" + base_texture + "\n"
            + std::to_string(static_cast<int>(alpha_mode)) + "\n" + std::to_string(alpha_cutoff);
        const auto cached = material_cache.find(key);
        if (cached != material_cache.end()) return cached->second;
        sunder::scene::Material mat;
        if (material_index >= 0 && static_cast<size_t>(material_index) < out.materials.size())
            mat = out.materials[static_cast<size_t>(material_index)];
        if (!base_texture.empty()) mat.base_color_texture = base_texture;
        mat.alpha_mode = alpha_mode;
        mat.alpha_cutoff = alpha_cutoff;
        out.materials.push_back(std::move(mat));
        const int32_t created = static_cast<int32_t>(out.materials.size() - 1);
        material_cache.emplace(key, created);
        return created;
    };
    for (size_t i = 0; i < nodes_.size(); ++i) {
        const auto& n = nodes_[i];
        sunder::scene::Node dst;
        dst.name = n.name; std::copy(std::begin(n.translation), std::end(n.translation), std::begin(dst.translation));
        std::copy(std::begin(n.rotation), std::end(n.rotation), std::begin(dst.rotation)); dst.scale = n.scale;
        dst.children = n.children;
        dst.has_collision_object = n.collision_object >= 0;
        std::string name = n.name;
        for (char& c : name) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
        std::erase_if(name, [](char c) { return c == ' ' || c == '_' || c == '-'; });
        const bool bounding_box = name.ends_with("boundingbox") || name.starts_with("boundingbox")
            || name.starts_with("bbox");
        dst.collision = n.collision || bounding_box || name.starts_with("collision")
            || name.starts_with("rootcollision") || name.starts_with("collbox");
        dst.hidden = (n.flags & 1u) != 0
            || (has_morrowind_markers && name.starts_with("trieditormarker"));
        if (n.geometry_data >= 0 && static_cast<size_t>(n.geometry_data) < geometry_by_block_.size()) {
            const int32_t gi = geometry_by_block_[static_cast<size_t>(n.geometry_data)];
            if (gi >= 0) {
                int32_t mesh_index = gi;
                const int32_t mat = material_for_node(n);
                const int32_t portable_skin = portable_skin_for(n.skin_instance);
                auto& original = out.meshes[static_cast<size_t>(mesh_index)];
                const bool appearance_conflict =
                    (original.material != mat && (original.material >= 0 || mat >= 0))
                    || original.skin != portable_skin;
                if (base_geometry_used[static_cast<size_t>(gi)] && appearance_conflict) {
                    out.meshes.push_back(original);
                    mesh_index = static_cast<int32_t>(out.meshes.size() - 1);
                } else {
                    base_geometry_used[static_cast<size_t>(gi)] = true;
                }
                auto& mesh = out.meshes[static_cast<size_t>(mesh_index)];
                if (mat >= 0) mesh.material = mat;
                mesh.skin = portable_skin;
                if (portable_skin >= 0) {
                    const int32_t instance_index = skin_by_block_[static_cast<size_t>(n.skin_instance)];
                    const auto& instance = skins_[static_cast<size_t>(instance_index)];
                    const int32_t data_index = skin_by_block_[static_cast<size_t>(instance.data)];
                    const auto& data = skins_[static_cast<size_t>(data_index)];
                    const size_t vertex_count = mesh.positions.size() / 3;
                    mesh.skin_weights.clear();
                    mesh.skin_weights.resize(vertex_count);
                    const size_t bone_count = std::min(out.skins[static_cast<size_t>(portable_skin)].bones.size(),
                                                       data.bone_data.size());
                    for (size_t bone_index = 0; bone_index < bone_count; ++bone_index) {
                        const auto& source_bone = data.bone_data[bone_index];
                        const size_t influence_count = std::min(source_bone.vertex_indices.size(),
                                                                source_bone.weights.size());
                        for (size_t influence = 0; influence < influence_count; ++influence) {
                            const size_t vertex = source_bone.vertex_indices[influence];
                            const float weight = source_bone.weights[influence];
                            if (vertex >= vertex_count || !std::isfinite(weight) || weight <= 0.0f) continue;
                            mesh.skin_weights[vertex].push_back({static_cast<uint32_t>(bone_index), weight});
                        }
                    }
                }
                dst.meshes.push_back(mesh_index);
            }
        }
        if (bounding_box && n.box_bounds.size() == 15 && dst.meshes.empty()) {
            const auto& box = n.box_bounds;
            if (std::all_of(box.begin(), box.end(), [](float v) { return std::isfinite(v); })
                && box[12] > 0.0f && box[13] > 0.0f && box[14] > 0.0f) {
                sunder::scene::Mesh bounds;
                for (int corner = 0; corner < 8; ++corner) {
                    for (int component = 0; component < 3; ++component) {
                        float position = box[component];
                        for (int axis = 0; axis < 3; ++axis) {
                            const float sign = (corner & (1 << axis)) ? 1.0f : -1.0f;
                            position += box[3 + axis * 3 + component] * box[12 + axis] * sign;
                        }
                        bounds.positions.push_back(position);
                    }
                }
                bounds.indices = {0, 1, 3, 0, 3, 2, 4, 6, 7, 4, 7, 5,
                                  0, 4, 5, 0, 5, 1, 2, 3, 7, 2, 7, 6,
                                  0, 2, 6, 0, 6, 4, 1, 5, 7, 1, 7, 3};
                dst.meshes.push_back(static_cast<int32_t>(out.meshes.size()));
                out.meshes.push_back(std::move(bounds));
            }
        }
        out.nodes.push_back(std::move(dst));
    }
    if (!document_) { error = "NIF scene has no document"; return false; }
    if (!document_->roots().empty()) out.root = document_->roots().front();
    if (out.root < 0 && !out.nodes.empty()) out.root = 0;
    return true;
}


} // namespace sunder::nif
