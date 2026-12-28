/**
 * @file sunder/src/nif_converter.cpp
 * @brief nif converter.
 */

// sunder/src/nif_converter.cpp
#include "sunder/nif_converter.hpp"
#include "sunder/nif_document.hpp"
#include "sunder/nif_scene.hpp"
#include "sunder/gltf_writer.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <unordered_set>
#include <cmath>

#include <nlohmann/json.hpp>

namespace sunder {
namespace fs = std::filesystem;

struct NIFConverter::Impl {
    NIFProgressCallback progress;
    std::map<std::string, std::string> texture_manifest;
    std::vector<std::string> texture_search_paths;
    std::function<std::string(const std::string&)> texture_converter;
    std::string last_error;
    std::unique_ptr<nif::Document> document;
    std::unique_ptr<nif::Scene> scene;
    NIFConversionOptions options;
};

namespace {

static bool read_file(const std::string& path, std::vector<uint8_t>& data, std::string& error) {
    std::ifstream f(path, std::ios::binary);
    if (!f) { error = "cannot open NIF: " + path; return false; }
    f.seekg(0, std::ios::end);
    const auto end = f.tellg();
    if (end < 0) { error = "cannot determine NIF size"; return false; }
    f.seekg(0, std::ios::beg);
    data.resize(static_cast<size_t>(end));
    if (!data.empty()) {
        f.read(reinterpret_cast<char*>(data.data()), static_cast<std::streamsize>(data.size()));
    }
    if (!f && !data.empty()) { error = "failed reading NIF: " + path; return false; }
    return true;
}

static void progress_cb(const NIFProgressCallback& cb, float p, const std::string& stage) {
    if (cb) cb(p, stage);
}

static std::string lower_string(std::string s) {
    for (char& c : s)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

static std::string bytes_to_hex(const std::vector<uint8_t>& bytes, size_t offset, size_t length) {
    static constexpr char digits[] = "0123456789abcdef";
    std::string encoded;
    encoded.reserve(length * 2);
    for (size_t i = 0; i < length; ++i) {
        const uint8_t value = bytes[offset + i];
        encoded.push_back(digits[value >> 4]);
        encoded.push_back(digits[value & 0x0fu]);
    }
    return encoded;
}

static bool is_particle_block_type(const std::string& type) {
    return type.find("Particle") != std::string::npos ||
        type.find("PSys") != std::string::npos ||
        type.find("Psys") != std::string::npos ||
        type.find("Emitter") != std::string::npos ||
        type.find("Collider") != std::string::npos ||
        type == "BSWindModifier" || type == "NiGravity" ||
        type == "NiParticleBomb" || type == "NiParticleRotation";
}

static bool is_collision_node(const std::string& name) {
    std::string lower = name;
    std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    // Avoid matching "color" / "column" via bare "col"
    if (lower.find("collision") != std::string::npos) return true;
    if (lower.find("rootcollision") != std::string::npos) return true;
    if (lower.find("hitbox") != std::string::npos) return true;
    if (lower.find("bbox") != std::string::npos) return true;
    if (lower.size() >= 4 && lower.compare(lower.size() - 4, 4, "_col") == 0) return true;
    if (lower == "col" || lower.rfind("col_", 0) == 0) return true;
    // "bound" alone is noisy; require bounding-ish tokens
    if (lower.find("bounding") != std::string::npos) return true;
    return false;
}

static void scale_positions(std::vector<float>& positions, float unit_scale) {
    for (float& component : positions) component *= unit_scale;
}

} // namespace

NIFConverter::NIFConverter() : pimpl(std::make_unique<Impl>()) {}
NIFConverter::~NIFConverter() = default;

bool NIFConverter::parse(const std::string& path, NIFInfo& info, NIFProgressCallback cb) {
    pimpl->last_error.clear();
    pimpl->progress = std::move(cb);
    info = NIFInfo{};
    std::vector<uint8_t> data;
    std::string error;
    progress_cb(pimpl->progress, 0.0f, "read");
    if (!read_file(path, data, error)) {
        pimpl->last_error = error;
        return false;
    }
    return parse(data, info, pimpl->progress);
}

bool NIFConverter::parse(const std::vector<uint8_t>& data, NIFInfo& info, NIFProgressCallback cb) {
    pimpl->last_error.clear();
    pimpl->progress = std::move(cb);
    info = NIFInfo{};
    progress_cb(pimpl->progress, 0.05f, "parse header");
    auto document = std::make_unique<nif::Document>();
    std::string error;
    if (!document->parse(data, error)) {
        pimpl->last_error = error;
        return false;
    }
    progress_cb(pimpl->progress, 0.20f, "parse blocks");
    auto scene = std::make_unique<nif::Scene>();
    if (!scene->parse(*document, error)) {
        pimpl->last_error = error;
        return false;
    }
    progress_cb(pimpl->progress, 0.75f, "build scene");
    if (!scene->to_legacy_info(info, error)) {
        pimpl->last_error = error;
        return false;
    }
    pimpl->document = std::move(document);
    pimpl->scene = std::move(scene);
    progress_cb(pimpl->progress, 1.0f, "complete");
    return true;
}

bool NIFConverter::parse_scene(const std::vector<uint8_t>& data, scene::Scene& out, NIFProgressCallback cb) {
    pimpl->last_error.clear();
    progress_cb(cb, 0.05f, "parse header");
    auto document = std::make_unique<nif::Document>();
    std::string error;
    if (!document->parse(data, error)) { pimpl->last_error = error; return false; }
    progress_cb(cb, 0.30f, "parse blocks");
    auto parsed = std::make_unique<nif::Scene>();
    if (!parsed->parse(*document, error)) { pimpl->last_error = error; return false; }
    if (!parsed->to_scene(out, error)) { pimpl->last_error = error; return false; }
    pimpl->document = std::move(document);
    pimpl->scene = std::move(parsed);
    progress_cb(cb, 1.0f, "complete");
    return true;
}

bool NIFConverter::parse_scene(const std::string& path, scene::Scene& out, NIFProgressCallback cb) {
    std::vector<uint8_t> data;
    std::string error;
    if (!read_file(path, data, error)) { pimpl->last_error = error; return false; }
    return parse_scene(data, out, std::move(cb));
}

void NIFConverter::collect_meshes(const NIFNode& node,
                                  std::vector<const NIFMesh*>& render_meshes,
                                  std::vector<const NIFMesh*>& collision_meshes,
                                  bool parent_collision) {
    bool is_collision = parent_collision || node.is_collision || is_collision_node(node.name);
    
    for (const auto& mesh : node.meshes) {
        // Check if this specific mesh is collision
        bool mesh_is_collision = is_collision || is_collision_node(mesh.name);
        
        if (!mesh.vertices.empty() && !mesh.indices.empty()) {
            if (mesh_is_collision) {
                collision_meshes.push_back(&mesh);
            } else {
                render_meshes.push_back(&mesh);
            }
        }
    }
    
    for (const auto& child : node.children) {
        if (child) {
            collect_meshes(*child, render_meshes, collision_meshes, is_collision);
        }
    }
}

std::string NIFConverter::resolve_texture(const std::string& path) const {
    if (path.empty()) return {};

    auto it = pimpl->texture_manifest.find(path);
    if (it != pimpl->texture_manifest.end()) return it->second;

    std::string normalized = path;
    std::replace(normalized.begin(), normalized.end(), '\\', '/');
    it = pimpl->texture_manifest.find(normalized);
    if (it != pimpl->texture_manifest.end()) return it->second;

    // Optional CLI hook (may return absolute paths — prefer our canonical form below if empty)
    if (pimpl->texture_converter) {
        std::string converted = pimpl->texture_converter(path);
        // If converter already emitted a textures/…png relative URI, keep it.
        if (!converted.empty()) {
            std::string c = converted;
            std::replace(c.begin(), c.end(), '\\', '/');
            for (char& ch : c)
                ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
            // Strip absolute roots down to textures/…
            auto pos = c.rfind("/textures/");
            if (pos != std::string::npos)
                c = c.substr(pos + 1); // "textures/…"
            if (c.compare(0, 9, "textures/") == 0) {
                fs::path cp(c.substr(9));
                std::string e = cp.extension().string();
                for (char& ch : e)
                    ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
                if (e == ".bmp" || e == ".tga" || e == ".dds" || e == ".jpg" || e == ".jpeg")
                    cp.replace_extension(".png");
                return std::string("textures/") + cp.generic_string();
            }
            // fall through to canonical rewrite of original path
        }
    }

    // Canonical bake URI for data_files layout:
    //   lowercase, .bmp/.tga/.dds → .png, always under textures/
    auto to_lower = [](std::string s) {
        for (char& c : s)
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return s;
    };

    std::string lower = to_lower(normalized);
    while (lower.size() >= 2 && lower[0] == '.' && lower[1] == '/') lower = lower.substr(2);
    if (lower.compare(0, 9, "textures/") == 0) lower = lower.substr(9);

    fs::path rel(lower);
    std::string ext = to_lower(rel.extension().string());
    if (ext == ".bmp" || ext == ".tga" || ext == ".dds" || ext == ".jpeg" || ext == ".jpg" || ext.empty())
        rel.replace_extension(".png");

    const std::string rel_png = rel.generic_string();
    const std::string file_png = rel.filename().generic_string();

    for (const auto& root : pimpl->texture_search_paths) {
        std::error_code ec;
        fs::path candidate = fs::path(root) / rel_png;
        if (fs::exists(candidate, ec))
            return std::string("textures/") + rel_png;

        candidate = fs::path(root) / file_png;
        if (fs::exists(candidate, ec))
            return std::string("textures/") + file_png;

        // Case-insensitive match of filename in the search root
        if (fs::is_directory(root, ec)) {
            const std::string want = to_lower(file_png);
            for (const auto& ent : fs::directory_iterator(root, ec)) {
                if (!ent.is_regular_file(ec)) continue;
                if (to_lower(ent.path().filename().string()) == want)
                    return std::string("textures/") + want;
            }
        }
    }

    // PNG may not be on disk yet — still write the URI materials expect after get-textures
    return std::string("textures/") + rel_png;
}

GltfMaterialDesc NIFConverter::create_material_desc(const NIFMaterial& mat, bool is_collision, float opacity) {
    GltfMaterialDesc md;
    
    if (is_collision) {
        md.name = "Collision_Material";
        // Parse color from options or use default green
        md.base_color[0] = 0.0f;
        md.base_color[1] = 1.0f;
        md.base_color[2] = 0.0f;
        md.base_color[3] = opacity;
        md.roughness = 0.5f;
        md.metallic = 0.0f;
        return md;
    }
    
    md.name = mat.name.empty() ? "Material" : mat.name;
    
    // Diffuse color
    md.base_color[0] = mat.diffuse[0];
    md.base_color[1] = mat.diffuse[1];
    md.base_color[2] = mat.diffuse[2];
    md.base_color[3] = mat.alpha;
    
    // Roughness from specular power (invert: high specular = low roughness)
    if (mat.specular_power > 0.0f) {
        float normalized = std::min(mat.specular_power, 100.0f) / 100.0f;
        md.roughness = std::clamp(1.0f - normalized * 0.8f, 0.05f, 1.0f);
    } else {
        md.roughness = 0.8f;
    }
    md.metallic = 0.0f;
    
    // Base texture
    if (!mat.base_texture.empty()) {
        std::string resolved = resolve_texture(mat.base_texture);
        if (!resolved.empty()) {
            md.base_color_texture_uri = resolved;

            // Morrowind convention: a sibling texture with the same stem and
            // an `_n` suffix is the tangent-space normal map. Only use it when
            // the corresponding file exists through the configured resolver.
            fs::path normal_candidate = fs::path(mat.base_texture);
            normal_candidate.replace_filename(normal_candidate.stem().string() + "_n" + normal_candidate.extension().string());
            std::string normal_key = normal_candidate.generic_string();
            std::replace(normal_key.begin(), normal_key.end(), '\\', '/');
            std::string normal_rel = normal_key;
            std::string normal_lower = lower_string(normal_rel);
            if (normal_lower.compare(0, 9, "textures/") == 0) normal_lower.erase(0, 9);
            fs::path normal_rel_path = fs::path(normal_lower);
            normal_rel_path.replace_extension(".png");
            bool normal_exists = false;
            for (const auto& root : pimpl->texture_search_paths) {
                const fs::path root_path(root);
                if (fs::exists(root_path / normal_rel_path) ||
                    fs::exists(root_path / normal_rel_path.filename())) {
                    normal_exists = true;
                    break;
                }
            }
            if (normal_exists) {
                md.normal_texture_uri = resolve_texture(normal_key);
            }
        }
    }

    return md;
}

bool NIFConverter::build_gltf_mesh(const std::vector<const NIFMesh*>& meshes,
                                   const std::string& output_path,
                                   const std::string& mesh_name,
                                   NIFProgressCallback cb,
                                   bool is_collision,
                                   float collision_opacity,
                                   float unit_scale) {
    if (meshes.empty()) {
        pimpl->last_error = "No meshes to export";
        return false;
    }
    
    progress_cb(cb, 0.1f, "building " + mesh_name + " geometry");
    
    // Build combined geometry
    GltfAttributeData attrs;
    std::vector<uint32_t> indices;
    std::vector<GltfSubmesh> submeshes;
    size_t vertex_offset = 0;
    
    // Check if we have normals and uvs
    bool all_normals = true, all_uvs = true;
    for (const NIFMesh* m : meshes) {
        if (m->normals.size() != m->vertices.size()) all_normals = false;
        if (m->uvs.size() != m->vertices.size() / 3 * 2) all_uvs = false;
    }
    
    GltfWriter writer;
    
    for (const NIFMesh* m : meshes) {
        // Vertex positions
        attrs.positions.insert(attrs.positions.end(), m->vertices.begin(), m->vertices.end());
        
        // Normals
        if (all_normals && !m->normals.empty()) {
            attrs.normals.insert(attrs.normals.end(), m->normals.begin(), m->normals.end());
        }
        
        // UVs
        if (all_uvs && !m->uvs.empty()) {
            attrs.uvs.insert(attrs.uvs.end(), m->uvs.begin(), m->uvs.end());
        }
        
        // Indices (with offset)
        size_t start = indices.size();
        for (uint32_t idx : m->indices) {
            indices.push_back(static_cast<uint32_t>(vertex_offset) + idx);
        }
        
        GltfSubmesh sub;
        sub.name = m->name.empty() ? mesh_name + "_submesh" : m->name;
        sub.index_start = start;
        sub.index_count = m->indices.size();
        
        // Create material for this submesh
        if (!m->materials.empty()) {
            const auto& mat = m->materials.front();
            GltfMaterialDesc md = create_material_desc(mat, is_collision, collision_opacity);
            sub.material_index = writer.add_material(md);
        } else if (is_collision) {
            // Default collision material
            GltfMaterialDesc md;
            md.name = "Collision";
            md.base_color[0] = 0.0f; md.base_color[1] = 1.0f; md.base_color[2] = 0.0f;
            md.base_color[3] = collision_opacity;
            md.roughness = 0.5f;
            md.metallic = 0.0f;
            sub.material_index = writer.add_material(md);
        }
        
        submeshes.push_back(sub);
        vertex_offset += m->vertices.size() / 3;
    }
    
    progress_cb(cb, 0.7f, "writing glTF");
    
    scale_positions(attrs.positions, unit_scale);
    writer.set_geometry(std::move(attrs), std::move(indices));
    writer.add_mesh(mesh_name, submeshes, mesh_name);
    
    bool binary = false;
    {
        std::string low = output_path;
        for (char& c : low) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        binary = low.size() >= 4 && low.substr(low.size() - 4) == ".glb";
    }
    bool success = writer.write(output_path, true, binary, "Kagrenac Sunder NIF Converter");
    if (!success) {
        pimpl->last_error = "Failed to write glTF: " + output_path;
    }
    progress_cb(cb, 1.0f, success ? "complete" : "failed");
    return success;
}

bool NIFConverter::build_combined_gltf(const std::vector<const NIFMesh*>& render_meshes,
                                       const std::vector<const NIFMesh*>& collision_meshes,
                                       const std::string& output_path,
                                       NIFProgressCallback cb,
                                       const NIFConversionOptions& options) {
    progress_cb(cb, 0.1f, "building combined geometry");
    
    GltfWriter writer;
    
    // Build render geometry
    if (!render_meshes.empty()) {
        GltfAttributeData attrs;
        std::vector<uint32_t> indices;
        std::vector<GltfSubmesh> submeshes;
        size_t vertex_offset = 0;
        
        bool all_normals = true, all_uvs = true;
        for (const NIFMesh* m : render_meshes) {
            if (m->normals.size() != m->vertices.size()) all_normals = false;
            if (m->uvs.size() != m->vertices.size() / 3 * 2) all_uvs = false;
        }
        
        for (const NIFMesh* m : render_meshes) {
            attrs.positions.insert(attrs.positions.end(), m->vertices.begin(), m->vertices.end());
            if (all_normals && !m->normals.empty()) {
                attrs.normals.insert(attrs.normals.end(), m->normals.begin(), m->normals.end());
            }
            if (all_uvs && !m->uvs.empty()) {
                attrs.uvs.insert(attrs.uvs.end(), m->uvs.begin(), m->uvs.end());
            }
            
            size_t start = indices.size();
            for (uint32_t idx : m->indices) {
                indices.push_back(static_cast<uint32_t>(vertex_offset) + idx);
            }
            
            GltfSubmesh sub;
            sub.name = m->name.empty() ? "Render_submesh" : m->name;
            sub.index_start = start;
            sub.index_count = m->indices.size();
            
            if (!m->materials.empty()) {
                const auto& mat = m->materials.front();
                GltfMaterialDesc md = create_material_desc(mat, false, 1.0f);
                sub.material_index = writer.add_material(md);
            }
            
            submeshes.push_back(sub);
            vertex_offset += m->vertices.size() / 3;
        }
        
        scale_positions(attrs.positions, options.unit_scale);
        writer.set_geometry(std::move(attrs), std::move(indices));
        writer.add_mesh("Render", submeshes, "Render");
    }
    
    // Build collision geometry as separate mesh
    if (!collision_meshes.empty() && options.export_collision_combined) {
        GltfAttributeData col_attrs;
        std::vector<uint32_t> col_indices;
        std::vector<GltfSubmesh> col_submeshes;
        size_t col_vertex_offset = 0;
        
        for (const NIFMesh* m : collision_meshes) {
            col_attrs.positions.insert(col_attrs.positions.end(), m->vertices.begin(), m->vertices.end());
            
            size_t start = col_indices.size();
            for (uint32_t idx : m->indices) {
                col_indices.push_back(static_cast<uint32_t>(col_vertex_offset) + idx);
            }
            
            GltfSubmesh sub;
            sub.name = m->name.empty() ? "Collision_submesh" : m->name + "_collision";
            sub.index_start = start;
            sub.index_count = m->indices.size();
            
            GltfMaterialDesc md;
            md.name = "Collision";
            md.base_color[0] = 0.0f; md.base_color[1] = 1.0f; md.base_color[2] = 0.0f;
            md.base_color[3] = options.collision_opacity;
            md.roughness = 0.5f;
            md.metallic = 0.0f;
            sub.material_index = writer.add_material(md);
            
            col_submeshes.push_back(sub);
            col_vertex_offset += m->vertices.size() / 3;
        }
        
        if (!col_attrs.positions.empty()) {
            scale_positions(col_attrs.positions, options.unit_scale);
            writer.set_geometry(std::move(col_attrs), std::move(col_indices));
            writer.add_mesh("Collision", col_submeshes, "Collision");
        }
    }
    
    progress_cb(cb, 0.8f, "writing combined glTF");
    
    bool binary = false;
    {
        std::string low = output_path;
        for (char& c : low) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        binary = low.size() >= 4 && low.substr(low.size() - 4) == ".glb";
    }
    bool success = writer.write(output_path, true, binary, "Kagrenac Sunder NIF Converter");
    if (!success) {
        pimpl->last_error = "Failed to write combined glTF: " + output_path;
    }
    progress_cb(cb, 1.0f, success ? "complete" : "failed");
    return success;
}

bool NIFConverter::to_gltf(const NIFInfo& info, const std::string& output_path,
                           NIFProgressCallback cb, const NIFConversionOptions& options) {
    pimpl->last_error.clear();
    pimpl->options = options;
    progress_cb(cb, 0.1f, "collecting meshes");
    
    if (!info.root) {
        pimpl->last_error = "NIF has no scene root";
        return false;
    }
    
    // Separate meshes by type
    std::vector<const NIFMesh*> render_meshes;
    std::vector<const NIFMesh*> collision_meshes;
    
    collect_meshes(*info.root, render_meshes, collision_meshes);
    
    // Filter empty meshes
    render_meshes.erase(std::remove_if(render_meshes.begin(), render_meshes.end(),
        [](const NIFMesh* m) { return !m || m->vertices.empty() || m->indices.empty(); }),
        render_meshes.end());
    
    collision_meshes.erase(std::remove_if(collision_meshes.begin(), collision_meshes.end(),
        [](const NIFMesh* m) { return !m || m->vertices.empty() || m->indices.empty(); }),
        collision_meshes.end());
    
    // Always emit sibling .effects.json for non-mesh NIF data (lights, cameras,
    // particles/controllers, hierarchy, skins) for an engine adapter to rebuild.
    auto write_sidecar = [&](bool meshless) -> bool {
        fs::path out_path(output_path);
        fs::path effects_path = out_path.parent_path() / (out_path.stem().string() + ".effects.json");
        std::error_code ec;
        fs::create_directories(effects_path.parent_path(), ec);

        nlohmann::json j;
        j["format"] = "kagrenac.nif_sidecar.v1";
        j["kind"] = meshless ? "nif_effect" : "nif_sidecar";
        j["note"] = meshless
            ? "No triangle mesh — particle/light/camera-only. Rebuild in the target engine from this JSON."
            : "Non-mesh NIF data paired with sibling glTF for an engine adapter.";
        j["nif_version"] = info.version;
        j["nif_version_number"] = info.version_number;
        j["num_blocks"] = info.num_blocks;
        j["has_animation"] = info.has_animation;
        j["has_skin"] = info.has_skin;
        if (!meshless) {
            j["mesh"] = {
                {"gltf", out_path.filename().generic_string()},
                {"collision", out_path.stem().string() + "_col" + out_path.extension().string()}
            };
        } else {
            j["mesh"] = nullptr;
        }

        nlohmann::json textures = nlohmann::json::array();
        nlohmann::json controllers = nlohmann::json::array();
        nlohmann::json nodes = nlohmann::json::array();
        nlohmann::json lights = nlohmann::json::array();
        nlohmann::json cameras = nlohmann::json::array();
        nlohmann::json skins = nlohmann::json::array();
        nlohmann::json particles = nlohmann::json::array();

        if (pimpl->scene) {
            for (const auto& tex : pimpl->scene->textures()) {
                if (tex.path.empty()) continue;
                std::string uri = resolve_texture(tex.path);
                textures.push_back({{"source", tex.path}, {"uri", uri.empty() ? tex.path : uri}});
            }
            for (const auto& c : pimpl->scene->controllers()) {
                controllers.push_back({
                    {"type", c.type},
                    {"target_block", c.target},
                    {"data_block", c.data},
                    {"frequency", c.frequency},
                    {"phase", c.phase},
                    {"start_time", c.start_time},
                    {"stop_time", c.stop_time},
                    {"flags", c.flags}
                });
            }
            for (size_t bi = 0; bi < pimpl->scene->nodes().size(); ++bi) {
                const auto& n = pimpl->scene->nodes()[bi];
                if (n.name.empty() && n.children.empty() && !n.geometry && !n.collision) continue;
                const std::string block_type = pimpl->document && bi < pimpl->document->blocks().size()
                    ? pimpl->document->blocks()[bi].type : std::string{};
                nodes.push_back({
                    {"block", static_cast<int>(bi)},
                    {"type", block_type},
                    {"name", n.name},
                    {"flags", n.flags},
                    {"translation", {n.translation[0], n.translation[1], n.translation[2]}},
                    {"rotation", {n.rotation[0], n.rotation[1], n.rotation[2], n.rotation[3]}},
                    {"scale", n.scale},
                    {"geometry", n.geometry},
                    {"collision", n.collision},
                    {"children", n.children},
                    {"skin_instance", n.skin_instance}
                });
            }
            for (const auto& L : pimpl->scene->lights()) {
                lights.push_back({
                    {"type", L.type},
                    {"block", L.block_index},
                    {"name", L.name},
                    {"translation", {L.translation[0], L.translation[1], L.translation[2]}},
                    {"rotation", {L.rotation[0], L.rotation[1], L.rotation[2], L.rotation[3]}},
                    {"scale", L.scale},
                    {"dimmer", L.dimmer},
                    {"ambient", {L.ambient[0], L.ambient[1], L.ambient[2]}},
                    {"diffuse", {L.diffuse[0], L.diffuse[1], L.diffuse[2]}},
                    {"specular", {L.specular[0], L.specular[1], L.specular[2]}},
                    {"attenuation", {{"constant", L.constant}, {"linear", L.linear}, {"quadratic", L.quadratic}}},
                    {"spot", {{"cutoff", L.cutoff}, {"exponent", L.exponent}}},
                    {"affected_nodes", L.affected_nodes}
                });
            }
            for (const auto& C : pimpl->scene->cameras()) {
                cameras.push_back({
                    {"block", C.block_index},
                    {"name", C.name},
                    {"translation", {C.translation[0], C.translation[1], C.translation[2]}},
                    {"rotation", {C.rotation[0], C.rotation[1], C.rotation[2], C.rotation[3]}},
                    {"scale", C.scale},
                    {"orthographic", C.orthographic},
                    {"frustum", {
                        {"left", C.frustum_left}, {"right", C.frustum_right},
                        {"top", C.frustum_top}, {"bottom", C.frustum_bottom},
                        {"near", C.frustum_near}, {"far", C.frustum_far}
                    }},
                    {"aspect", C.aspect},
                    {"scene_ref", C.scene_ref}
                });
            }
            for (const auto& S : pimpl->scene->skins()) {
                skins.push_back({
                    {"data_block", S.data},
                    {"skeleton_root", S.skeleton_root},
                    {"bones", S.bones}
                });
            }
            if (pimpl->document) {
                const auto& source_bytes = pimpl->document->data();
                for (const auto& block : pimpl->document->blocks()) {
                    if (!is_particle_block_type(block.type)) continue;
                    nlohmann::json particle = {
                        {"block", block.index},
                        {"type", block.type},
                        {"source_offset", block.data_offset},
                        {"source_size", block.data_size}
                    };
                    if (const auto diagnostic = pimpl->scene->block_diagnostics().find(block.index);
                        diagnostic != pimpl->scene->block_diagnostics().end()) {
                        particle["parse_diagnostic"] = diagnostic->second;
                    }
                    if (block.data_offset <= source_bytes.size() &&
                        block.data_size <= source_bytes.size() - block.data_offset) {
                        particle["raw_data_encoding"] = "hex";
                        particle["raw_data"] = bytes_to_hex(source_bytes, block.data_offset, block.data_size);
                    } else {
                        particle["raw_data_error"] = "NIF block range is outside source data";
                    }
                    particles.push_back(std::move(particle));
                }
            }
        }

        std::string stem_l = out_path.stem().string();
        for (char& c : stem_l)
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        nlohmann::json tags = nlohmann::json::array();
        if (stem_l.find("blood") != std::string::npos) { tags.push_back("blood"); tags.push_back("impact"); }
        else if (stem_l.find("spark") != std::string::npos || stem_l.find("lava") != std::string::npos)
            { tags.push_back("sparks"); tags.push_back("embers"); }
        else if (stem_l.find("cloud") != std::string::npos || stem_l.find("ash") != std::string::npos ||
                 stem_l.find("blight") != std::string::npos)
            { tags.push_back("cloud"); tags.push_back("weather"); }
        else if (stem_l.find("magic") != std::string::npos || stem_l.find("spell") != std::string::npos)
            { tags.push_back("magic"); tags.push_back("vfx"); }
        else if (!lights.empty()) tags.push_back("light");
        else if (!cameras.empty()) tags.push_back("camera");
        else if (info.has_skin) tags.push_back("skinned");
        else if (meshless) tags.push_back("particle");
        j["effect_tags"] = std::move(tags);

        j["textures"] = std::move(textures);
        j["controllers"] = std::move(controllers);
        j["nodes"] = std::move(nodes);
        j["lights"] = std::move(lights);
        j["cameras"] = std::move(cameras);
        j["skins"] = std::move(skins);
        j["particles"] = std::move(particles);

        std::ofstream out(effects_path);
        if (!out) return false;
        out << j.dump(2);
        return true;
    };

    if (render_meshes.empty() && collision_meshes.empty()) {
        if (!write_sidecar(true)) {
            pimpl->last_error = "No mesh data to export (and failed to write sidecar JSON)";
            return false;
        }
        progress_cb(cb, 1.0f, "effects json");
        pimpl->last_error.clear();
        return true;
    }
    
    // Determine output strategy
    fs::path out_path(output_path);
    std::string stem = out_path.stem().string();
    std::string parent = out_path.parent_path().string();
    
    bool has_collision = !collision_meshes.empty();
    bool has_render = !render_meshes.empty();
    
    if (has_collision && options.export_collision_separate && has_render) {
        // Export render and collision as separate files
        std::string render_output = (fs::path(parent) / (stem + ".gltf")).string();
        std::string col_ext = ".gltf";
        {
            std::string low = output_path;
            for (char& c : low) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (low.size() >= 4 && low.substr(low.size() - 4) == ".glb") col_ext = ".glb";
        }
        std::string collision_output = (fs::path(parent) / (stem + "_col" + col_ext)).string();
        
        progress_cb(cb, 0.2f, "exporting render mesh");
        if (!build_gltf_mesh(render_meshes, render_output, "Render", cb, false, 1.0f,
                             options.unit_scale)) {
            return false;
        }
        
        progress_cb(cb, 0.6f, "exporting collision mesh");
        if (!build_gltf_mesh(collision_meshes, collision_output, "Collision", cb, true,
                             options.collision_opacity, options.unit_scale)) {
            return false;
        }
        
        write_sidecar(false);
        progress_cb(cb, 1.0f, "complete");
        return true;
        
    } else if (has_collision && options.export_collision_combined) {
        if (!build_combined_gltf(render_meshes, collision_meshes, output_path, cb, options))
            return false;
        write_sidecar(false);
        return true;
        
    } else if (has_collision && !has_render) {
        if (!build_gltf_mesh(collision_meshes, output_path, "Collision", cb, true,
                             options.collision_opacity, options.unit_scale))
            return false;
        write_sidecar(false);
        return true;
        
    } else {
        if (!build_gltf_mesh(render_meshes, output_path, stem, cb, false, 1.0f,
                             options.unit_scale))
            return false;
        write_sidecar(false);
        return true;
    }
}

bool NIFConverter::to_gltf(const std::string& nif_path, const std::string& output_path,
                           NIFProgressCallback cb, const NIFConversionOptions& options) {
    NIFInfo info;
    if (!parse(nif_path, info, cb)) return false;
    return to_gltf(info, output_path, cb, options);
}

std::string NIFConverter::show_structure(const std::string& path) {
    std::vector<uint8_t> data;
    std::string error;
    if (!read_file(path, data, error)) return "ERROR: " + error;
    return show_structure(data);
}

std::string NIFConverter::show_structure(const std::vector<uint8_t>& data) {
    pimpl->last_error.clear();
    auto doc = std::make_unique<nif::Document>();
    std::string error;
    if (!doc->parse(data, error)) {
        pimpl->last_error = error;
        return "ERROR: " + error;
    }
    
    auto scene = std::make_unique<nif::Scene>();
    if (!scene->parse(*doc, error)) {
        pimpl->last_error = error;
        std::ostringstream ss;
        ss << "NIF format: " << nif_format_string(doc->format()) << "\n";
        ss << "Version: 0x" << std::hex << doc->version() << "\n";
        ss << "Blocks: " << std::dec << doc->blocks().size() << "\n";
        ss << "ERROR: " << error;
        return ss.str();
    }
    
    std::ostringstream ss;
    ss << "NIF format: " << nif_format_string(doc->format()) << "\n";
    ss << "Header: " << doc->header_string() << "\n";
    ss << "Version: 0x" << std::hex << doc->version() << "\n";
    ss << "User Version: 0x" << doc->user_version() << "\n";
    ss << "Blocks: " << std::dec << doc->blocks().size() << "\n";
    ss << "Roots: " << doc->roots().size() << "\n";
    ss << "Nodes: " << scene->nodes().size() << "\n";
    ss << "Geometries: " << scene->geometries().size() << "\n";
    ss << "Materials: " << scene->materials().size() << "\n";
    ss << "Textures: " << scene->textures().size() << "\n";
    ss << "Skins: " << scene->skins().size() << "\n";
    ss << "Controllers: " << scene->controllers().size() << "\n";
    
    return ss.str();
}

const std::string& NIFConverter::last_error() const {
    return pimpl->last_error;
}

void NIFConverter::set_texture_manifest(const std::map<std::string, std::string>& m) {
    pimpl->texture_manifest = m;
}

void NIFConverter::set_texture_search_paths(const std::vector<std::string>& p) {
    pimpl->texture_search_paths = p;
}

void NIFConverter::set_texture_converter(std::function<std::string(const std::string&)> c) {
    pimpl->texture_converter = std::move(c);
}

bool NIFConverter::extract_collision(const NIFInfo& info, NIFMesh& collision_mesh) {
    collision_mesh = NIFMesh{};
    if (!info.root) return false;
    
    std::vector<const NIFMesh*> render_meshes, collision_meshes;
    collect_meshes(*info.root, render_meshes, collision_meshes);
    
    if (collision_meshes.empty()) return false;
    
    // Merge all collision meshes into one
    const NIFMesh* first = collision_meshes[0];
    collision_mesh = *first;
    collision_mesh.name = "Collision_Combined";
    
    // collision_mesh already holds verts; indices are absolute in this path
    for (size_t i = 1; i < collision_meshes.size(); ++i) {
        const NIFMesh* m = collision_meshes[i];
        size_t base_idx = collision_mesh.vertices.size() / 3;
        
        // Merge vertices
        collision_mesh.vertices.insert(collision_mesh.vertices.end(), m->vertices.begin(), m->vertices.end());
        if (!m->normals.empty()) {
            collision_mesh.normals.insert(collision_mesh.normals.end(), m->normals.begin(), m->normals.end());
        }
        if (!m->uvs.empty()) {
            collision_mesh.uvs.insert(collision_mesh.uvs.end(), m->uvs.begin(), m->uvs.end());
        }
        
        // Merge indices with offset
        for (uint32_t idx : m->indices) {
            collision_mesh.indices.push_back(static_cast<uint32_t>(base_idx) + idx);
        }
    }
    
    return true;
}

} // namespace sunder
