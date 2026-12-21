/**
 * @file sunder/src/scene_json.cpp
 * @brief scene json.
 */

#include "sunder/scene_json.hpp"
#include <fstream>
#include <utility>

namespace sunder::scene {

nlohmann::json to_json(const Scene& s) {
    nlohmann::json j;
    j["version"] = 2;
    j["root"] = s.root;
    j["nodes"] = nlohmann::json::array();
    for (const auto& n : s.nodes) j["nodes"].push_back({{"name",n.name},{"translation",{n.translation[0],n.translation[1],n.translation[2]}},{"rotation",{n.rotation[0],n.rotation[1],n.rotation[2],n.rotation[3]}},{"scale",n.scale},{"children",n.children},{"meshes",n.meshes},{"collision",n.collision},{"has_collision_object",n.has_collision_object}});
    j["meshes"] = nlohmann::json::array();
    for (const auto& m : s.meshes) {
        nlohmann::json weights = nlohmann::json::array();
        for (const auto& vertex : m.skin_weights) {
            nlohmann::json influences = nlohmann::json::array();
            for (const auto& influence : vertex)
                influences.push_back({{"bone", influence.bone}, {"weight", influence.weight}});
            weights.push_back(std::move(influences));
        }
        j["meshes"].push_back({{"name",m.name},{"positions",m.positions},{"normals",m.normals},
            {"uvs",m.uvs},{"colors",m.colors},{"indices",m.indices},{"material",m.material},
            {"skin",m.skin},{"skin_weights",std::move(weights)}});
    }
    j["skins"] = nlohmann::json::array();
    const auto transform_to_json = [](const Transform& transform) {
        return nlohmann::json{{"rotation", {transform.rotation[0], transform.rotation[1], transform.rotation[2],
                transform.rotation[3], transform.rotation[4], transform.rotation[5], transform.rotation[6],
                transform.rotation[7], transform.rotation[8]}},
            {"translation", {transform.translation[0], transform.translation[1], transform.translation[2]}},
            {"scale", transform.scale}};
    };
    for (const auto& skin : s.skins) {
        nlohmann::json bones = nlohmann::json::array();
        for (const auto& bone : skin.bones)
            bones.push_back({{"node", bone.node}, {"bind_transform", transform_to_json(bone.bind_transform)}});
        j["skins"].push_back({{"skeleton_root", skin.skeleton_root},
            {"transform", transform_to_json(skin.transform)}, {"bones", std::move(bones)}});
    }
    j["materials"] = nlohmann::json::array();
    for (const auto& m : s.materials) j["materials"].push_back({{"name",m.name},{"base_color",{m.base_color[0],m.base_color[1],m.base_color[2],m.base_color[3]}},{"emissive",{m.emissive[0],m.emissive[1],m.emissive[2]}},{"metallic",m.metallic},{"roughness",m.roughness},{"alpha_mode",static_cast<int>(m.alpha_mode)},{"alpha_cutoff",m.alpha_cutoff},{"base_color_texture",m.base_color_texture},{"normal_texture",m.normal_texture},{"emissive_texture",m.emissive_texture}});
    j["textures"] = nlohmann::json::array();
    for (const auto& t : s.textures) j["textures"].push_back({{"path",t.path}});
    return j;
}

bool from_json(const nlohmann::json& j, Scene& s, std::string& error) {
    try {
        s = Scene{}; s.root = j.value("root", -1);
        for (const auto& x : j.value("nodes", nlohmann::json::array())) {
            Node n; n.name=x.value("name",""); n.scale=x.value("scale",1.0f); n.collision=x.value("collision",false);
            n.has_collision_object=x.value("has_collision_object",false);
            auto tr=x.value("translation",std::vector<float>{0,0,0}); auto ro=x.value("rotation",std::vector<float>{0,0,0,1});
            for (int i = 0; i < 3 && i < static_cast<int>(tr.size()); ++i) n.translation[i] = tr[i];
            for (int i = 0; i < 4 && i < static_cast<int>(ro.size()); ++i) n.rotation[i] = ro[i];
            n.children=x.value("children",std::vector<int32_t>{}); n.meshes=x.value("meshes",std::vector<int32_t>{}); s.nodes.push_back(std::move(n));
        }
        for (const auto& x : j.value("meshes", nlohmann::json::array())) {
            Mesh m; m.name=x.value("name",""); m.positions=x.value("positions",std::vector<float>{});
            m.normals=x.value("normals",std::vector<float>{}); m.uvs=x.value("uvs",std::vector<float>{});
            m.colors=x.value("colors",std::vector<float>{}); m.indices=x.value("indices",std::vector<uint32_t>{});
            m.material=x.value("material",-1); m.skin=x.value("skin",-1);
            for (const auto& vertex : x.value("skin_weights", nlohmann::json::array())) {
                std::vector<SkinInfluence> influences;
                for (const auto& influence : vertex)
                    influences.push_back({influence.value("bone", 0u), influence.value("weight", 0.0f)});
                m.skin_weights.push_back(std::move(influences));
            }
            s.meshes.push_back(std::move(m));
        }
        const auto transform_from_json = [](const nlohmann::json& value, Transform& transform) {
            const auto rotation = value.value("rotation", std::vector<float>{1,0,0,0,1,0,0,0,1});
            const auto translation = value.value("translation", std::vector<float>{0,0,0});
            for (size_t i = 0; i < 9 && i < rotation.size(); ++i) transform.rotation[i] = rotation[i];
            for (size_t i = 0; i < 3 && i < translation.size(); ++i) transform.translation[i] = translation[i];
            transform.scale = value.value("scale", 1.0f);
        };
        for (const auto& x : j.value("skins", nlohmann::json::array())) {
            Skin skin; skin.skeleton_root=x.value("skeleton_root", -1);
            transform_from_json(x.value("transform", nlohmann::json::object()), skin.transform);
            for (const auto& bone_value : x.value("bones", nlohmann::json::array())) {
                SkinBone bone; bone.node=bone_value.value("node", -1);
                transform_from_json(bone_value.value("bind_transform", nlohmann::json::object()), bone.bind_transform);
                skin.bones.push_back(std::move(bone));
            }
            s.skins.push_back(std::move(skin));
        }
        for (const auto& x : j.value("materials", nlohmann::json::array())) { Material m; m.name=x.value("name",""); auto c=x.value("base_color",std::vector<float>{1,1,1,1}); auto e=x.value("emissive",std::vector<float>{0,0,0}); for(int i=0;i<4&&i<(int)c.size();++i)m.base_color[i]=c[i]; for(int i=0;i<3&&i<(int)e.size();++i)m.emissive[i]=e[i]; m.metallic=x.value("metallic",0.0f); m.roughness=x.value("roughness",1.0f); const int alpha_mode=x.value("alpha_mode",0); m.alpha_mode=alpha_mode>=0&&alpha_mode<=2?static_cast<AlphaMode>(alpha_mode):AlphaMode::Opaque; m.alpha_cutoff=x.value("alpha_cutoff",0.5f); m.base_color_texture=x.value("base_color_texture",""); m.normal_texture=x.value("normal_texture",""); m.emissive_texture=x.value("emissive_texture",""); s.materials.push_back(std::move(m)); }
        for (const auto& x : j.value("textures", nlohmann::json::array())) s.textures.push_back({x.value("path","")});
        return true;
    } catch (const std::exception& e) { error=e.what(); return false; }
}

bool load_json_file(const std::string& path, Scene& s, std::string& error) { std::ifstream f(path); if(!f){error="Cannot open scene JSON: "+path; return false;} try { nlohmann::json j; f>>j; return from_json(j,s,error); } catch(const std::exception& e){error=e.what(); return false;} }

} // namespace sunder::scene
