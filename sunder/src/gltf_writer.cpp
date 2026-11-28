/**
 * @file sunder/src/gltf_writer.cpp
 * @brief gltf writer.
 */

// sunder/src/gltf_writer.cpp
#include "sunder/gltf_writer.hpp"

#include <tinygltf/tiny_gltf.h>

#include <cstring>
#include <filesystem>
#include <iostream>

namespace fs = std::filesystem;

namespace sunder {

struct GltfWriter::Impl {
    tinygltf::Model model;

    // Shared attribute accessor indices, set up once by set_geometry().
    int position_accessor = -1;
    int normal_accessor = -1;
    int uv_accessor = -1;

    // Byte offset of the index buffer within model.buffers[0], and the
    // count of uint32 indices it holds - needed so add_mesh() can slice
    // out per-submesh accessors that point into it.
    size_t index_buffer_byte_offset = 0;
    size_t index_count_total = 0;
    int index_buffer_view = -1;

    bool has_geometry = false;

    Impl() {
        tinygltf::Buffer buffer;
        model.buffers.push_back(buffer);
    }
};

GltfWriter::GltfWriter() : pimpl(std::make_unique<Impl>()) {}
GltfWriter::~GltfWriter() = default;

void GltfWriter::set_geometry(GltfAttributeData attrs, std::vector<uint32_t> indices) {
    auto& model = pimpl->model;
    auto& buffer = model.buffers[0];

    const bool have_normals = !attrs.normals.empty();
    const bool have_uvs = !attrs.uvs.empty();

    const size_t pos_bytes = attrs.positions.size() * sizeof(float);
    const size_t norm_bytes = attrs.normals.size() * sizeof(float);
    const size_t uv_bytes = attrs.uvs.size() * sizeof(float);
    const size_t idx_bytes = indices.size() * sizeof(uint32_t);

    size_t total = pos_bytes + norm_bytes + uv_bytes + idx_bytes;
    buffer.data.resize(total);
    size_t offset = 0;

    std::memcpy(buffer.data.data() + offset, attrs.positions.data(), pos_bytes);
    tinygltf::BufferView pos_view;
    pos_view.buffer = 0;
    pos_view.byteOffset = offset;
    pos_view.byteLength = pos_bytes;
    pos_view.target = TINYGLTF_TARGET_ARRAY_BUFFER;
    int pos_view_idx = static_cast<int>(model.bufferViews.size());
    model.bufferViews.push_back(pos_view);
    offset += pos_bytes;

    tinygltf::Accessor pos_accessor;
    pos_accessor.bufferView = pos_view_idx;
    pos_accessor.componentType = TINYGLTF_COMPONENT_TYPE_FLOAT;
    pos_accessor.count = attrs.positions.size() / 3;
    pos_accessor.type = TINYGLTF_TYPE_VEC3;
    pimpl->position_accessor = static_cast<int>(model.accessors.size());
    model.accessors.push_back(pos_accessor);

    if (have_normals) {
        std::memcpy(buffer.data.data() + offset, attrs.normals.data(), norm_bytes);
        tinygltf::BufferView norm_view;
        norm_view.buffer = 0;
        norm_view.byteOffset = offset;
        norm_view.byteLength = norm_bytes;
        norm_view.target = TINYGLTF_TARGET_ARRAY_BUFFER;
        int norm_view_idx = static_cast<int>(model.bufferViews.size());
        model.bufferViews.push_back(norm_view);
        offset += norm_bytes;

        tinygltf::Accessor norm_accessor;
        norm_accessor.bufferView = norm_view_idx;
        norm_accessor.componentType = TINYGLTF_COMPONENT_TYPE_FLOAT;
        norm_accessor.count = attrs.normals.size() / 3;
        norm_accessor.type = TINYGLTF_TYPE_VEC3;
        pimpl->normal_accessor = static_cast<int>(model.accessors.size());
        model.accessors.push_back(norm_accessor);
    }

    if (have_uvs) {
        std::memcpy(buffer.data.data() + offset, attrs.uvs.data(), uv_bytes);
        tinygltf::BufferView uv_view;
        uv_view.buffer = 0;
        uv_view.byteOffset = offset;
        uv_view.byteLength = uv_bytes;
        uv_view.target = TINYGLTF_TARGET_ARRAY_BUFFER;
        int uv_view_idx = static_cast<int>(model.bufferViews.size());
        model.bufferViews.push_back(uv_view);
        offset += uv_bytes;

        tinygltf::Accessor uv_accessor;
        uv_accessor.bufferView = uv_view_idx;
        uv_accessor.componentType = TINYGLTF_COMPONENT_TYPE_FLOAT;
        uv_accessor.count = attrs.uvs.size() / 2;
        uv_accessor.type = TINYGLTF_TYPE_VEC2;
        pimpl->uv_accessor = static_cast<int>(model.accessors.size());
        model.accessors.push_back(uv_accessor);
    }

    if (!indices.empty()) {
        std::memcpy(buffer.data.data() + offset, indices.data(), idx_bytes);
        tinygltf::BufferView idx_view;
        idx_view.buffer = 0;
        idx_view.byteOffset = offset;
        idx_view.byteLength = idx_bytes;
        idx_view.target = TINYGLTF_TARGET_ELEMENT_ARRAY_BUFFER;
        pimpl->index_buffer_view = static_cast<int>(model.bufferViews.size());
        model.bufferViews.push_back(idx_view);
        pimpl->index_buffer_byte_offset = offset;
        pimpl->index_count_total = indices.size();
    }

    pimpl->has_geometry = true;
}

int GltfWriter::add_material(const GltfMaterialDesc& desc) {
    tinygltf::Material material;
    material.name = desc.name;
    material.pbrMetallicRoughness.baseColorFactor = {
        desc.base_color[0], desc.base_color[1], desc.base_color[2], desc.base_color[3]};
    material.pbrMetallicRoughness.metallicFactor = desc.metallic;
    material.pbrMetallicRoughness.roughnessFactor = desc.roughness;

    if (!desc.base_color_texture_uri.empty()) {
        tinygltf::Image image;
        image.uri = desc.base_color_texture_uri;
        int image_idx = static_cast<int>(pimpl->model.images.size());
        pimpl->model.images.push_back(image);

        tinygltf::Texture texture;
        texture.source = image_idx;
        int texture_idx = static_cast<int>(pimpl->model.textures.size());
        pimpl->model.textures.push_back(texture);

        material.pbrMetallicRoughness.baseColorTexture.index = texture_idx;
    }

    if (!desc.normal_texture_uri.empty()) {
        tinygltf::Image image;
        image.uri = desc.normal_texture_uri;
        int image_idx = static_cast<int>(pimpl->model.images.size());
        pimpl->model.images.push_back(image);

        tinygltf::Texture texture;
        texture.source = image_idx;
        int texture_idx = static_cast<int>(pimpl->model.textures.size());
        pimpl->model.textures.push_back(texture);

        material.normalTexture.index = texture_idx;
    }

    int material_idx = static_cast<int>(pimpl->model.materials.size());
    pimpl->model.materials.push_back(material);
    return material_idx;
}

void GltfWriter::add_mesh(const std::string& mesh_name,
                           const std::vector<GltfSubmesh>& submeshes,
                           const std::string& node_name) {
    if (!pimpl->has_geometry || submeshes.empty()) return;

    tinygltf::Mesh mesh;
    mesh.name = mesh_name;

    for (const auto& sub : submeshes) {
        if (sub.index_count == 0) continue;

        tinygltf::BufferView sub_view;
        sub_view.buffer = 0;
        sub_view.byteOffset = pimpl->index_buffer_byte_offset + sub.index_start * sizeof(uint32_t);
        sub_view.byteLength = sub.index_count * sizeof(uint32_t);
        sub_view.target = TINYGLTF_TARGET_ELEMENT_ARRAY_BUFFER;
        int sub_view_idx = static_cast<int>(pimpl->model.bufferViews.size());
        pimpl->model.bufferViews.push_back(sub_view);

        tinygltf::Accessor sub_accessor;
        sub_accessor.bufferView = sub_view_idx;
        sub_accessor.componentType = TINYGLTF_COMPONENT_TYPE_UNSIGNED_INT;
        sub_accessor.count = sub.index_count;
        sub_accessor.type = TINYGLTF_TYPE_SCALAR;
        int sub_accessor_idx = static_cast<int>(pimpl->model.accessors.size());
        pimpl->model.accessors.push_back(sub_accessor);

        tinygltf::Primitive primitive;
        primitive.mode = TINYGLTF_MODE_TRIANGLES;
        primitive.attributes["POSITION"] = pimpl->position_accessor;
        if (pimpl->normal_accessor >= 0) primitive.attributes["NORMAL"] = pimpl->normal_accessor;
        if (pimpl->uv_accessor >= 0) primitive.attributes["TEXCOORD_0"] = pimpl->uv_accessor;
        primitive.indices = sub_accessor_idx;
        if (sub.material_index >= 0) primitive.material = sub.material_index;

        mesh.primitives.push_back(primitive);
    }

    if (mesh.primitives.empty()) return;

    int mesh_idx = static_cast<int>(pimpl->model.meshes.size());
    pimpl->model.meshes.push_back(mesh);

    tinygltf::Node node;
    node.mesh = mesh_idx;
    node.name = node_name.empty() ? mesh_name : node_name;
    int node_idx = static_cast<int>(pimpl->model.nodes.size());
    pimpl->model.nodes.push_back(node);

    if (pimpl->model.scenes.empty()) {
        tinygltf::Scene scene;
        pimpl->model.scenes.push_back(scene);
        pimpl->model.defaultScene = 0;
    }
    pimpl->model.scenes[0].nodes.push_back(node_idx);
}

bool GltfWriter::write(const std::string& output_path, bool embed_buffers, bool binary,
                        const std::string& generator) {
    tinygltf::Asset asset;
    asset.version = "2.0";
    asset.generator = generator;
    pimpl->model.asset = asset;

    fs::path out(output_path);
    if (out.has_parent_path()) {
        fs::create_directories(out.parent_path());
    }

    tinygltf::TinyGLTF writer;
    return writer.WriteGltfSceneToFile(&pimpl->model, output_path, /*embedImages=*/false,
                                        embed_buffers, /*prettyPrint=*/true, binary);
}

}  // namespace sunder
