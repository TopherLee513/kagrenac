/**
 * @file sunder/include/sunder/gltf_writer.hpp
 * @brief glTF and GLB geometry, material, and resource writer.
 */

// sunder/include/sunder/gltf_writer.hpp
#pragma once

#include <string>
#include <vector>
#include <memory>
#include <cstdint>

namespace sunder {

// Shared vertex attribute buffers. All meshes/submeshes registered against
// a single GltfWriter index into these same arrays, so positions/normals/
// uvs are stored once even when multiple logical meshes (e.g. NIF render
// geometry + collision geometry, or a terrain grid) are written to the
// same file.
struct GltfAttributeData {
    std::vector<float> positions;  // xyz interleaved, required
    std::vector<float> normals;    // xyz interleaved, optional (empty = omit)
    std::vector<float> uvs;        // uv interleaved, optional (empty = omit)
};

// One contiguous sub-range of the shared index buffer, drawn as its own
// primitive with its own material. index_start/index_count are indices
// into the flat index array passed to set_geometry (not byte offsets).
struct GltfSubmesh {
    std::string name;
    size_t index_start = 0;
    size_t index_count = 0;
    int material_index = -1;  // -1 = no material assigned
};

struct GltfMaterialDesc {
    std::string name;
    float base_color[4] = {0.8f, 0.8f, 0.8f, 1.0f};
    float metallic = 0.0f;
    float roughness = 0.8f;
    std::string base_color_texture_uri;  // empty = untextured
    std::string normal_texture_uri;      // optional tangent-space normal map
};

// Wraps tinygltf buffer/bufferView/accessor bookkeeping so callers only
// think in terms of "here's geometry, here's materials, here are the
// meshes made from them." Geometry is set once per file; multiple
// gltf-level meshes (each with their own submeshes) can then be added,
// which is what lets a NIF's render mesh and collision mesh - or a
// terrain tile - share one writer implementation.
class GltfWriter {
public:
    GltfWriter();
    ~GltfWriter();

    // Sets the shared attribute + index buffers for this file. Call once
    // before add_material/add_mesh. normals/uvs may be empty.
    void set_geometry(GltfAttributeData attributes, std::vector<uint32_t> indices);

    // Registers a material, returns its index for use in GltfSubmesh::material_index.
    int add_material(const GltfMaterialDesc& material);

    // Adds a named mesh + node made up of one or more submeshes (each its
    // own primitive, sliced out of the shared index buffer set above).
    void add_mesh(const std::string& mesh_name,
                  const std::vector<GltfSubmesh>& submeshes,
                  const std::string& node_name = "");

    // Writes the accumulated model to disk.
    bool write(const std::string& output_path,
               bool embed_buffers = true,
               bool binary = false,
               const std::string& generator = "Sunder");

private:
    struct Impl;
    std::unique_ptr<Impl> pimpl;
};

}  // namespace sunder
