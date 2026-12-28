#pragma once

#include <keening/tes4/records.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace wraithguard::tes4 {

inline constexpr std::size_t land_quadrant_vertex_side = 17;
inline constexpr std::size_t land_quadrant_vertex_count =
    land_quadrant_vertex_side * land_quadrant_vertex_side;
inline constexpr std::size_t land_grid_vertex_side = 33;
inline constexpr std::size_t land_grid_vertex_count = land_grid_vertex_side * land_grid_vertex_side;
inline constexpr std::size_t land_max_vertex_layers = 8;
inline constexpr float land_cell_size = 4096.0f;
inline constexpr float land_vertex_spacing = land_cell_size / 32.0f;

struct TerrainVertexPosition {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f; // TES4 Gamebryo source-space elevation (Z-up).
};

enum class TerrainMeshStatus : uint8_t {
    Ready,
    MissingHeights,
    InvalidHeightCount,
    NonFiniteHeight
};

/** Engine-neutral TES4 LAND grid mesh in source-game coordinates (Z is elevation). */
struct TerrainMesh {
    TerrainMeshStatus status = TerrainMeshStatus::MissingHeights;
    std::vector<TerrainVertexPosition> vertices;
    std::vector<uint32_t> triangle_indices;
};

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

struct TerrainTextureBinding {
    keening::tes4::FormID form_id = 0;
    std::string editor_id;
    std::vector<std::string> texture_paths;
};

struct CellTerrain {
    keening::tes4::FormID cell_id = 0;
    keening::tes4::FormID land_id = 0;
    keening::tes4::FormID worldspace_id = 0;
    int32_t grid_x = 0;
    int32_t grid_y = 0;
    TerrainMesh mesh;
    std::array<TerrainQuadrantBlend, 4> quadrant_blends{};
    std::map<keening::tes4::FormID, TerrainTextureBinding> terrain_textures;
    std::vector<std::string> diagnostics;
};

/** Resolve LAND BTXT/ATXT/VTXT data into normalized per-vertex texture weights.
 *
 * VTXT positions address the LAND 33x33 vertex grid. Each 17x17 quadrant
 * shares the center-edge vertices with adjacent quadrants. When a vertex has
 * more contributors than the renderer's eight texture channels, the strongest
 * weights are retained and renormalized; truncation is reported to the caller.
 */
TerrainQuadrantBlend resolve_land_quadrant_blend(
    const keening::tes4::LandRecord& land, uint8_t quadrant);

/** Build 33x33 LAND vertices and upward-wound triangles from Keening's VHGT samples. */
[[nodiscard]] TerrainMesh build_land_mesh(const keening::tes4::LandRecord& land);

/** Resolve the CELL's linked LAND (or Keening's indexed CELL association) and build its data. */
[[nodiscard]] CellTerrain resolve_cell_terrain(
    const keening::tes4::WorldData& world, const keening::tes4::CellRecord& cell);

} // namespace wraithguard::tes4
