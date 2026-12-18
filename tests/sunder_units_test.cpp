#include <sunder/gltf_exporter.hpp>
#include <sunder/nif_converter.hpp>
#include <sunder/terrain.hpp>

#include <cmath>
#include <iostream>
#include <vector>

namespace {

bool near(float a, float b) {
    return std::abs(a - b) < 0.001f;
}

} // namespace

int main() {
    sunder::NIFConversionOptions nif_options;
    sunder::tes3::GLTFExportOptions gltf_options;
    if (!near(nif_options.unit_scale, 1.0f) || !near(gltf_options.unit_scale, 1.0f)) {
        std::cerr << "Sunder conversion defaults must preserve source units\n";
        return 1;
    }

    sunder::tes3::LandTile land;
    land.grid_x = 2;
    land.grid_y = -3;
    land.has_heights = true;
    land.heightmap.assign(65u * 65u, 64.0f);

    std::vector<float> vertices;
    if (!sunder::terrain::TerrainProcessor::generate_vertices(land, vertices, true) ||
        vertices.size() != 65u * 65u * 3u ||
        !near(vertices[0], 2.0f * sunder::tes3::LandTile::CELL_SIZE) ||
        !near(vertices[1], 64.0f) ||
        !near(vertices[2], -3.0f * sunder::tes3::LandTile::CELL_SIZE)) {
        std::cerr << "Terrain vertices were not kept in TES3 source units\n";
        return 1;
    }

    std::cout << "Sunder preserves source-space units and accepts caller-selected glTF scaling\n";
    return 0;
}
