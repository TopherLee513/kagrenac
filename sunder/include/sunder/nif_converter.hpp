/**
 * @file sunder/include/sunder/nif_converter.hpp
 * @brief NIF parsing, mesh extraction, and glTF conversion interfaces.
 */

// sunder/include/sunder/nif_converter.hpp
#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>
#include "sunder/scene.hpp"

namespace sunder {

// Forward declarations
struct GltfMaterialDesc;
struct NIFConversionOptions;

// ─── NIF Material ─────────────────────────────────────────────────────────

struct NIFMaterial {
    std::string name;
    float ambient[3] = {0.2f, 0.2f, 0.2f};
    float diffuse[3] = {1.0f, 1.0f, 1.0f};
    float specular[3] = {0.0f, 0.0f, 0.0f};
    float emissive[3] = {0.0f, 0.0f, 0.0f};
    float alpha = 1.0f;
    float specular_power = 10.0f;
    std::string base_texture;
    std::string normal_texture;
    std::string glow_texture;
    std::string environment_texture;
};

// ─── NIF Mesh ─────────────────────────────────────────────────────────────

struct NIFMesh {
    std::string name;
    std::vector<float> vertices;
    std::vector<float> normals;
    std::vector<float> uvs;
    std::vector<float> colors;
    std::vector<uint32_t> indices;
    std::vector<NIFMaterial> materials;
    std::vector<std::string> texture_paths;
    bool has_skin = false;
    std::vector<float> bone_weights;
    std::vector<uint32_t> bone_indices;
    std::vector<std::string> bone_names;
    std::vector<std::vector<float>> bone_matrices;
    int lod_level = 0;
    float lod_distance = 0.0f;
    bool is_collision = false;
};

// ─── NIF Node ─────────────────────────────────────────────────────────────

struct NIFNode {
    std::string name;
    float translation[3] = {0.0f, 0.0f, 0.0f};
    float rotation[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    float scale = 1.0f;
    std::vector<std::unique_ptr<NIFNode>> children;
    std::vector<NIFMesh> meshes;
    bool is_collision = false;
    bool is_animation = false;
    bool is_skin = false;
};

// ─── NIF Info ─────────────────────────────────────────────────────────────

struct NIFInfo {
    std::string version;
    uint32_t version_number = 0;
    uint32_t user_version = 0;
    uint32_t num_blocks = 0;
    std::unique_ptr<NIFNode> root;
    std::map<std::string, std::string> texture_lookup;
    bool has_collision = false;
    bool has_skin = false;
    bool has_animation = false;
};

// ─── Progress Callback ──────────────────────────────────────────────────

using NIFProgressCallback = std::function<void(float progress, const std::string& stage)>;

// ─── Conversion Options ─────────────────────────────────────────────────

struct NIFConversionOptions {
    bool export_collision_separate = true;      // Separate file for collision
    bool export_collision_combined = false;     // Include collision as child node
    bool embed_textures = false;                // Embed texture data in glTF
    bool optimize_meshes = true;                // Merge/optimize meshes
    float collision_opacity = 0.3f;             // Alpha for collision meshes
    std::string collision_color = "00ff00";     // Hex color for collision
    /** Scale source-space positions for the target glTF consumer. */
    float unit_scale = 1.0f;
};

// ─── NIF Converter ──────────────────────────────────────────────────────

class NIFConverter {
public:
    NIFConverter();
    ~NIFConverter();

    // ─── Parsing ───────────────────────────────────────────────────────────
    
    /**
     * Parse a NIF file from disk
     * @param path Path to the NIF file
     * @param info Output structure containing parsed data
     * @param progress Progress callback
     * @return true on success
     */
    bool parse(const std::string& path, NIFInfo& info, NIFProgressCallback progress = nullptr);
    
    /**
     * Parse NIF data from memory
     * @param data Raw NIF file data
     * @param info Output structure containing parsed data
     * @param progress Progress callback
     * @return true on success
     */
    bool parse(const std::vector<uint8_t>& data, NIFInfo& info, NIFProgressCallback progress = nullptr);
    
    /**
     * Parse NIF data into a scene graph structure
     * @param data Raw NIF file data
     * @param scene Output scene structure
     * @param progress Progress callback
     * @return true on success
     */
    bool parse_scene(const std::vector<uint8_t>& data, scene::Scene& scene, NIFProgressCallback progress = nullptr);
    
    /**
     * Parse a NIF file into a scene graph structure
     * @param path Path to the NIF file
     * @param scene Output scene structure
     * @param progress Progress callback
     * @return true on success
     */
    bool parse_scene(const std::string& path, scene::Scene& scene, NIFProgressCallback progress = nullptr);
    
    // ─── Conversion ──────────────────────────────────────────────────────
    
    /**
     * Convert parsed NIF to glTF
     * @param info Parsed NIF info
     * @param output_path Path for the output glTF file
     * @param progress Progress callback
     * @param options Conversion options
     * @return true on success
     */
    bool to_gltf(const NIFInfo& info, const std::string& output_path, 
                 NIFProgressCallback progress = nullptr,
                 const NIFConversionOptions& options = NIFConversionOptions{});
    
    /**
     * Convert NIF file to glTF (parses and converts in one step)
     * @param nif_path Path to the NIF file
     * @param output_path Path for the output glTF file
     * @param progress Progress callback
     * @param options Conversion options
     * @return true on success
     */
    bool to_gltf(const std::string& nif_path, const std::string& output_path, 
                 NIFProgressCallback progress = nullptr,
                 const NIFConversionOptions& options = NIFConversionOptions{});
    
    // ─── Inspection ──────────────────────────────────────────────────────
    
    /**
     * Show the structure of a NIF file as a string
     * @param path Path to the NIF file
     * @return String containing the structure
     */
    std::string show_structure(const std::string& path);
    
    /**
     * Show the structure of NIF data as a string
     * @param data Raw NIF file data
     * @return String containing the structure
     */
    std::string show_structure(const std::vector<uint8_t>& data);
    
    /**
     * Get the last error message
     * @return Last error string
     */
    const std::string& last_error() const;
    
    // ─── Texture Handling ────────────────────────────────────────────────
    
    /**
     * Set a texture manifest for resolving texture paths
     * @param manifest Map of original path -> resolved path
     */
    void set_texture_manifest(const std::map<std::string, std::string>& manifest);
    
    /**
     * Set search paths for finding textures
     * @param paths List of directories to search
     */
    void set_texture_search_paths(const std::vector<std::string>& paths);
    
    /**
     * Set a custom texture converter function
     * @param converter Function that takes a texture path and returns a resolved path
     */
    void set_texture_converter(std::function<std::string(const std::string&)> converter);
    
    /**
     * Extract collision meshes from a parsed NIF
     * @param info Parsed NIF info
     * @param collision_mesh Output collision mesh
     * @return true if collision mesh was found
     */
    bool extract_collision(const NIFInfo& info, NIFMesh& collision_mesh);

private:
    struct Impl;
    std::unique_ptr<Impl> pimpl;

    // ─── Internal Helper Methods ─────────────────────────────────────────
    
    /**
     * Build a glTF mesh from a collection of NIF meshes
     * @param meshes Collection of NIF meshes to combine
     * @param output_path Path for the output file
     * @param mesh_name Name for the resulting mesh
     * @param cb Progress callback
     * @param is_collision Whether this is a collision mesh
     * @param collision_opacity Opacity for collision meshes
     * @return true on success
     */
    bool build_gltf_mesh(const std::vector<const NIFMesh*>& meshes,
                         const std::string& output_path,
                         const std::string& mesh_name,
                         NIFProgressCallback cb,
                         bool is_collision = false,
                         float collision_opacity = 0.3f,
                         float unit_scale = 1.0f);
    
    /**
     * Build a combined glTF with both render and collision meshes
     * @param render_meshes Collection of render meshes
     * @param collision_meshes Collection of collision meshes
     * @param output_path Path for the output file
     * @param cb Progress callback
     * @param options Conversion options
     * @return true on success
     */
    bool build_combined_gltf(const std::vector<const NIFMesh*>& render_meshes,
                             const std::vector<const NIFMesh*>& collision_meshes,
                             const std::string& output_path,
                             NIFProgressCallback cb,
                             const NIFConversionOptions& options);
    
    /**
     * Recursively collect meshes from a node tree
     * @param node Current node to process
     * @param render_meshes Output collection of render meshes
     * @param collision_meshes Output collection of collision meshes
     * @param parent_collision Whether the parent is a collision node
     */
    void collect_meshes(const NIFNode& node, 
                        std::vector<const NIFMesh*>& render_meshes,
                        std::vector<const NIFMesh*>& collision_meshes,
                        bool parent_collision = false);
    
    /**
     * Resolve a texture path using manifest, search paths, and converter
     * @param path Original texture path
     * @return Resolved texture path
     */
    std::string resolve_texture(const std::string& path) const;
    
    /**
     * Create a glTF material description from a NIF material
     * @param mat NIF material
     * @param is_collision Whether this is a collision material
     * @param opacity Opacity value
     * @return glTF material description
     */
    GltfMaterialDesc create_material_desc(const NIFMaterial& mat, bool is_collision = false, float opacity = 0.3f);
};

} // namespace sunder
