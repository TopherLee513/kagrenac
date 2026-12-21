#include <wraithguard/core/tes4_navigation.hpp>

#include <algorithm>
#include <sstream>

namespace wraithguard::tes4 {

NavigationGraph resolve_navigation_graph(const keening::tes4::PathgridRecord& source) {
    NavigationGraph result;
    result.form_id = source.form_id;
    result.cell_id = source.cell_id;
    result.points.reserve(source.points.size());
    result.point_connection_counts.reserve(source.points.size());

    for (const auto& point : source.points) {
        result.points.push_back({point.position.x, point.position.y, point.position.z});
        result.point_connection_counts.push_back(point.connection_count);
    }

    if (source.points.size() != source.declared_point_count) {
        std::ostringstream message;
        message << "PGRD " << source.form_id << " declares " << source.declared_point_count
                << " points but contains " << source.points.size();
        result.issues.push_back(message.str());
        result.valid = false;
    }

    for (size_t source_index = 0; source_index < source.points.size(); ++source_index) {
        const auto& point = source.points[source_index];
        if (point.connections.size() != point.connection_count) {
            std::ostringstream message;
            message << "PGRD " << source.form_id << " point " << source_index
                    << " declares " << static_cast<unsigned>(point.connection_count)
                    << " links but contains " << point.connections.size();
            result.issues.push_back(message.str());
            result.valid = false;
        }
        for (const int16_t target : point.connections) {
            if (target < 0 || static_cast<size_t>(target) >= source.points.size()) {
                std::ostringstream message;
                message << "PGRD " << source.form_id << " point " << source_index
                        << " references invalid point " << target;
                result.issues.push_back(message.str());
                result.valid = false;
                continue;
            }
            result.edges.push_back({static_cast<uint32_t>(source_index),
                                    static_cast<uint32_t>(target)});
        }
    }

    for (const auto& connection : source.inter_cell_connections) {
        if (connection.point >= source.points.size()) {
            std::ostringstream message;
            message << "PGRD " << source.form_id << " inter-cell connection references invalid point "
                    << connection.point;
            result.issues.push_back(message.str());
            result.valid = false;
            continue;
        }
        result.inter_cell_connections.push_back({
            connection.point,
            {connection.position.x, connection.position.y, connection.position.z}});
    }

    if (!source.unclaimed_connection_data.empty()) {
        std::ostringstream message;
        message << "PGRD " << source.form_id << " has "
                << source.unclaimed_connection_data.size() << " unclaimed PGRR bytes";
        result.issues.push_back(message.str());
        result.valid = false;
    }
    return result;
}

CellNavigation resolve_cell_navigation(const keening::tes4::CellRecord& cell,
                                       const keening::tes4::WorldData& world) {
    CellNavigation result;
    result.cell_id = cell.form_id;
    for (const auto pathgrid_id : cell.pathgrid_ids) {
        const auto found = std::find_if(world.pathgrids.begin(), world.pathgrids.end(),
            [pathgrid_id](const auto& pathgrid) { return pathgrid.form_id == pathgrid_id; });
        if (found == world.pathgrids.end()) {
            std::ostringstream message;
            message << "CELL " << cell.form_id << " references missing PGRD " << pathgrid_id;
            result.issues.push_back(message.str());
            continue;
        }
        if (found->cell_id != 0 && found->cell_id != cell.form_id) {
            std::ostringstream message;
            message << "CELL " << cell.form_id << " references PGRD " << pathgrid_id
                    << " whose containing CELL is " << found->cell_id;
            result.issues.push_back(message.str());
        }
        result.pathgrids.push_back(resolve_navigation_graph(*found));
    }
    return result;
}

} // namespace wraithguard::tes4
