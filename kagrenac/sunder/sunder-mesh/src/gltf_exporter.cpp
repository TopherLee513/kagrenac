/**
 * @file sunder/src/gltf_exporter.cpp
 * @brief gltf exporter.
 */

// sunder/src/gltf_exporter.cpp
// LAND (65×65) → glTF terrain tiles via GltfWriter.
#include "console_output.hpp"
#include "sunder/gltf_exporter.hpp"
#include "sunder/gltf_writer.hpp"
#include "sunder/tes3_units.hpp"

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>

namespace fs = std::filesystem;

namespace sunder::tes3 {

namespace {

constexpr int kLandSize = 65;          // samples per axis
constexpr float kCellSize = tes3_cell_size;
constexpr float kStep = tes3_land_step;
constexpr float kMissingLandHeight = -512.0f; // deterministic TES3 ocean-floor fallback

/** Decode VHGT-style delta heights into absolute heightmap if needed. */
bool ensure_heightmap(const LandTile& land,
                      std::vector<float>& out_hm,
                      float height_scale) {
    if (land.has_heights && land.heightmap.size() >= size_t(kLandSize * kLandSize)) {
        out_hm = land.heightmap;
        if (height_scale != 1.0f) {
            for (float& h : out_hm) h *= height_scale;
        }
        return true;
    }

    // Fallback: reconstruct from int8 deltas (Morrowind VHGT layout).
    // heights[0] is often unused here; height_offset is the SW corner absolute.
    // Row-major: each value is delta from previous; first of each row deltas from
    // the first sample of the previous row (classic TES3 VHGT).
    const size_t need = size_t(kLandSize * kLandSize);
    if (land.heights.size() < need && land.heights.size() < need - 1) {
        // Some valid TES3 LAND records intentionally omit VHGT. Morrowind
        // still has a physical cell there; represent it as a flat floor rather
        // than silently dropping the tile. The constant is deliberately kept
        // here in the engine-neutral terrain converter so every exporter gets
        // the same fallback.
        out_hm.assign(need, kMissingLandHeight * height_scale);
        return true;
    }

    out_hm.resize(need);
    const int8_t* src = land.heights.data();
    // Some dumps store exactly 65*65 deltas; others 1 + 65*65. Prefer full grid.
    size_t off = (land.heights.size() >= need + 1) ? 1 : 0;

    float row_start = land.height_offset;
    for (int y = 0; y < kLandSize; ++y) {
        float h = row_start;
        for (int x = 0; x < kLandSize; ++x) {
            if (x == 0 && y == 0) {
                h = land.height_offset;
            } else if (x == 0) {
                // first of row: delta from first of previous row
                h = row_start + float(src[off++]);
                row_start = h;
            } else {
                h = h + float(src[off++]);
            }
            out_hm[size_t(y * kLandSize + x)] = h * height_scale;
            if (off > land.heights.size()) return false;
        }
        if (y == 0) row_start = out_hm[0];
    }
    return true;
}

void apply_world_offset(std::vector<float>& vertices, int grid_x, int grid_y, float unit_scale) {
    const float ox = float(grid_x) * kCellSize * unit_scale;
    const float oz = float(grid_y) * kCellSize * unit_scale;
    for (size_t i = 0; i + 2 < vertices.size(); i += 3) {
        vertices[i]     += ox;
        vertices[i + 2] += oz;
    }
}

} // namespace

GLTFExporter::GLTFExporter() = default;
GLTFExporter::~GLTFExporter() = default;

void GLTFExporter::set_progress_callback(
    std::function<void(float, const std::string&)> callback) {
    m_progress = std::move(callback);
}

bool GLTFExporter::build_terrain_mesh(const LandTile& land,
                                      std::vector<float>& vertices,
                                      std::vector<float>& normals,
                                      std::vector<float>& uvs,
                                      std::vector<uint32_t>& indices,
                                      float unit_scale) {
    std::vector<float> hm;
    if (!ensure_heightmap(land, hm, unit_scale)) {
        return false;
    }

    vertices.clear();
    uvs.clear();
    indices.clear();
    normals.clear();

    vertices.reserve(size_t(kLandSize * kLandSize * 3));
    uvs.reserve(size_t(kLandSize * kLandSize * 2));

    for (int y = 0; y < kLandSize; ++y) {
        for (int x = 0; x < kLandSize; ++x) {
            const float h = hm[size_t(y * kLandSize + x)];
            // Local cell space: X east, Y up, Z north
            vertices.push_back(float(x) * kStep * unit_scale);
            vertices.push_back(h);
            vertices.push_back(float(y) * kStep * unit_scale);
            uvs.push_back(float(x) / 64.0f);
            uvs.push_back(float(y) / 64.0f);
        }
    }

    indices.reserve(size_t(64 * 64 * 6));
    for (int y = 0; y < kLandSize - 1; ++y) {
        for (int x = 0; x < kLandSize - 1; ++x) {
            const uint32_t i0 = uint32_t(y * kLandSize + x);
            const uint32_t i1 = i0 + 1;
            const uint32_t i2 = i0 + uint32_t(kLandSize);
            const uint32_t i3 = i2 + 1;
            // CCW for outward (up-ish) normals with Y-up
            indices.push_back(i0);
            indices.push_back(i2);
            indices.push_back(i1);
            indices.push_back(i1);
            indices.push_back(i2);
            indices.push_back(i3);
        }
    }

    // Prefer baked LAND normals when present (VNML, 65×65×3 int8)
    if (land.has_normals &&
        land.normals.size() >= size_t(kLandSize * kLandSize * 3)) {
        normals.resize(size_t(kLandSize * kLandSize * 3));
        for (size_t i = 0; i < size_t(kLandSize * kLandSize); ++i) {
            float nx = float(land.normals[i * 3 + 0]) / 127.0f;
            float ny = float(land.normals[i * 3 + 1]) / 127.0f;
            float nz = float(land.normals[i * 3 + 2]) / 127.0f;
            // VNML is often X/Z horizontal, Y up in TES space — match our Y-up
            const float len = std::sqrt(nx * nx + ny * ny + nz * nz);
            if (len > 1e-6f) {
                nx /= len;
                ny /= len;
                nz /= len;
            }
            normals[i * 3 + 0] = nx;
            normals[i * 3 + 1] = ny;
            normals[i * 3 + 2] = nz;
        }
    } else {
        normals.assign(vertices.size(), 0.0f);
        for (size_t i = 0; i + 2 < indices.size(); i += 3) {
            const uint32_t i0 = indices[i];
            const uint32_t i1 = indices[i + 1];
            const uint32_t i2 = indices[i + 2];
            const float* v0 = &vertices[i0 * 3];
            const float* v1 = &vertices[i1 * 3];
            const float* v2 = &vertices[i2 * 3];
            const float ax = v1[0] - v0[0], ay = v1[1] - v0[1], az = v1[2] - v0[2];
            const float bx = v2[0] - v0[0], by = v2[1] - v0[1], bz = v2[2] - v0[2];
            float nx = ay * bz - az * by;
            float ny = az * bx - ax * bz;
            float nz = ax * by - ay * bx;
            const float len = std::sqrt(nx * nx + ny * ny + nz * nz);
            if (len > 1e-6f) {
                nx /= len;
                ny /= len;
                nz /= len;
            }
            for (uint32_t idx : {i0, i1, i2}) {
                normals[idx * 3 + 0] += nx;
                normals[idx * 3 + 1] += ny;
                normals[idx * 3 + 2] += nz;
            }
        }
        for (size_t i = 0; i + 2 < normals.size(); i += 3) {
            float nx = normals[i], ny = normals[i + 1], nz = normals[i + 2];
            const float len = std::sqrt(nx * nx + ny * ny + nz * nz);
            if (len > 1e-6f) {
                normals[i] = nx / len;
                normals[i + 1] = ny / len;
                normals[i + 2] = nz / len;
            } else {
                normals[i + 1] = 1.0f;
            }
        }
    }

    return true;
}

bool GLTFExporter::export_land(const LandTile& land,
                               const std::string& output_path,
                               const GLTFExportOptions& options) {
    if (m_progress) m_progress(0.0f, "Building terrain " + land.grid_key());

    std::vector<float> vertices, normals, uvs;
    std::vector<uint32_t> indices;

    if (!build_terrain_mesh(land, vertices, normals, uvs, indices, options.unit_scale)) {
        std::cerr << "[GLTFExporter] no height data for LAND " << land.grid_key() << "\n";
        return false;
    }

    if (options.use_world_space) {
        apply_world_offset(vertices, land.grid_x, land.grid_y, options.unit_scale);
    }

    if (!options.include_normals) normals.clear();
    if (!options.include_uvs) uvs.clear();

    if (m_progress) m_progress(0.5f, "Writing " + land.grid_key());

    fs::create_directories(fs::path(output_path).parent_path());

    const std::string mesh_name = "Terrain_" + land.grid_key();
    const size_t total_indices = indices.size();

    GltfWriter writer;
    GltfAttributeData attrs;
    attrs.positions = std::move(vertices);
    attrs.normals = std::move(normals);
    attrs.uvs = std::move(uvs);
    writer.set_geometry(std::move(attrs), std::move(indices));

    GltfMaterialDesc material;
    material.name = "Terrain";
    material.base_color[0] = 0.45f;
    material.base_color[1] = 0.55f;
    material.base_color[2] = 0.35f;
    material.base_color[3] = 1.0f;
    material.roughness = 0.95f;
    material.metallic = 0.0f;
    const int material_idx = writer.add_material(material);

    GltfSubmesh submesh;
    submesh.name = mesh_name;
    submesh.index_start = 0;
    submesh.index_count = total_indices;
    submesh.material_index = material_idx;
    writer.add_mesh(mesh_name, {submesh}, mesh_name);

    const bool ok = writer.write(output_path, options.embed_buffers, /*binary=*/false,
                                 "Sunder GLTFExporter");
    if (m_progress) m_progress(1.0f, ok ? "Done" : "Failed");
    return ok;
}

bool GLTFExporter::export_lands(const std::vector<LandTile>& lands,
                                const std::string& output_dir,
                                const GLTFExportOptions& options) {
    fs::create_directories(output_dir);

    size_t exported = 0, skipped = 0, failed = 0;
    const size_t total = lands.size();
    if (total == 0) {
        kagrenac::console_output() << "[GLTFExporter] No LAND records (nothing to do).\n";
        return true;
    }

    for (size_t i = 0; i < total; ++i) {
        const auto& land = lands[i];
        const bool has_data = true; // Missing VHGT is represented by the ocean-floor fallback.
        (void)has_data;

        const std::string filename = land.grid_key() + ".gltf";
        const fs::path out_path = fs::path(output_dir) / filename;

        if (m_progress) {
            m_progress(float(i) / float(total), "Exporting " + filename);
        }

        if (export_land(land, out_path.string(), options)) {
            ++exported;
        } else {
            ++failed;
        }
    }

    kagrenac::console_output() << "[GLTFExporter] exported=" << exported
              << " skipped=" << skipped << " failed=" << failed << "\n";
    return failed == 0;
}

bool GLTFExporter::export_combined(const std::vector<LandTile>& lands,
                                   const std::string& output_path,
                                   const GLTFExportOptions& options) {
    if (lands.empty()) {
        kagrenac::console_output() << "[GLTFExporter] combined: no LANDs\n";
        return true;
    }

    if (m_progress) m_progress(0.0f, "Combined terrain mesh");

    std::vector<float> all_pos, all_nrm, all_uv;
    std::vector<uint32_t> all_idx;
    std::vector<GltfSubmesh> submeshes;

    size_t built = 0;
    for (size_t li = 0; li < lands.size(); ++li) {
        const auto& land = lands[li];
        std::vector<float> vertices, normals, uvs;
        std::vector<uint32_t> indices;
        if (!build_terrain_mesh(land, vertices, normals, uvs, indices, options.unit_scale)) {
            continue;
        }
        // Combined export is always world-space so tiles abut correctly.
        apply_world_offset(vertices, land.grid_x, land.grid_y, options.unit_scale);

        const uint32_t vbase = uint32_t(all_pos.size() / 3);
        all_pos.insert(all_pos.end(), vertices.begin(), vertices.end());
        if (options.include_normals)
            all_nrm.insert(all_nrm.end(), normals.begin(), normals.end());
        if (options.include_uvs)
            all_uv.insert(all_uv.end(), uvs.begin(), uvs.end());

        GltfSubmesh sm;
        sm.name = "Terrain_" + land.grid_key();
        sm.index_start = all_idx.size();
        for (uint32_t id : indices)
            all_idx.push_back(vbase + id);
        sm.index_count = indices.size();
        sm.material_index = 0;
        submeshes.push_back(sm);
        ++built;

        if (m_progress) {
            m_progress(0.8f * float(li + 1) / float(lands.size()),
                       "Combined " + land.grid_key());
        }
    }

    if (built == 0) {
        std::cerr << "[GLTFExporter] combined: no height data in any LAND\n";
        return false;
    }

    fs::create_directories(fs::path(output_path).parent_path());

    GltfWriter writer;
    GltfAttributeData attrs;
    attrs.positions = std::move(all_pos);
    attrs.normals = std::move(all_nrm);
    attrs.uvs = std::move(all_uv);
    writer.set_geometry(std::move(attrs), std::move(all_idx));

    GltfMaterialDesc material;
    material.name = "Terrain";
    material.base_color[0] = 0.45f;
    material.base_color[1] = 0.55f;
    material.base_color[2] = 0.35f;
    material.base_color[3] = 1.0f;
    material.roughness = 0.95f;
    writer.add_material(material);

    // One mesh node with many primitives (one per LAND)
    writer.add_mesh("TerrainCombined", submeshes, "TerrainCombined");

    const bool ok = writer.write(output_path, options.embed_buffers, false,
                                 "Sunder GLTFExporter");
    if (m_progress) m_progress(1.0f, ok ? "Combined done" : "Combined failed");
    return ok;
}

} // namespace sunder::tes3
