/**
 * @file wraithguard/src/nif_sidecar_importer.cpp
 * @brief nif sidecar importer.
 */

#include "wraithguard/nif_sidecar_importer.hpp"
#include <wraithguard/world_scale.hpp>

#include <nlohmann/json.hpp>

#include <cmath>
#include <fstream>
#include <filesystem>
#include <sstream>

namespace fs = std::filesystem;

namespace wraithguard {
namespace {

void read_vec3(const nlohmann::json& j, float out[3]) {
    if (!j.is_array() || j.size() < 3) return;
    out[0] = j[0].get<float>();
    out[1] = j[1].get<float>();
    out[2] = j[2].get<float>();
}

void read_vec4(const nlohmann::json& j, float out[4]) {
    if (!j.is_array() || j.size() < 4) return;
    out[0] = j[0].get<float>();
    out[1] = j[1].get<float>();
    out[2] = j[2].get<float>();
    out[3] = j[3].get<float>();
}

std::string godot_light_type(const std::string& nif_type) {
    if (nif_type == "NiDirectionalLight") return "DirectionalLight3D";
    if (nif_type == "NiSpotLight") return "SpotLight3D";
    if (nif_type == "NiAmbientLight") return "OmniLight3D"; // approximate
    return "OmniLight3D";
}

float derive_fov_y(float /*left*/, float /*right*/, float top, float bottom, float near_z) {
    if (near_z <= 0.0f || top <= bottom) return 75.0f;
    const float half_h = (top - bottom) * 0.5f;
    return static_cast<float>(2.0 * std::atan(half_h / near_z) * 180.0 / 3.14159265358979323846);
}

} // namespace

bool NifSidecarImporter::load(const std::string& effects_json_path, const std::string& gltf_path_hint) {
    m_error.clear();
    m_tree = ReconstructedTree{};
    m_tree.sidecar_path = effects_json_path;

    std::ifstream in(effects_json_path);
    if (!in) {
        m_error = "cannot open sidecar: " + effects_json_path;
        return false;
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    if (!load_from_string(ss.str(), fs::path(effects_json_path).parent_path().string()))
        return false;

    if (!gltf_path_hint.empty())
        m_tree.gltf_path = gltf_path_hint;
    else if (m_tree.has_mesh && !m_tree.gltf_path.empty()) {
        // relative to sidecar dir
        m_tree.gltf_path = (fs::path(effects_json_path).parent_path() / m_tree.gltf_path).string();
    }
    return true;
}

bool NifSidecarImporter::load_from_string(const std::string& json_text, const std::string& base_dir) {
    m_error.clear();
    nlohmann::json j = nlohmann::json::parse(json_text, nullptr, false);
    if (j.is_discarded()) {
        m_error = "JSON parse error";
        return false;
    }

    m_tree.format = j.value("format", "");
    m_tree.kind = j.value("kind", "");
    m_tree.has_skin = j.value("has_skin", false);
    m_tree.has_animation = j.value("has_animation", false);

    if (j.contains("mesh") && !j["mesh"].is_null()) {
        m_tree.has_mesh = true;
        m_tree.gltf_path = j["mesh"].value("gltf", "");
        m_tree.collision_path = j["mesh"].value("collision", "");
        if (!base_dir.empty() && !m_tree.gltf_path.empty() && m_tree.gltf_path[0] != '/')
            m_tree.gltf_path = (fs::path(base_dir) / m_tree.gltf_path).string();
        if (!base_dir.empty() && !m_tree.collision_path.empty() && m_tree.collision_path[0] != '/')
            m_tree.collision_path = (fs::path(base_dir) / m_tree.collision_path).string();
    }

    if (j.contains("effect_tags") && j["effect_tags"].is_array()) {
        for (const auto& t : j["effect_tags"])
            if (t.is_string()) m_tree.tags.push_back(t.get<std::string>());
    }

    if (j.contains("textures") && j["textures"].is_array()) {
        for (const auto& t : j["textures"]) {
            std::string uri = t.value("uri", t.value("source", ""));
            if (!uri.empty()) m_tree.texture_uris.push_back(uri);
        }
    }

    if (j.contains("nodes") && j["nodes"].is_array()) {
        for (const auto& n : j["nodes"]) {
            ReconstructedNode node;
            node.block = n.value("block", -1);
            node.name = n.value("name", "");
            read_vec3(n.value("translation", nlohmann::json::array()), node.translation);
            read_vec4(n.value("rotation", nlohmann::json::array({0,0,0,1})), node.rotation);
            node.scale = n.value("scale", 1.0f);
            node.has_geometry = n.value("geometry", false);
            node.is_collision = n.value("collision", false);
            node.skin_instance = n.value("skin_instance", -1);
            if (n.contains("children") && n["children"].is_array()) {
                for (const auto& c : n["children"])
                    if (c.is_number_integer()) node.children.push_back(c.get<int>());
            }
            m_tree.nodes.push_back(std::move(node));
        }
    }

    if (j.contains("lights") && j["lights"].is_array()) {
        for (const auto& L : j["lights"]) {
            ReconstructedLight light;
            light.type = L.value("type", "NiPointLight");
            light.name = L.value("name", "");
            light.block = L.value("block", -1);
            read_vec3(L.value("translation", nlohmann::json::array()), light.translation);
            read_vec4(L.value("rotation", nlohmann::json::array({0,0,0,1})), light.rotation);
            light.dimmer = L.value("dimmer", 1.0f);
            read_vec3(L.value("diffuse", nlohmann::json::array({1,1,1})), light.diffuse);
            read_vec3(L.value("ambient", nlohmann::json::array()), light.ambient);
            if (L.contains("attenuation")) {
                light.constant = L["attenuation"].value("constant", 0.0f);
                light.linear = L["attenuation"].value("linear", 0.0f);
                light.quadratic = L["attenuation"].value("quadratic", 0.0f);
            }
            if (L.contains("spot")) {
                light.cutoff = L["spot"].value("cutoff", 0.0f);
                light.exponent = L["spot"].value("exponent", 0.0f);
            }
            m_tree.lights.push_back(std::move(light));
        }
    }

    if (j.contains("cameras") && j["cameras"].is_array()) {
        for (const auto& C : j["cameras"]) {
            ReconstructedCamera cam;
            cam.name = C.value("name", "");
            cam.block = C.value("block", -1);
            read_vec3(C.value("translation", nlohmann::json::array()), cam.translation);
            read_vec4(C.value("rotation", nlohmann::json::array({0,0,0,1})), cam.rotation);
            cam.orthographic = C.value("orthographic", false);
            cam.aspect = C.value("aspect", 1.333f);
            if (C.contains("frustum")) {
                const auto& f = C["frustum"];
                cam.near_z = f.value("near", 0.05f);
                cam.far_z = f.value("far", 10000.0f);
                cam.fov_y_deg = derive_fov_y(
                    f.value("left", -0.5f), f.value("right", 0.5f),
                    f.value("top", 0.5f), f.value("bottom", -0.5f),
                    cam.near_z);
            }
            m_tree.cameras.push_back(std::move(cam));
        }
    }

    if (j.contains("controllers") && j["controllers"].is_array()) {
        for (const auto& c : j["controllers"]) {
            ReconstructedController ctrl;
            ctrl.type = c.value("type", "");
            ctrl.target_block = c.value("target_block", -1);
            ctrl.data_block = c.value("data_block", -1);
            ctrl.frequency = c.value("frequency", 1.0f);
            ctrl.start_time = c.value("start_time", 0.0f);
            ctrl.stop_time = c.value("stop_time", 0.0f);
            m_tree.controllers.push_back(std::move(ctrl));
        }
    }

    if (j.contains("skins") && j["skins"].is_array()) {
        for (const auto& s : j["skins"]) {
            ReconstructedSkin skin;
            skin.data_block = s.value("data_block", -1);
            skin.skeleton_root = s.value("skeleton_root", -1);
            if (s.contains("bones") && s["bones"].is_array()) {
                for (const auto& b : s["bones"])
                    if (b.is_number_integer()) skin.bones.push_back(b.get<int>());
            }
            m_tree.skins.push_back(std::move(skin));
        }
    }

    return true;
}

bool NifSidecarImporter::emit_godot_tscn(const std::string& output_tscn_path) const {
    std::error_code ec;
    fs::create_directories(fs::path(output_tscn_path).parent_path(), ec);

    std::ofstream out(output_tscn_path);
    if (!out) {
        return false;
    }

    out << "[gd_scene load_steps=2 format=3]\n\n";

    // External glTF as PackedScene if present
    int load_step = 1;
    if (m_tree.has_mesh && !m_tree.gltf_path.empty()) {
        out << "[ext_resource type=\"PackedScene\" path=\"res://"
            << m_tree.gltf_path << "\" id=\"1_mesh\"]\n\n";
        load_step = 2;
    }
    (void)load_step;

    out << "[node name=\"NifRoot\" type=\"Node3D\"]\n\n";

    if (m_tree.has_mesh && !m_tree.gltf_path.empty()) {
        out << "[node name=\"Mesh\" type=\"Node3D\" parent=\".\"]\n";
        out << "instance = ExtResource(\"1_mesh\")\n\n";
    }

    // Hierarchy sketch (names only — full parenting is phase-2)
    for (const auto& n : m_tree.nodes) {
        if (n.name.empty()) continue;
        std::string safe = n.name;
        for (char& c : safe)
            if (c == ' ' || c == '/' || c == '\\') c = '_';
        out << "[node name=\"" << safe << "\" type=\"Node3D\" parent=\".\"]\n";
        out << "transform = Transform3D(1, 0, 0, 0, 1, 0, 0, 0, 1, "
            << n.translation[0] * wraithguard::tes3_to_godot << ", "
            << n.translation[1] * wraithguard::tes3_to_godot << ", "
            << n.translation[2] * wraithguard::tes3_to_godot << ")\n";
        if (n.has_geometry)
            out << "; geometry present in glTF\n";
        if (n.skin_instance >= 0)
            out << "; skinned — pair with Skeleton3D from skins[]\n";
        out << "\n";
    }

    int li = 0;
    for (const auto& L : m_tree.lights) {
        std::string gtype = godot_light_type(L.type);
        std::string name = L.name.empty() ? (gtype + "_" + std::to_string(li)) : L.name;
        for (char& c : name)
            if (c == ' ' || c == '/' || c == '\\') c = '_';
        out << "[node name=\"" << name << "\" type=\"" << gtype << "\" parent=\".\"]\n";
        out << "transform = Transform3D(1, 0, 0, 0, 1, 0, 0, 0, 1, "
            << L.translation[0] * wraithguard::tes3_to_godot << ", "
            << L.translation[1] * wraithguard::tes3_to_godot << ", "
            << L.translation[2] * wraithguard::tes3_to_godot << ")\n";
        out << "light_color = Color(" << L.diffuse[0] << ", " << L.diffuse[1] << ", "
            << L.diffuse[2] << ", 1)\n";
        out << "light_energy = " << L.dimmer << "\n";
        if (gtype == "OmniLight3D") {
            // crude range from attenuation
            float range = 5.0f;
            if (L.quadratic > 1e-6f) range = std::sqrt(std::max(0.0f, 1.0f / L.quadratic));
            else if (L.linear > 1e-6f) range = 1.0f / L.linear;
            out << "omni_range = " << range * wraithguard::tes3_to_godot << "\n";
        }
        out << "\n";
        ++li;
    }

    int ci = 0;
    for (const auto& C : m_tree.cameras) {
        std::string name = C.name.empty() ? ("Camera_" + std::to_string(ci)) : C.name;
        for (char& c : name)
            if (c == ' ' || c == '/' || c == '\\') c = '_';
        out << "[node name=\"" << name << "\" type=\"Camera3D\" parent=\".\"]\n";
        out << "transform = Transform3D(1, 0, 0, 0, 1, 0, 0, 0, 1, "
            << C.translation[0] * wraithguard::tes3_to_godot << ", "
            << C.translation[1] * wraithguard::tes3_to_godot << ", "
            << C.translation[2] * wraithguard::tes3_to_godot << ")\n";
        out << "fov = " << C.fov_y_deg << "\n";
        out << "near = " << C.near_z << "\n";
        out << "far = " << C.far_z << "\n";
        out << "\n";
        ++ci;
    }

    if (!m_tree.controllers.empty() || m_tree.has_animation) {
        out << "; --- Animation / controllers (" << m_tree.controllers.size() << ") ---\n";
        out << "; Map NiKeyframeController → AnimationPlayer tracks on target nodes.\n";
        for (const auto& c : m_tree.controllers) {
            out << "; controller " << c.type << " target=" << c.target_block
                << " data=" << c.data_block
                << " t=[" << c.start_time << "," << c.stop_time << "]\n";
        }
        out << "\n";
    }

    if (!m_tree.skins.empty()) {
        out << "; --- Skins (" << m_tree.skins.size() << ") ---\n";
        out << "; Build Skeleton3D from bone node list; bind MeshInstance3D skin.\n";
        for (const auto& s : m_tree.skins) {
            out << "; skin root=" << s.skeleton_root << " bones=" << s.bones.size() << "\n";
        }
        out << "\n";
    }

    if (!m_tree.texture_uris.empty()) {
        out << "; --- Textures ---\n";
        for (const auto& u : m_tree.texture_uris)
            out << "; " << u << "\n";
        out << "\n";
    }

    out << "; tags:";
    for (const auto& t : m_tree.tags) out << " " << t;
    out << "\n";

    return true;
}

} // namespace wraithguard
