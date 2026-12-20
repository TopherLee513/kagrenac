#pragma once

#include <keening/tes4/records.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace wraithguard::tes4 {

inline constexpr std::size_t land_quadrant_vertex_side = 17;
inline constexpr std::size_t land_quadrant_vertex_count =
    land_quadrant_vertex_side * land_quadrant_vertex_side;
inline constexpr std::size_t land_max_vertex_layers = 4;

struct TerrainTextureWeight {
    keening::tes4::FormID texture_id = 0;
    float weight = 0.0f;
};

struct TerrainVertexBlend {
    std::array<TerrainTextureWeight, land_max_vertex_layers> layers{};
};

struct TerrainQuadrantBlend {
    std::array<TerrainVertexBlend, land_quadrant_vertex_count> vertices{};
    std::size_t invalid_vertex_indices = 0;
    std::size_t truncated_vertex_layers = 0;
};

/** Resolve LAND BTXT/ATXT/VTXT data into normalized per-vertex texture weights.
 *
 * VTXT positions address the LAND 33x33 vertex grid. Each 17x17 quadrant
 * shares the center-edge vertices with adjacent quadrants. When a vertex has
 * more contributors than the renderer's four texture channels, the strongest
 * weights are retained and renormalized; truncation is reported to the caller.
 */
TerrainQuadrantBlend resolve_land_quadrant_blend(
    const keening::tes4::LandRecord& land, uint8_t quadrant);

} // namespace wraithguard::tes4
