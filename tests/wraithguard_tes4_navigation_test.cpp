#include <wraithguard/core/tes4_navigation.hpp>

#include <cassert>

int main() {
    using namespace keening::tes4;
    using namespace wraithguard::tes4;

    PathgridRecord source;
    source.form_id = 0x400;
    source.cell_id = 0x200;
    source.declared_point_count = 3;
    source.points = {
        {{1.0f, 2.0f, 3.0f}, 1, {}, {1}},
        {{4.0f, 5.0f, 6.0f}, 1, {}, {2}},
        {{7.0f, 8.0f, 9.0f}, 0, {}, {}}};
    source.inter_cell_connections.push_back({2, {}, {10.0f, 11.0f, 12.0f}});

    const auto graph = resolve_navigation_graph(source);
    assert(graph.valid);
    assert(graph.form_id == source.form_id && graph.cell_id == source.cell_id);
    assert(graph.points.size() == 3 && graph.edges.size() == 2);
    assert(graph.edges[0].from == 0 && graph.edges[0].to == 1);
    assert(graph.edges[1].from == 1 && graph.edges[1].to == 2);
    assert(graph.inter_cell_connections.size() == 1);
    assert(graph.inter_cell_connections[0].point == 2);
    assert(graph.inter_cell_connections[0].target_position.z == 12.0f);

    source.points[0].connections = {-1, 7};
    const auto invalid_graph = resolve_navigation_graph(source);
    assert(!invalid_graph.valid && invalid_graph.edges.size() == 1);
    assert(invalid_graph.issues.size() == 3);

    CellRecord cell;
    cell.form_id = source.cell_id;
    cell.pathgrid_ids = {source.form_id, 0x999};
    WorldData world;
    world.pathgrids.push_back(source);
    const auto cell_navigation = resolve_cell_navigation(cell, world);
    assert(cell_navigation.cell_id == cell.form_id);
    assert(cell_navigation.pathgrids.size() == 1);
    assert(cell_navigation.pathgrids.front().form_id == source.form_id);
    assert(cell_navigation.issues.size() == 1);

    world.pathgrids.front().cell_id = 0x201;
    const auto mismatched_cell = resolve_cell_navigation(cell, world);
    assert(mismatched_cell.pathgrids.size() == 1);
    assert(mismatched_cell.issues.size() == 2);
}
