#pragma once

#include <wraithguard/core/types.hpp>
#include <keening/tes4/records.hpp>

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

/** Validate decoded point links and omit invalid edges from the portable graph. */
NavigationGraph resolve_navigation_graph(const keening::tes4::PathgridRecord& source);

/** Resolve only the PGRDs explicitly linked by this CELL's pathgrid IDs. */
CellNavigation resolve_cell_navigation(const keening::tes4::CellRecord& cell,
                                       const keening::tes4::WorldData& world);

} // namespace wraithguard::tes4
