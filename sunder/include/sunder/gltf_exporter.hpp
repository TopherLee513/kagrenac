/**
 * @file sunder/include/sunder/gltf_exporter.hpp
 * @brief gltf exporter.
 */

// sunder/include/sunder/gltf_exporter.hpp
#pragma once

#include "sunder/tes3_assets.hpp"
#include <string>
#include <vector>
#include <functional>

namespace sunder::tes3 {

struct GLTFExportOptions {
    bool use_world_space = true;
    bool include_normals = true;
    bool include_uvs = true;
    /**
     * Uniform TES→Godot scale applied to heights AND XZ (cell step + world offset).
     * Default is @ref sunder::tes3_to_godot. Do not set height without XZ.
     */
    float height_scale = 1.0f / 69.99f;
    bool embed_buffers = true;
    bool generate_combined_mesh = false;  // Combine all cells into one GLTF
};

/**
 * Export LAND data to GLTF format using tinygltf.
 * Lives in Sunder because it's an asset conversion.
 */
class GLTFExporter {
public:
    GLTFExporter();
    ~GLTFExporter();

    // Export a single LAND to GLTF
    bool export_land(const LandTile& land, 
                     const std::string& output_path,
                     const GLTFExportOptions& options = GLTFExportOptions{});

    // Export all LANDs to GLTF (one file per cell)
    bool export_lands(const std::vector<LandTile>& lands,
                      const std::string& output_dir,
                      const GLTFExportOptions& options = GLTFExportOptions{});

    // Export all LANDs to a single combined GLTF
    bool export_combined(const std::vector<LandTile>& lands,
                         const std::string& output_path,
                         const GLTFExportOptions& options = GLTFExportOptions{});

    // Progress callback
    void set_progress_callback(std::function<void(float, const std::string&)> callback);

private:
    std::function<void(float, const std::string&)> m_progress;
    
    bool build_terrain_mesh(const LandTile& land, 
                            std::vector<float>& vertices,
                            std::vector<float>& normals,
                            std::vector<float>& uvs,
                            std::vector<uint32_t>& indices,
                            float height_scale);
};

} // namespace sunder::tes3