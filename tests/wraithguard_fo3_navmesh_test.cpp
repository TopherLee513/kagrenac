#include <wraithguard/core/tes4_navigation.hpp>
#include <keening/core/esm_reader.hpp>
#include <keening/tes4/record_parser.hpp>

#include <cassert>
#include <iostream>
#include <set>

namespace {
keening::tes4::NavmeshRecord make_mesh(uint32_t id, uint32_t cell_id) {
    keening::tes4::NavmeshRecord mesh;
    mesh.form_id = id;
    mesh.cell_id = cell_id;
    mesh.declared_vertex_count = 4;
    mesh.declared_triangle_count = 2;
    mesh.vertices = {{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}};
    mesh.triangles = {
        {{0, 1, 2}, {0, -1, -1}, 0x1},
        {{0, 2, 3}, {0, -1, -1}, 0}};
    return mesh;
}
} // namespace

int main(int argc, char** argv) {
    using namespace keening::tes4;
    using namespace wraithguard::tes4;

    WorldData world;
    auto source = make_mesh(0x100, 0x200);
    source.declared_external_connection_count = 1;
    source.declared_door_count = 1;
    source.external_connections.push_back({{}, 0x101, 0});
    source.doors.push_back({0x300, 1, {}});
    source.cover_data = {};

    auto target = make_mesh(0x101, 0x201);
    target.declared_vertex_count = 4;
    target.declared_triangle_count = 1;
    target.triangles.resize(1);
    target.triangles[0].vertices = {0, 1, 2};
    target.triangles[0].edge_neighbors = {-1, -1, -1};
    world.navmeshes = {source, target};

    const auto resolved_world = resolve_navmesh_world(world);
    assert(resolved_world.meshes.size() == 2);
    const auto& graph = resolved_world.meshes[0];
    assert(graph.valid);
    assert(graph.cell_id == source.cell_id);
    assert(graph.vertices.size() == 4 && graph.triangles.size() == 2);
    assert(graph.edges[0].kind == NavmeshEdgeKind::External);
    assert(graph.edges[0].target_navmesh_id == target.form_id);
    assert(graph.edges[0].target_triangle == 0);
    assert(graph.edges[1].kind == NavmeshEdgeKind::Boundary);
    assert(graph.edges[3].kind == NavmeshEdgeKind::Local);
    assert(graph.edges[3].target_triangle == 0);
    assert(graph.doors.size() == 1 && graph.doors[0].reference_id == 0x300);

    world.navmeshes[0].external_connections[0].triangle = 8;
    world.navmeshes[0].triangles[1].vertices[0] = 9;
    world.navmeshes[0].triangles[1].edge_neighbors[0] = 7;
    world.navmeshes[0].doors[0].data = 9;
    const auto invalid_world = resolve_navmesh_world(world);
    assert(!invalid_world.meshes[0].valid);
    assert(invalid_world.issues.size() == 1);
    assert(invalid_world.meshes[0].issues.size() >= 4);

    world.navmeshes[0].external_connections[0].navmesh_id = 0x999;
    const auto missing_target = resolve_navmesh_world(world);
    assert(missing_target.issues.size() == 1);

    if (argc > 1) {
        keening::ESMReader reader;
        if (!reader.load_types(argv[1], std::set<std::string>{"NAVM"},
                               keening::GameId::Fo3)) {
            std::cerr << reader.last_error() << '\n';
            return 20;
        }
        WorldData retail;
        RecordParser parser;
        if (!parser.parse_all(reader, retail)) {
            std::cerr << "FO3 NAVM semantic parse failed\n";
            return 21;
        }
        const auto retail_world = resolve_navmesh_world(retail);
        size_t vertices = 0;
        size_t triangles = 0;
        size_t invalid_meshes = 0;
        size_t edges = 0;
        size_t doors = 0;
        for (const auto& mesh : retail_world.meshes) {
            vertices += mesh.vertices.size();
            triangles += mesh.triangles.size();
            edges += mesh.edges.size();
            doors += mesh.doors.size();
            invalid_meshes += static_cast<size_t>(!mesh.valid);
        }
        std::cout << "Retail FO3 NAVM audit: meshes=" << retail_world.meshes.size()
                  << " vertices=" << vertices << " triangles=" << triangles
                  << " edges=" << edges << " doors=" << doors
                  << " invalid_meshes=" << invalid_meshes
                  << " cross_link_issues=" << retail_world.issues.size() << '\n';
        size_t shown_issues = 0;
        for (const auto& mesh : retail_world.meshes) {
            if (mesh.valid) continue;
            for (const auto& issue : mesh.issues) {
                if (shown_issues++ == 10) break;
                std::cerr << issue << '\n';
            }
            if (shown_issues > 10) break;
        }
        if (invalid_meshes != 0 || !retail_world.issues.empty()) return 22;
    }
}
