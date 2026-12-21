#pragma once

/**
 * @file sunder/include/sunder/nif_scene.hpp
 * @brief Scene graph representation produced from parsed NIF documents.
 */


#include <cstdint>
#include <string>
#include <vector>
#include <map>
#include "sunder/nif_document.hpp"
#include "sunder/nif_converter.hpp"
#include "sunder/scene.hpp"

namespace sunder::nif {

struct Material {
    std::string name;
    float ambient[3] = {1,1,1};
    float diffuse[3] = {1,1,1};
    float specular[3] = {0,0,0};
    float emissive[3] = {0,0,0};
    float alpha = 1.0f;
    float glossiness = 10.0f;
};

struct Texture {
    std::string path;
};

struct SkinBone {
    int32_t node = -1;
    NiTransform transform{};
    std::vector<uint16_t> vertex_indices;
    std::vector<float> weights;
};

struct Skin {
    int32_t data = -1;
    int32_t skeleton_root = -1;
    NiTransform transform{};
    std::vector<int32_t> bones;
    std::vector<SkinBone> bone_data;
};

struct Geometry {
    std::string name;
    std::vector<float> positions;
    std::vector<float> normals;
    std::vector<float> uvs;                  // selected/default UV set, V converted to glTF convention
    std::vector<std::vector<float>> uv_sets; // every source UV set, lossless semantic representation
    std::vector<float> colors;
    std::vector<uint32_t> indices;
    int32_t skin = -1;
    std::vector<int32_t> properties;
};

struct Node {
    std::string name;
    float translation[3] = {0,0,0};
    float rotation[4] = {0,0,0,1};
    float scale = 1.0f;
    uint32_t flags = 0;
    std::vector<int32_t> children;
    std::vector<int32_t> extra_data;
    std::vector<int32_t> properties;
    std::vector<float> box_bounds; // Center, three axes, half extents
    int32_t collision_object = -1;
    int32_t geometry_data = -1;
    int32_t skin_instance = -1;
    bool geometry = false;
    bool collision = false;
};

struct Controller {
    std::string type;
    int32_t target = -1;
    int32_t data = -1;
    float frequency = 1.0f;
    float phase = 0.0f;
    float start_time = 0.0f;
    float stop_time = 0.0f;
    uint16_t flags = 0;
};

struct Light {
    std::string type;           // NiPointLight / NiDirectionalLight / NiAmbientLight / NiSpotLight
    int32_t block_index = -1;
    std::string name;
    float translation[3] = {0,0,0};
    float rotation[4] = {0,0,0,1};
    float scale = 1.0f;
    float dimmer = 1.0f;
    float ambient[3] = {0,0,0};
    float diffuse[3] = {1,1,1};
    float specular[3] = {0,0,0};
    float constant = 0.0f;      // point/spot attenuation
    float linear = 0.0f;
    float quadratic = 0.0f;
    float cutoff = 0.0f;        // spot
    float exponent = 0.0f;
    std::vector<int32_t> affected_nodes;
};

struct Camera {
    int32_t block_index = -1;
    std::string name;
    float translation[3] = {0,0,0};
    float rotation[4] = {0,0,0,1};
    float scale = 1.0f;
    bool orthographic = false;
    float frustum_left = -0.5f;
    float frustum_right = 0.5f;
    float frustum_top = 0.5f;
    float frustum_bottom = -0.5f;
    float frustum_near = 1.0f;
    float frustum_far = 10000.0f;
    float aspect = 1.333f;
    int32_t scene_ref = -1;
};

class Scene {
public:
    bool parse(Document& document, std::string& error);

    const std::vector<Node>& nodes() const noexcept { return nodes_; }
    const std::vector<Geometry>& geometries() const noexcept { return geometries_; }
    const std::vector<Material>& materials() const noexcept { return materials_; }
    const std::vector<Texture>& textures() const noexcept { return textures_; }
    const std::vector<Skin>& skins() const noexcept { return skins_; }
    const std::vector<Controller>& controllers() const noexcept { return controllers_; }
    const std::vector<Light>& lights() const noexcept { return lights_; }
    const std::vector<Camera>& cameras() const noexcept { return cameras_; }
    const std::map<uint32_t, std::string>& block_diagnostics() const noexcept { return diagnostics_; }

    bool to_legacy_info(NIFInfo& info, std::string& error) const;
    bool to_scene(sunder::scene::Scene& out, std::string& error) const;

private:
    Document* document_ = nullptr;
    std::vector<Node> nodes_;
    std::vector<Geometry> geometries_;
    std::vector<Material> materials_;
    std::vector<Texture> textures_;
    std::vector<Skin> skins_;
    std::vector<Controller> controllers_;
    std::vector<Light> lights_;
    std::vector<Camera> cameras_;
    std::map<uint32_t, std::string> diagnostics_;
    std::vector<uint32_t> integer_extra_data_;
    std::vector<int32_t> next_extra_data_;

    std::vector<int32_t> geometry_by_block_;
    std::vector<int32_t> material_by_block_;
    std::vector<int32_t> texture_by_block_;
    std::vector<int32_t> skin_by_block_;
    std::map<uint32_t, int32_t> base_texture_by_property_;
    std::map<uint32_t, std::pair<sunder::scene::AlphaMode, float>> alpha_by_property_;
    std::map<uint32_t, uint32_t> uv_set_by_property_;

    bool parse_block(uint32_t index, std::string& error);
    bool parse_morrowind_block(uint32_t index, const std::string& type, Reader& r, std::string& error);
    bool parse_bethesda_block(uint32_t index, const std::string& type, Reader& r, std::string& error);

    bool parse_object_net(Reader& r, Node* node, std::string& error);
    bool parse_av_object(Reader& r, Node* node, std::string& error, bool old_morrowind);
    bool parse_geometry_data(uint32_t index, const std::string& type, Reader& r, std::string& error, bool old_morrowind);
    bool parse_node(uint32_t index, const std::string& type, Reader& r, std::string& error, bool old_morrowind);
    bool parse_geometry(uint32_t index, const std::string& type, Reader& r, std::string& error, bool old_morrowind);
    bool parse_material(uint32_t index, Reader& r, std::string& error);
    bool parse_alpha_property(uint32_t index, Reader& r, std::string& error);
    bool parse_texturing(uint32_t index, Reader& r, std::string& error, bool old_morrowind);
    bool parse_source_texture(uint32_t index, Reader& r, std::string& error, bool old_morrowind);
    bool parse_skin_data(uint32_t index, Reader& r, std::string& error, bool old_morrowind);
    bool parse_skin_instance(uint32_t index, Reader& r, std::string& error, bool old_morrowind);
    bool parse_controller(uint32_t index, const std::string& type, Reader& r, std::string& error, bool old_morrowind);
    bool skip_property(const std::string& type, Reader& r, std::string& error, bool old_morrowind);
    bool parse_bounding_volume(Reader& r, std::string& error, bool old_morrowind);

    static std::string hex(uint32_t value);
    static bool is_node_type(const std::string& type);
    static bool is_geometry_type(const std::string& type);
    static bool is_geometry_data_type(const std::string& type);
    static bool is_material_type(const std::string& type);
    static bool is_texturing_type(const std::string& type);
    static bool is_texture_type(const std::string& type);
    static bool is_skin_type(const std::string& type);
    static bool is_controller_type(const std::string& type);
};

} // namespace sunder::nif
