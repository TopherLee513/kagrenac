#include <wraithguard/core/tes3_navigation.hpp>

#include <sstream>

namespace wraithguard::tes3 {

NavigationGraph resolve_navigation_graph(const keening::tes3::PathGridRecord& source) {
    NavigationGraph result;
    result.cell_id = source.editor_id;
    result.width = source.width;
    result.height = source.height;
    result.points.reserve(source.points.size());
    result.point_valid.reserve(source.points.size());
    result.point_flags.reserve(source.points.size());
    for (const auto& point : source.points) {
        result.points.push_back({point.position.x, point.position.y, point.position.z});
        constexpr float kDeletedCoordinate = -2147483648.0f;
        result.point_valid.push_back(!(point.position.x == kDeletedCoordinate &&
                                       point.position.y == kDeletedCoordinate &&
                                       point.position.z == kDeletedCoordinate));
        result.point_flags.push_back(point.flags);
    }

    size_t edge_offset = 0;
    for (size_t source_index = 0; source_index < source.points.size(); ++source_index) {
        const auto& point = source.points[source_index];
        for (uint32_t connection = 0; connection < point.connection_count; ++connection) {
            if (edge_offset >= source.edges.size()) {
                std::ostringstream issue;
                issue << "PGRD " << source.editor_id << " point " << source_index
                      << " declares more PGRC connections than are available";
                result.issues.push_back(issue.str());
                result.valid = false;
                break;
            }

            const uint32_t target_index = source.edges[edge_offset++];
            if (target_index >= source.points.size()) {
                std::ostringstream issue;
                issue << "PGRD " << source.editor_id << " point " << source_index
                      << " references out-of-range point " << target_index;
                result.issues.push_back(issue.str());
                result.valid = false;
                continue;
            }
            if (result.point_valid[source_index] && result.point_valid[target_index])
                result.edges.push_back({static_cast<uint32_t>(source_index), target_index});
        }
    }

    if (edge_offset != source.edges.size()) {
        std::ostringstream issue;
        issue << "PGRD " << source.editor_id << " has "
              << (source.edges.size() - edge_offset) << " unclaimed PGRC connection indices";
        result.issues.push_back(issue.str());
        result.valid = false;
    }
    return result;
}

} // namespace wraithguard::tes3
