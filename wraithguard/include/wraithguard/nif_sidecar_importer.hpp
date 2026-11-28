/**
 * @file wraithguard/include/wraithguard/nif_sidecar_importer.hpp
 * @brief nif sidecar importer.
 */

#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace wraithguard {

/**
 * Engine-agnostic reconstruction of a NIF from:
 *   - sibling .gltf / .glb (geometry, optional)
 *   - sibling .effects.json  (kagrenac.nif_sidecar.v1)
 *
 * Wraithguard maps these records to Godot nodes (MeshInstance3D, OmniLight3D,
 * Camera3D, GPUParticles3D, Skeleton3D, …). No Godot types appear in the JSON;
 * this intermediate tree is the stable bridge.
 */
struct ReconstructedNode {
    int block = -1;
    std::string name;
    float translation[3] = {0, 0, 0};
    float rotation[4] = {0, 0, 0, 1}; // xyzw
    float scale = 1.0f;
    bool has_geometry = false;
    bool is_collision = false;
    int skin_instance = -1;
    std::vector<int> children; // block indices
};

struct ReconstructedLight {
    std::string type; // NiPointLight / NiDirectionalLight / NiAmbientLight / NiSpotLight
    std::string name;
    int block = -1;
    float translation[3] = {0, 0, 0};
    float rotation[4] = {0, 0, 0, 1};
    float dimmer = 1.0f;
    float diffuse[3] = {1, 1, 1};
    float ambient[3] = {0, 0, 0};
    float constant = 0.0f;
    float linear = 0.0f;
    float quadratic = 0.0f;
    float cutoff = 0.0f;
    float exponent = 0.0f;
};

struct ReconstructedCamera {
    std::string name;
    int block = -1;
    float translation[3] = {0, 0, 0};
    float rotation[4] = {0, 0, 0, 1};
    bool orthographic = false;
    float fov_y_deg = 75.0f; // derived from frustum when possible
    float near_z = 0.05f;
    float far_z = 10000.0f;
    float aspect = 1.333f;
};

struct ReconstructedController {
    std::string type;
    int target_block = -1;
    int data_block = -1;
    float frequency = 1.0f;
    float start_time = 0.0f;
    float stop_time = 0.0f;
};

struct ReconstructedSkin {
    int data_block = -1;
    int skeleton_root = -1;
    std::vector<int> bones;
};

struct ReconstructedTree {
    std::string format;
    std::string kind;
    std::string gltf_path;       // absolute or relative path to mesh (may be empty)
    std::string collision_path;  // optional _col glTF
    std::string sidecar_path;
    std::vector<std::string> tags;
    std::vector<std::string> texture_uris;
    std::vector<ReconstructedNode> nodes;
    std::vector<ReconstructedLight> lights;
    std::vector<ReconstructedCamera> cameras;
    std::vector<ReconstructedController> controllers;
    std::vector<ReconstructedSkin> skins;
    bool has_mesh = false;
    bool has_skin = false;
    bool has_animation = false;
};

/**
 * Load kagrenac.nif_sidecar.v1 JSON (+ optional glTF path hint).
 * Returns false on IO/parse error; error() holds the message.
 *
 * Does not instantiate Godot nodes — use emit_godot_tscn() or a future
 * Godot-cpp builder for that. Keeps Keening/Sunder free of engine types.
 */
class NifSidecarImporter {
public:
    bool load(const std::string& effects_json_path, const std::string& gltf_path_hint = {});
    bool load_from_string(const std::string& json_text, const std::string& base_dir = {});

    const ReconstructedTree& tree() const { return m_tree; }
    const std::string& error() const { return m_error; }

    /**
     * Write a Godot 4 .tscn sketch that pairs MeshInstance3D with OmniLight3D /
     * DirectionalLight3D / Camera3D under one root Node3D.
     * Skeleton/animation/particles are listed as TODO comment nodes until
     * richer particle fields land in the sidecar.
     */
    bool emit_godot_tscn(const std::string& output_tscn_path) const;

private:
    ReconstructedTree m_tree;
    std::string m_error;
};

} // namespace wraithguard
