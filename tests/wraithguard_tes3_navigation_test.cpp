#include <wraithguard/core/tes3_navigation.hpp>
#include <keening/core/esm_reader.hpp>
#include <keening/tes3/record_parser.hpp>

#include <iostream>

int main(int argc, char** argv) {
    keening::tes3::PathGridRecord source;
    source.editor_id = "Balmora";
    source.width = 2;
    source.height = 1;
    source.points = {
        {{10.0f, 20.0f, 30.0f}, 0x00000102, 2, 1, 0},
        {{40.0f, 50.0f, 60.0f}, 0x00000001, 1, 0, 0}
    };
    source.edges = {1, 1, 0};

    const auto graph = wraithguard::tes3::resolve_navigation_graph(source);
    if (!graph.valid || graph.cell_id != "Balmora" || graph.width != 2 || graph.height != 1 ||
        graph.points.size() != 2 || graph.point_flags != std::vector<uint8_t>{1, 0} ||
        graph.point_valid != std::vector<bool>{true, true} ||
        graph.edges.size() != 3 || graph.edges[0].from != 0 || graph.edges[0].to != 1 ||
        graph.edges[1].from != 0 || graph.edges[1].to != 1 ||
        graph.edges[2].from != 1 || graph.edges[2].to != 0) {
        std::cerr << "valid TES3 pathgrid did not resolve to its indexed graph\n";
        return 1;
    }

    source.edges.back() = 4;
    const auto invalid = wraithguard::tes3::resolve_navigation_graph(source);
    if (invalid.valid || invalid.edges.size() != 2 || invalid.issues.empty()) {
        std::cerr << "invalid TES3 pathgrid connection was not reported\n";
        return 2;
    }

    source.points[0].connection_count = 4;
    const auto truncated = wraithguard::tes3::resolve_navigation_graph(source);
    if (truncated.valid || truncated.issues.empty()) {
        std::cerr << "truncated TES3 pathgrid connection stream was not reported\n";
        return 3;
    }

    source.points[1].position = {-2147483648.0f, -2147483648.0f, -2147483648.0f};
    source.points[0].connection_count = 1;
    source.points[1].connection_count = 0;
    source.edges = {1};
    const auto with_sentinel = wraithguard::tes3::resolve_navigation_graph(source);
    if (!with_sentinel.valid || with_sentinel.point_valid != std::vector<bool>{true, false} ||
        !with_sentinel.edges.empty()) {
        std::cerr << "TES3 deleted-coordinate sentinel was not kept out of navigation edges\n";
        return 8;
    }

    if (argc > 1) {
        keening::ESMReader reader;
        if (!reader.load(argv[1])) {
            std::cerr << reader.last_error() << '\n';
            return 4;
        }
        keening::tes3::WorldData world;
        keening::tes3::RecordParser parser;
        if (!parser.parse_all(reader, world)) {
            std::cerr << "TES3 semantic parse failed\n";
            return 5;
        }

        size_t point_count = 0;
        size_t edge_count = 0;
        size_t invalid_count = 0;
        size_t sentinel_points = 0;
        for (const auto& pathgrid : world.pathgrids) {
            point_count += pathgrid.points.size();
            const auto parsed = wraithguard::tes3::resolve_navigation_graph(pathgrid);
            edge_count += parsed.edges.size();
            if (!parsed.valid) {
                ++invalid_count;
                if (invalid_count <= 5)
                    for (const auto& issue : parsed.issues) std::cerr << issue << '\n';
            }
            for (const auto& point : parsed.points) {
                constexpr float kDeletedCoordinate = -2147483648.0f;
                if (point.x == kDeletedCoordinate && point.y == kDeletedCoordinate &&
                    point.z == kDeletedCoordinate) {
                    ++sentinel_points;
                    continue;
                }
                if (point.x < -1.0e7f || point.x > 1.0e7f ||
                    point.y < -1.0e7f || point.y > 1.0e7f ||
                    point.z < -1.0e7f || point.z > 1.0e7f) {
                    std::cerr << "implausible decoded TES3 path point in " << pathgrid.editor_id
                              << ": " << point.x << ", " << point.y << ", " << point.z << '\n';
                    return 6;
                }
            }
        }
        std::cout << "Retail TES3 PGRD audit: grids=" << world.pathgrids.size()
                  << " points=" << point_count << " resolved_edges=" << edge_count
                  << " sentinel_points=" << sentinel_points
                  << " invalid_grids=" << invalid_count << '\n';
        if (invalid_count != 0) return 7;
    }
    return 0;
}
