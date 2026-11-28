/**
 * @file sunder/include/sunder/tes3_assets.hpp
 * @brief tes3 assets.
 */

// sunder/include/sunder/tes3_assets.hpp
#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace sunder::tes3 {

/**
 * TES3 LAND (terrain) tile structure.
 * 
 * Morrowind exterior cells are 8192x8192 units (roughly 65x65 height samples).
 * Each LAND record represents one exterior cell's terrain data.
 * 
 * Grid coordinates: (grid_x, grid_y) where positive X = east, positive Y = north
 * Cell size: 8192 units (about 256 feet in Morrowind scale)
 * Height samples: 65x65 grid with 128 unit spacing between samples
 * 
 * Data sources:
 *   - VHGT: Delta-compressed height data (int8_t values)
 *   - VNML: Normal vectors (int8_t values, 3 components per vertex)
 *   - VCLR: Vertex colors (RGBA)
 *   - VTEX: Texture indices for the 64x64 texture grid
 */
struct LandTile {
    // ─── Grid Position ──────────────────────────────────────────────
    int grid_x = 0;          ///< Cell X coordinate (exterior cell index)
    int grid_y = 0;          ///< Cell Y coordinate (exterior cell index)
    
    // ─── Flags ──────────────────────────────────────────────────────
    uint32_t flags = 0;      ///< LAND flags (unused in vanilla)
    
    // ─── Height Data ────────────────────────────────────────────────
    float height_offset = 0.0f;  ///< Base height offset (SW corner)
    std::vector<int8_t> heights; ///< VHGT delta-compressed heights (65x65 or 1+65x65)
    std::vector<float> heightmap; ///< Decompressed full height grid (65x65 floats)
    bool has_heights = false;
    
    // ─── Normal Data ─────────────────────────────────────────────────
    std::vector<int8_t> normals; ///< VNML normal vectors (65x65 * 3 int8_t)
    bool has_normals = false;
    
    // ─── Vertex Colors ──────────────────────────────────────────────
    std::vector<uint32_t> colors; ///< VCLR vertex colors (RGBA, 65x65)
    bool has_colors = false;
    
    // ─── Texture Data ──────────────────────────────────────────────
    std::vector<uint16_t> texture_indices; ///< VTEX indices (64x64 grid)
    bool has_textures = false;
    
    // ─── World Map ──────────────────────────────────────────────────
    std::vector<uint8_t> world_map; ///< World map data (unused in modern)
    bool has_world_map = false;
    
    // ─── Convenience ────────────────────────────────────────────────
    static constexpr int SAMPLE_SIZE = 65;      ///< Samples per axis
    static constexpr int TEXTURE_SIZE = 64;     ///< Texture tiles per axis
    static constexpr float CELL_SIZE = 8192.0f; ///< Cell size in world units
    static constexpr float STEP_SIZE = 128.0f;  ///< Step between samples
    
    /**
     * Get the unique key for this land tile (e.g., "0_0", "-1_2")
     */
    std::string grid_key() const {
        return std::to_string(grid_x) + "_" + std::to_string(grid_y);
    }
    
    /**
     * Check if this tile has valid height data
     */
    bool has_valid_height_data() const {
        return has_heights || !heights.empty();
    }
    
    /**
     * Get the world-space center position of this tile
     */
    void world_center(float& x, float& y, float& z) const {
        x = static_cast<float>(grid_x) * CELL_SIZE;
        z = static_cast<float>(grid_y) * CELL_SIZE;
        y = height_offset; // Approximate
    }
    
    /**
     * Get the number of height samples (should be 65x65 = 4225)
     */
    size_t sample_count() const {
        return static_cast<size_t>(SAMPLE_SIZE) * SAMPLE_SIZE;
    }
    
    /**
     * Get the number of texture tiles (64x64 = 4096)
     */
    size_t texture_count() const {
        return static_cast<size_t>(TEXTURE_SIZE) * TEXTURE_SIZE;
    }
};

/**
 * LTEX (Land Texture) record - defines a terrain texture layer
 */
struct LandTexture {
    std::string editor_id;       ///< Editor ID (e.g., "AI_BC_Snow_01")
    std::string texture_path;    ///< Path to texture file
    int index = 0;               ///< Texture index (0-based)
    bool used = false;           ///< Whether this texture is referenced
};

/**
 * Texture atlas for terrain tiles
 */
struct TerrainAtlas {
    int width = 0;
    int height = 0;
    int tile_size = 256;         ///< Size of each texture tile in atlas
    std::vector<uint8_t> pixels; ///< RGBA pixel data
    std::map<int, int> texture_map; ///< LTEX index -> atlas position
    
    /**
     * Get UV coordinates for a texture index
     */
    void get_uv(int tex_index, float& u, float& v, bool flip_y = true) const {
        auto it = texture_map.find(tex_index);
        if (it == texture_map.end()) {
            u = 0.0f;
            v = 0.0f;
            return;
        }
        int pos = it->second;
        int cols = width / tile_size;
        int tx = pos % cols;
        int ty = pos / cols;
        u = static_cast<float>(tx * tile_size) / width;
        v = static_cast<float>((flip_y ? (height - ty * tile_size - tile_size) : (ty * tile_size))) / height;
    }
};

/**
 * Terrain conversion options
 */
struct TerrainExportOptions {
    bool use_world_space = true;       ///< Use world coordinates instead of local
    bool include_normals = true;       ///< Include vertex normals
    bool include_uvs = true;           ///< Include UV coordinates
    float height_scale = 1.0f;         ///< Scale height values
    bool embed_buffers = true;         ///< Embed buffers in GLTF
    bool generate_combined = false;    ///< Generate combined mesh
    bool generate_atlas = true;        ///< Generate texture atlas
    bool use_heightmap = true;         ///< Use decompressed heightmap
    bool fix_vertex_order = true;      ///< Fix triangle winding order
    int atlas_tile_size = 256;         ///< Size of each texture tile in atlas
};

} // namespace sunder::tes3