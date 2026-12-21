#pragma once

#include <wraithguard/core/types.hpp>
#include <keening/tes3/records.hpp>

#include <cstdint>
#include <string>
#include <vector>

namespace wraithguard::tes3 {

struct NavigationEdge {
    uint32_t from = 0;
    uint32_t to = 0;
};

/** Engine-neutral view of a TES3 PGRD graph in original game coordinates. */
struct NavigationGraph {
    std::string cell_id;
    int32_t width = 0;
    int32_t height = 0;
    std::vector<types::Vector3> points;
    std::vector<bool> point_valid;
    std::vector<uint8_t> point_flags;
    std::vector<NavigationEdge> edges;
    bool valid = true;
    std::vector<std::string> issues;
};

/**
 * Rebuild indexed point connections from TES3's per-point counts and PGRC
 * stream. Invalid references are reported and omitted from the edge list;
 * valid source points and their original game-space coordinates are retained.
 */
NavigationGraph resolve_navigation_graph(const keening::tes3::PathGridRecord& source);

} // namespace wraithguard::tes3
