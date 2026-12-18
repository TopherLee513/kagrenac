/**
 * @file sunder/include/sunder/terrain.hpp
 * @brief terrain.
 */

// sunder/include/sunder/terrain.hpp
#pragma once

#include "sunder/tes3_assets.hpp"
#include <functional>
#include <string>
#include <vector>

namespace sunder::terrain {

/**
 * Terrain processing utilities
 */
class TerrainProcessor {
public:
    /**
     * Decompress VHGT delta heights to a full heightmap
     * 
     * @param heights Delta-compressed height data
     * @param offset Base height offset
     * @param output Output heightmap (65x65 floats)
     * @param height_scale Scale factor for heights
     * @return true if successful
     */
    static bool decompress_vhgt(
        const std::vector<int8_t>& heights,
        float offset,
        std::vector<float>& output,
        float height_scale = 1.0f
    );
    
    /**
     * Convert VNML normal data to floating-point normals
     * 
     * @param normals Compressed normal data (65x65 * 3 int8_t)
     * @param output Output normals (65x65 * 3 floats)
     * @return true if successful
     */
    static bool decompress_normals(
        const std::vector<int8_t>& normals,
        std::vector<float>& output
    );
    
    /**
     * Generate vertex positions for a land tile in TES3 source units
     * 
     * @param land Land tile data
     * @param vertices Output vertex positions (x,y,z interleaved)
     * @param world_space Use world coordinates
     * @return true if successful
     */
    static bool generate_vertices(
        const tes3::LandTile& land,
        std::vector<float>& vertices,
        bool world_space = true
    );
    
    /**
     * Generate triangle indices for a land tile
     * 
     * @param indices Output triangle indices
     * @param row_major Whether to use row-major ordering
     * @return true if successful
     */
    static bool generate_indices(
        std::vector<uint32_t>& indices,
        bool row_major = true
    );
    
    /**
     * Generate UV coordinates for a land tile
     * 
     * @param uvs Output UV coordinates (u,v interleaved)
     * @param flip_v Flip V coordinate
     * @return true if successful
     */
    static bool generate_uvs(
        std::vector<float>& uvs,
        bool flip_v = true
    );
};

} // namespace sunder::terrain
