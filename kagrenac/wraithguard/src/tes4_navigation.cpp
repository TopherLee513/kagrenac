#include <wraithguard/core/tes4_navigation.hpp>

#include <algorithm>
#include <sstream>
#include <unordered_map>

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

NavmeshGraph resolve_navmesh_graph(const keening::tes4::NavmeshRecord& source) {
    NavmeshGraph result;
    result.form_id = source.form_id;
    result.cell_id = source.cell_id;
    result.cover_data = source.cover_data;
    result.unknown_grid_data = source.unknown_grid_data;
    result.vertices.reserve(source.vertices.size());
    result.triangles.reserve(source.triangles.size());
    result.doors.reserve(source.doors.size());

    for (const auto& vertex : source.vertices)
        result.vertices.push_back({vertex.x, vertex.y, vertex.z});

    const auto count_mismatch = [&](const char* field, uint32_t declared, size_t actual) {
        if (declared == actual) return;
        std::ostringstream message;
        message << "NAVM " << source.form_id << " declares " << declared << ' ' << field
                << " but contains " << actual;
        result.issues.push_back(message.str());
        result.valid = false;
    };
    count_mismatch("vertices", source.declared_vertex_count, source.vertices.size());
    count_mismatch("triangles", source.declared_triangle_count, source.triangles.size());
    count_mismatch("external connections", source.declared_external_connection_count,
                   source.external_connections.size());
    count_mismatch("cover entries", source.declared_cover_count, source.cover_data.size());
    count_mismatch("doors", source.declared_door_count, source.doors.size());

    for (size_t triangle_index = 0; triangle_index < source.triangles.size(); ++triangle_index) {
        const auto& triangle = source.triangles[triangle_index];
        result.triangles.push_back({triangle.vertices, triangle.edge_neighbors, triangle.flags});
        for (const int16_t vertex : triangle.vertices) {
            if (vertex < 0 || static_cast<size_t>(vertex) >= source.vertices.size()) {
                std::ostringstream message;
                message << "NAVM " << source.form_id << " triangle " << triangle_index
                        << " references invalid vertex " << vertex;
                result.issues.push_back(message.str());
                result.valid = false;
            }
        }

        for (uint8_t edge_slot = 0; edge_slot < 3; ++edge_slot) {
            const int16_t neighbor = triangle.edge_neighbors[edge_slot];
            const bool external = (triangle.flags & (uint32_t{1} << edge_slot)) != 0;
            if (!external && neighbor == -1) {
                result.edges.push_back({static_cast<uint32_t>(triangle_index), edge_slot,
                                        NavmeshEdgeKind::Boundary, 0, 0});
            } else if (external) {
                if (neighbor < 0 || static_cast<size_t>(neighbor) >= source.external_connections.size()) {
                    std::ostringstream message;
                    message << "NAVM " << source.form_id << " triangle " << triangle_index
                            << " edge " << static_cast<unsigned>(edge_slot)
                            << " references invalid external connection " << neighbor;
                    result.issues.push_back(message.str());
                    result.valid = false;
                    continue;
                }
                const auto& connection = source.external_connections[static_cast<size_t>(neighbor)];
                result.edges.push_back({static_cast<uint32_t>(triangle_index), edge_slot,
                                        NavmeshEdgeKind::External, connection.navmesh_id,
                                        connection.triangle});
            } else if (neighbor < -1 || static_cast<size_t>(neighbor) >= source.triangles.size()) {
                std::ostringstream message;
                message << "NAVM " << source.form_id << " triangle " << triangle_index
                        << " edge " << static_cast<unsigned>(edge_slot)
                        << " references invalid local triangle " << neighbor;
                result.issues.push_back(message.str());
                result.valid = false;
            } else {
                result.edges.push_back({static_cast<uint32_t>(triangle_index), edge_slot,
                                        NavmeshEdgeKind::Local, source.form_id,
                                        static_cast<uint32_t>(neighbor)});
            }
        }
    }

    for (const auto& door : source.doors) {
        result.doors.push_back({door.reference_id, door.data});
        if (door.data >= source.triangles.size()) {
            std::ostringstream message;
            message << "NAVM " << source.form_id << " door reference " << door.reference_id
                    << " points to invalid triangle " << door.data;
            result.issues.push_back(message.str());
            result.valid = false;
        }
    }
    return result;
}

NavmeshWorld resolve_navmesh_world(const keening::tes4::WorldData& world) {
    NavmeshWorld result;
    result.meshes.reserve(world.navmeshes.size());
    std::unordered_map<keening::tes4::FormID, size_t> mesh_index_by_id;
    for (const auto& source : world.navmeshes) {
        mesh_index_by_id[source.form_id] = result.meshes.size();
        result.meshes.push_back(resolve_navmesh_graph(source));
    }

    for (auto& mesh : result.meshes) {
        for (const auto& edge : mesh.edges) {
            if (edge.kind != NavmeshEdgeKind::External) continue;
            const auto target = mesh_index_by_id.find(edge.target_navmesh_id);
            if (target == mesh_index_by_id.end()) {
                std::ostringstream message;
                message << "NAVM " << mesh.form_id << " external edge targets missing NAVM "
                        << edge.target_navmesh_id;
                mesh.issues.push_back(message.str());
                mesh.valid = false;
                result.issues.push_back(message.str());
                continue;
            }
            const auto& target_mesh = result.meshes[target->second];
            if (edge.target_triangle >= target_mesh.triangles.size()) {
                std::ostringstream message;
                message << "NAVM " << mesh.form_id << " external edge targets triangle "
                        << edge.target_triangle << " outside NAVM " << edge.target_navmesh_id;
                mesh.issues.push_back(message.str());
                mesh.valid = false;
                result.issues.push_back(message.str());
            }
        }
    }
    return result;
}

} // namespace wraithguard::tes4
