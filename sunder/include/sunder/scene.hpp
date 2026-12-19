#pragma once

/**
 * @file sunder/include/sunder/scene.hpp
 * @brief Engine-neutral scene, mesh, node, and material data structures.
 */


#include <cstdint>
#include <string>
#include <vector>

namespace sunder::scene {

/** Portable material alpha behavior, independent of any rendering engine. */
enum class AlphaMode : std::uint8_t { Opaque, Mask, Blend };

struct Material {
    std::string name;
    float base_color[4] = {1,1,1,1};
    float emissive[3] = {0,0,0};
    float metallic = 0.0f;
    float roughness = 1.0f;
    AlphaMode alpha_mode = AlphaMode::Opaque;
    float alpha_cutoff = 0.5f;
    std::string base_color_texture;
    std::string normal_texture;
    std::string emissive_texture;
};

struct Mesh {
    std::string name;
    std::vector<float> positions;
    std::vector<float> normals;
    std::vector<float> uvs;
    std::vector<float> colors;
    std::vector<std::uint32_t> indices;
    std::int32_t material = -1;
    std::int32_t skin = -1;
};

struct Texture { std::string path; };

struct Node {
    std::string name;
    float translation[3] = {0,0,0};
    float rotation[4] = {0,0,0,1};
    float scale = 1.0f;
    std::vector<std::int32_t> children;
    std::vector<std::int32_t> meshes;
    bool collision = false;
    // The source NIF attaches a Havok collision object to this scene node.
    // This remains separate from collision geometry recovered as a mesh.
    bool has_collision_object = false;
    bool hidden = false;
};

struct Scene {
    std::vector<Node> nodes;
    std::vector<Mesh> meshes;
    std::vector<Material> materials;
    std::vector<Texture> textures;
    std::int32_t root = -1;
};

} // namespace sunder::scene
