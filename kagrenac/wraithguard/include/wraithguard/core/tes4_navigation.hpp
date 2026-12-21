#pragma once

#include <wraithguard/core/types.hpp>
#include <keening/tes4/records.hpp>

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace wraithguard::tes4 {

struct NavigationEdge {
    uint32_t from = 0;
    uint32_t to = 0;
};

struct InterCellConnection {
    uint16_t point = 0;
    types::Vector3 target_position;
};

/** Engine-neutral TES4 PGRD graph in original game coordinates and units. */
struct NavigationGraph {
    keening::tes4::FormID form_id = 0;
    keening::tes4::FormID cell_id = 0;
    std::vector<types::Vector3> points;
    std::vector<uint8_t> point_connection_counts;
    std::vector<NavigationEdge> edges;
    std::vector<InterCellConnection> inter_cell_connections;
    bool valid = true;
    std::vector<std::string> issues;
};

struct CellNavigation {
    keening::tes4::FormID cell_id = 0;
    std::vector<NavigationGraph> pathgrids;
    std::vector<std::string> issues;
};

enum class NavmeshEdgeKind : uint8_t { Boundary, Local, External };

struct NavmeshEdge {
    uint32_t from_triangle = 0;
    uint8_t edge_slot = 0;
    NavmeshEdgeKind kind = NavmeshEdgeKind::Boundary;
    keening::tes4::FormID target_navmesh_id = 0;
    uint32_t target_triangle = 0;
};

struct NavmeshTriangle {
    std::array<int16_t, 3> vertex_indices{};
    std::array<int16_t, 3> edge_neighbors{};
    uint32_t flags = 0;
};

struct NavmeshDoor {
    keening::tes4::FormID reference_id = 0;
    uint16_t triangle = 0;
};

struct NavmeshGraph {
    keening::tes4::FormID form_id = 0;
    keening::tes4::FormID cell_id = 0;
    std::vector<types::Vector3> vertices;
    std::vector<NavmeshTriangle> triangles;
    std::vector<NavmeshEdge> edges;
    std::vector<NavmeshDoor> doors;
    std::vector<int16_t> cover_data;
    std::vector<uint8_t> unknown_grid_data;
    bool valid = true;
    std::vector<std::string> issues;
};

struct NavmeshWorld {
    std::vector<NavmeshGraph> meshes;
    std::vector<std::string> issues;
};

/** Validate decoded point links and omit invalid edges from the portable graph. */
NavigationGraph resolve_navigation_graph(const keening::tes4::PathgridRecord& source);

/** Resolve only the PGRDs explicitly linked by this CELL's pathgrid IDs. */
CellNavigation resolve_cell_navigation(const keening::tes4::CellRecord& cell,
                                       const keening::tes4::WorldData& world);

/** Resolve FO3/FNV NAVM triangle topology while retaining source flags and data. */
NavmeshGraph resolve_navmesh_graph(const keening::tes4::NavmeshRecord& source);

/** Resolve the record set and validate cross-NAVM external triangle references. */
NavmeshWorld resolve_navmesh_world(const keening::tes4::WorldData& world);

} // namespace wraithguard::tes4
