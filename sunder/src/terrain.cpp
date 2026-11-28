/**
 * @file sunder/src/terrain.cpp
 * @brief terrain.
 */

// sunder/src/terrain.cpp
#include "sunder/terrain.hpp"
#include "sunder/world_scale.hpp"
#include <cmath>
#include <algorithm>

namespace sunder::terrain {

constexpr int SAMPLE_SIZE = 65;
constexpr float CELL_SIZE = tes3_cell_size;
constexpr float STEP_SIZE = tes3_land_step;

bool TerrainProcessor::decompress_vhgt(
    const std::vector<int8_t>& heights,
    float offset,
    std::vector<float>& output,
    float height_scale) {
    
    const size_t need = static_cast<size_t>(SAMPLE_SIZE) * SAMPLE_SIZE;
    output.resize(need);
    
    // VHGT data can be 65*65 deltas or 1 + 65*65 deltas
    size_t src_offset = (heights.size() >= need + 1) ? 1 : 0;
    size_t dst = 0;
    
    float row_start = offset;
    
    for (int y = 0; y < SAMPLE_SIZE; ++y) {
        float h = row_start;
        for (int x = 0; x < SAMPLE_SIZE; ++x) {
            if (x == 0 && y == 0) {
                h = offset;
            } else if (x == 0) {
                // First of row: delta from first of previous row
                if (src_offset >= heights.size()) return false;
                h = row_start + static_cast<float>(heights[src_offset++]);
                row_start = h;
            } else {
                if (src_offset >= heights.size()) return false;
                h = h + static_cast<float>(heights[src_offset++]);
            }
            output[dst++] = h * height_scale;
        }
        if (y == 0) row_start = output[0];
    }
    
    return dst == need;
}

bool TerrainProcessor::decompress_normals(
    const std::vector<int8_t>& normals,
    std::vector<float>& output) {
    
    const size_t count = static_cast<size_t>(SAMPLE_SIZE) * SAMPLE_SIZE;
    const size_t need = count * 3;
    
    if (normals.size() < need) return false;
    
    output.resize(need);
    
    for (size_t i = 0; i < count; ++i) {
        float nx = static_cast<float>(normals[i * 3]) / 127.0f;
        float ny = static_cast<float>(normals[i * 3 + 1]) / 127.0f;
        float nz = static_cast<float>(normals[i * 3 + 2]) / 127.0f;
        
        // Normalize
        float len = std::sqrt(nx * nx + ny * ny + nz * nz);
        if (len > 1e-6f) {
            nx /= len;
            ny /= len;
            nz /= len;
        }
        
        output[i * 3] = nx;
        output[i * 3 + 1] = ny;
        output[i * 3 + 2] = nz;
    }
    
    return true;
}

bool TerrainProcessor::generate_vertices(
    const tes3::LandTile& land,
    std::vector<float>& vertices,
    bool world_space) {
    
    std::vector<float> heightmap;
    if (land.has_heights && !land.heightmap.empty()) {
        heightmap = land.heightmap;
    } else if (!land.heights.empty()) {
        if (!decompress_vhgt(land.heights, land.height_offset, heightmap)) {
            return false;
        }
    } else {
        return false;
    }
    
    const size_t count = static_cast<size_t>(SAMPLE_SIZE) * SAMPLE_SIZE;
    vertices.resize(count * 3);
    
    float world_x = static_cast<float>(land.grid_x) * CELL_SIZE;
    float world_z = static_cast<float>(land.grid_y) * CELL_SIZE;
    
    for (int y = 0; y < SAMPLE_SIZE; ++y) {
        for (int x = 0; x < SAMPLE_SIZE; ++x) {
            size_t idx = static_cast<size_t>(y * SAMPLE_SIZE + x);
            float local_x = static_cast<float>(x) * STEP_SIZE;
            float local_z = static_cast<float>(y) * STEP_SIZE;
            
            vertices[idx * 3] = (world_space ? local_x + world_x : local_x) * tes3_to_godot;
            vertices[idx * 3 + 1] = heightmap[idx] * tes3_to_godot;
            vertices[idx * 3 + 2] = (world_space ? local_z + world_z : local_z) * tes3_to_godot;
        }
    }
    
    return true;
}

bool TerrainProcessor::generate_indices(
    std::vector<uint32_t>& indices,
    bool row_major) {
    
    const int vertices_per_row = SAMPLE_SIZE;
    const size_t num_triangles = static_cast<size_t>(SAMPLE_SIZE - 1) * (SAMPLE_SIZE - 1) * 2;
    indices.resize(num_triangles * 3);
    
    size_t idx = 0;
    for (int y = 0; y < SAMPLE_SIZE - 1; ++y) {
        for (int x = 0; x < SAMPLE_SIZE - 1; ++x) {
            uint32_t i0 = static_cast<uint32_t>(y * vertices_per_row + x);
            uint32_t i1 = i0 + 1;
            uint32_t i2 = i0 + static_cast<uint32_t>(vertices_per_row);
            uint32_t i3 = i2 + 1;
            
            if (row_major) {
                // Two triangles per quad
                indices[idx++] = i0;
                indices[idx++] = i2;
                indices[idx++] = i1;
                
                indices[idx++] = i1;
                indices[idx++] = i2;
                indices[idx++] = i3;
            } else {
                indices[idx++] = i0;
                indices[idx++] = i1;
                indices[idx++] = i2;
                
                indices[idx++] = i1;
                indices[idx++] = i3;
                indices[idx++] = i2;
            }
        }
    }
    
    return idx == indices.size();
}

bool TerrainProcessor::generate_uvs(
    std::vector<float>& uvs,
    bool flip_v) {
    
    const size_t count = static_cast<size_t>(SAMPLE_SIZE) * SAMPLE_SIZE;
    uvs.resize(count * 2);
    
    const float step = 1.0f / (SAMPLE_SIZE - 1);
    
    for (int y = 0; y < SAMPLE_SIZE; ++y) {
        for (int x = 0; x < SAMPLE_SIZE; ++x) {
            size_t idx = static_cast<size_t>(y * SAMPLE_SIZE + x);
            uvs[idx * 2] = static_cast<float>(x) * step;
            uvs[idx * 2 + 1] = flip_v ? (1.0f - static_cast<float>(y) * step) : (static_cast<float>(y) * step);
        }
    }
    
    return true;
}

} // namespace sunder::terrain
