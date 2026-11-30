#pragma once

/**
 * @file sunder/include/sunder/scene.hpp
 * @brief Engine-neutral scene, mesh, node, and material data structures.
 */


#include <cstdint>
#include <string>
#include <vector>

namespace sunder::scene {

struct Material {
    std::string name;
    float base_color[4] = {1,1,1,1};
    float emissive[3] = {0,0,0};
    float metallic = 0.0f;
    float roughness = 1.0f;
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
