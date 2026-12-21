/**
 * @file sunder/src/nif_scene.cpp
 * @brief nif scene.
 */

// KAGRENAC_NIF_SCENE_REVISION: nif-xml-schema-2026-09-07
#include "sunder/nif_scene.hpp"
#include "sunder/nif_structs.hpp"
#include "sunder/nif_schema.hpp"
#include "nif_scene_internal.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <iomanip>
#include <functional>
#include <iterator>
#include <limits>
#include <sstream>
#include <unordered_map>
#include <unordered_set>

namespace sunder::nif {

std::string Scene::hex(uint32_t value) {
    std::ostringstream ss; ss << std::hex << value; return ss.str();
}

bool Scene::is_node_type(const std::string& t) {
    return t == "NiNode" || t == "NiBone" || t == "AvoidNode" || t == "NiBSAnimationNode" ||
           t == "NiBSParticleNode" || t == "NiCollisionSwitch" || t == "NiSwitchNode" ||
           t == "NiLODNode" || t == "NiBillboardNode" ||
           t == "RootCollisionNode";  // TES3 collision root (same layout as NiNode)
}
bool Scene::is_geometry_type(const std::string& t) {
    return t == "NiTriShape" || t == "NiTriStrips" || t == "NiClod" || t == "NiParticles" ||
           t == "NiParticleSystem" || t == "NiAutoNormalParticles" || t == "NiParticleMeshes" ||
           t == "NiRotatingParticles" || t == "NiLines" || t == "NiScreenElements" ||
           t == "BSTriShape" || t == "BSSubIndexTriShape" || t == "BSLODTriShape";
}
bool Scene::is_geometry_data_type(const std::string& t) {
    return t == "NiTriShapeData" || t == "NiTriStripsData" || t == "NiClodData" ||
           t == "NiParticlesData" || t == "NiRotatingParticlesData" || t == "NiAutoNormalParticlesData" ||
           t == "NiLinesData" || t == "NiScreenElementsData" || t == "BSTriShapeData";
}
bool Scene::is_material_type(const std::string& t) { return t == "NiMaterialProperty"; }
bool Scene::is_texturing_type(const std::string& t) { return t == "NiTexturingProperty" || t == "NiMultiTextureProperty"; }
bool Scene::is_texture_type(const std::string& t) { return t == "NiSourceTexture"; }
bool Scene::is_skin_type(const std::string& t) { return t == "NiSkinData" || t == "NiSkinInstance" || t == "NiSkinPartition"; }
bool Scene::is_controller_type(const std::string& t) {
    return t.find("Controller") != std::string::npos || t == "NiKeyframeData" || t == "NiTransformData";
}

bool Scene::parse(Document& document, std::string& error) {
    // One process-wide nif.xml schema governs every NIF/KF parse. Scene can be
    // used directly (without NIFConverter), so enforce initialization here too.
    auto& schema = NifSchema::instance();
    if (!schema.loaded()) {
        std::string schema_error;
        if (!schema.load(default_nif_xml_path(), schema_error)) {
            error = "nif.xml initialization failed: " + schema_error;
            return false;
        }
    }
    document_ = &document;
    const size_t n = document.blocks().size();
    nodes_.assign(n, Node{});
    integer_extra_data_.assign(n, 0);
    next_extra_data_.assign(n, -1);
    geometry_by_block_.assign(n, -1);
    material_by_block_.assign(n, -1);
    texture_by_block_.assign(n, -1);
    skin_by_block_.assign(n, -1);

    const bool generic_10_stream = document.version() == 0x0A000100u &&
                                   document.user_version_2() == 0;
    Scene alignment_probe;
    if (generic_10_stream) {
        alignment_probe.document_ = &document;
        alignment_probe.nodes_.resize(n);
        alignment_probe.integer_extra_data_.resize(n);
        alignment_probe.next_extra_data_.resize(n, -1);
        alignment_probe.geometry_by_block_.resize(n, -1);
        alignment_probe.material_by_block_.resize(n, -1);
        alignment_probe.texture_by_block_.resize(n, -1);
        alignment_probe.skin_by_block_.resize(n, -1);
    }

    Reader r = document.reader(document.body_offset());
    for (uint32_t i = 0; i < n; ++i) {
        auto& block = document.blocks()[i];
        if (document.modern_block_table()) {
            if (!document.has_block_sizes()) {
                // r is a reader over the payload beginning at body_offset(),
                // while block offsets are consumed later as file offsets.
                // Keep the two coordinate systems separate; using r.tell()
                // directly made schema fallback read from the NIF header.
                block.header_offset = document.body_offset() + r.tell();
                block.data_offset = document.body_offset() + r.tell();
            } else {
                block.header_offset = block.data_offset;
                r.seek(block.data_offset);
            }
        } else {
            // TES3: skip zero *dwords* between blocks (common padding).
            // Do NOT skip individual zero bytes — that desyncs files whose next
            // sized_string length begins with a zero byte in a multi-byte sense
            // or that need exact alignment (caused mass body-part regressions).
            while (r.remaining() >= 4) {
                const size_t at = r.tell();
                uint32_t peek = 0;
                if (!r.u32(peek)) { r.seek(at); break; }
                if (peek == 0) continue;
                r.seek(at);
                break;
            }
            // Optional: at most 3 leading zero *bytes* only when the following u32
            // looks like a plausible type-name length (1..64). Safe recovery for
            // rare 2-byte gaps after TexDesc without eating real data.
            if (r.remaining() >= 5) {
                const size_t at = r.tell();
                uint8_t b0 = 0;
                if (r.u8(b0) && b0 == 0) {
                    size_t skipped = 1;
                    while (skipped < 3 && r.remaining() >= 4) {
                        const size_t at2 = r.tell();
                        uint8_t b = 0;
                        if (!r.u8(b) || b != 0) { r.seek(at2); break; }
                        ++skipped;
                    }
                    if (r.remaining() >= 4) {
                        const size_t at3 = r.tell();
                        uint32_t len = 0;
                        if (r.u32(len) && len >= 1 && len <= 64) {
                            r.seek(at3); // length looks like a type name — keep skip
                        } else {
                            r.seek(at); // revert: not a type boundary
                        }
                    } else {
                        r.seek(at);
                    }
                } else {
                    r.seek(at);
                }
            }
            block.header_offset = r.tell();
            // Block type names are short identifiers — never read multi-MB blobs as types.
            if (!r.sized_string(block.type, 128)) {
                error = "block " + std::to_string(i) + ": invalid type string at 0x"
                        + hex(static_cast<uint32_t>(block.header_offset))
                        + " (" + r.error() + ")";
                return false;
            }
            if (block.type.empty()) {
                error = "block " + std::to_string(i) + ": empty type name (stream desync) at 0x"
                        + hex(static_cast<uint32_t>(block.header_offset));
                return false;
            }
            if (!is_plausible_block_type(block.type)) {
                error = "block " + std::to_string(i)
                        + ": stream desync — type name not plausible: '"
                        + safe_token(block.type) + "' at 0x"
                        + hex(static_cast<uint32_t>(block.header_offset));
                return false;
            }
            block.data_offset = r.tell();
        }

        // Every block type must exist in the authoritative nif.xml schema. The
        // hand-written semantic decoder may then interpret the fields it needs,
        // but it may never invent a format type outside the schema.
        if (!NifSchema::instance().has_type(block.type)) {
            error = "block type not present in nif.xml: " + block.type;
            return false;
        }
        // Older Gamebryo streams can have zero-dword alignment padding before
        // un-sized blocks. Generic 10.0.1.0 files commonly pad even when a
        // zero name would also schema-skip. 10.0.1.2 is handled after a real
        // parse failure so a legitimate zero field is not skipped.
        const bool semantic_candidate_type = is_node_type(block.type) || is_geometry_type(block.type) ||
            is_texture_type(block.type);
        if (generic_10_stream && document.modern_block_table() &&
            !document.has_block_sizes() && r.remaining() >= 8) {
            const size_t local_start = r.tell();
            const size_t absolute_start = document.body_offset() + local_start;
            const auto can_parse_candidate = [&](size_t absolute_offset) {
                if (semantic_candidate_type) {
                    alignment_probe.nodes_[i] = Node{};
                    alignment_probe.integer_extra_data_[i] = 0;
                    alignment_probe.next_extra_data_[i] = -1;
                    alignment_probe.geometry_by_block_[i] = -1;
                    alignment_probe.material_by_block_[i] = -1;
                    alignment_probe.texture_by_block_[i] = -1;
                    alignment_probe.skin_by_block_[i] = -1;
                    alignment_probe.diagnostics_.erase(i);
                    alignment_probe.geometries_.clear();
                    alignment_probe.materials_.clear();
                    alignment_probe.textures_.clear();
                    alignment_probe.skins_.clear();
                    alignment_probe.controllers_.clear();
                    alignment_probe.lights_.clear();
                    alignment_probe.cameras_.clear();
                    alignment_probe.base_texture_by_property_.clear();
                    alignment_probe.alpha_by_property_.clear();
                    alignment_probe.uv_set_by_property_.clear();
                    Reader candidate = document.reader(absolute_offset);
                    std::string candidate_error;
                    if (!alignment_probe.parse_bethesda_block(i, block.type, candidate, candidate_error))
                        return false;
                    if (is_node_type(block.type) || is_geometry_type(block.type)) {
                        const Node& object = alignment_probe.nodes_[i];
                        if (!is_plausible_object_name(object.name)) return false;
                        const auto valid_reference = [n](int32_t reference) {
                            return reference == -1 || (reference >= 0 && static_cast<size_t>(reference) < n);
                        };
                        const auto valid_references = [&valid_reference](const std::vector<int32_t>& references) {
                            return std::all_of(references.begin(), references.end(), valid_reference);
                        };
                        if (!valid_references(object.extra_data) || !valid_references(object.properties) ||
                            !valid_references(object.children) || !valid_reference(object.collision_object) ||
                            !std::all_of(std::begin(object.translation), std::end(object.translation),
                                         [](float value) { return std::isfinite(value); }) ||
                            !std::isfinite(object.scale)) return false;
                        if (is_geometry_type(block.type) &&
                            (!valid_reference(object.geometry_data) || !valid_reference(object.skin_instance)))
                            return false;
                    } else if (is_texture_type(block.type)) {
                        const int32_t texture_index = alignment_probe.texture_by_block_[i];
                        if (texture_index < 0 || static_cast<size_t>(texture_index) >= alignment_probe.textures_.size())
                            return false;
                        if (!is_plausible_object_name(alignment_probe.textures_[texture_index].path)) return false;
                    }
                    return true;
                }

                Reader candidate = document.reader(absolute_offset);
                std::string candidate_error;
                if (schema.skip_block(candidate, block.type, document.version(), candidate_error,
                                      document.user_version(), document.user_version_2()))
                    return true;

                // The schema skip is the primary boundary check, but some
                // older generic streams have schema-known records whose
                // semantic decoder understands a stricter/earlier layout.
                // Probe in an isolated Scene so candidate checks cannot alter
                // the real scene's nodes, geometry, or reference indexes.
                Scene probe;
                probe.document_ = &document;
                probe.nodes_.resize(n);
                probe.integer_extra_data_.resize(n);
                probe.next_extra_data_.resize(n, -1);
                probe.geometry_by_block_.resize(n, -1);
                probe.material_by_block_.resize(n, -1);
                probe.texture_by_block_.resize(n, -1);
                probe.skin_by_block_.resize(n, -1);
                candidate = document.reader(absolute_offset);
                return probe.parse_bethesda_block(i, block.type, candidate, candidate_error);
            };
            const bool unaligned_block_is_valid = can_parse_candidate(absolute_start);
            if (generic_10_stream || !unaligned_block_is_valid) {
                // Some 10.0.1.0 files align the next block payload to a
                // 16-byte boundary with a short non-zero preamble. Do not
                // interpret that preamble as the next object's name/count:
                // accept the alignment only when the schema or semantic
                // decoder validates the block at the aligned position.
                const size_t alignment_padding = (16u - (absolute_start & 15u)) & 15u;
                if (!unaligned_block_is_valid && alignment_padding != 0 &&
                    alignment_padding + 4 <= r.remaining() &&
                    can_parse_candidate(absolute_start + alignment_padding)) {
                    r.seek(local_start + alignment_padding);
                    block.header_offset = absolute_start + alignment_padding;
                    block.data_offset = absolute_start + alignment_padding;
                }
            }
            if (r.tell() == local_start) {
                if (semantic_candidate_type) {
                    // Generic 10.0.1.0 scene blocks can have short non-zero
                    // prefixes. Search a bounded window, accepting a shift
                    // only when the semantic parser validates the candidate.
                    for (size_t padding = 1; padding <= 16 && padding + 4 <= r.remaining(); ++padding) {
                        if (can_parse_candidate(absolute_start + padding)) {
                            r.seek(local_start + padding);
                            block.header_offset = absolute_start + padding;
                            block.data_offset = absolute_start + padding;
                            break;
                        }
                    }
                } else {
                    for (size_t padding = 4; padding <= 16 && padding + 4 <= r.remaining(); padding += 4) {
                        bool all_zero = true;
                        for (size_t byte = 0; byte < padding; ++byte)
                            all_zero = all_zero && document.data()[absolute_start + byte] == 0;
                        if (!all_zero) break;
                        if (can_parse_candidate(absolute_start + padding)) {
                            r.seek(local_start + padding);
                            block.header_offset = absolute_start + padding;
                            block.data_offset = absolute_start + padding;
                            break;
                        }
                    }
                }
            }
        }
        // NIF 10.1.0.101 and 10.1.0.106 streams prefix each
        // un-sized block body with a zero Group ID. It predates the later
        // geometry-only Group ID represented in nif.xml, so consume it here
        // at the block boundary rather than inside a particular block parser.
        const uint32_t nif_version = document.version();
        if (document.modern_block_table() && !document.has_block_sizes() &&
            (nif_version == 0x0A010065u || nif_version == 0x0A01006Au)) {
            if (!r.skip(sizeof(uint32_t))) {
                error = "truncated Gamebryo 10.1 block Group ID";
                return false;
            }
            block.data_offset = document.body_offset() + r.tell();
        }
        bool ok = false;
        if (document.modern_block_table() && document.has_block_sizes()) {
            Reader br = document.reader(block.data_offset, block.data_size);
            bool schema_fallback = false;
            ok = parse_bethesda_block(i, block.type, br, error);
            if (!ok) {
                std::string schema_error;
                Reader fallback = document.reader(block.data_offset, block.data_size);
                if (schema.skip_block(fallback, block.type, document.version(), schema_error,
                                      document.user_version(), document.user_version_2())) {
                    diagnostics_[i] = "preserved after semantic decoder failure: " + error;
                    error.clear();
                    ok = true;
                    schema_fallback = true;
                }
            }
            if (ok && !schema_fallback && br.remaining() != 0) {
                diagnostics_[i] = "unconsumed block bytes: " + std::to_string(br.remaining());
            }
            r.seek(block.data_end - document.body_offset());
        } else if (document.modern_block_table()) {
            const size_t local_offset = r.tell();
            const size_t absolute_start = document.body_offset() + local_offset;
            // 10.0.1.2 exports insert a zero dword before every block. An
            // empty name is the same dword, so a named block still "parses"
            // if that pad is read as the name. When the shifted parse also
            // succeeds, keep it: the following-block score ties on these files.
            const bool legacy_pad = document.version() == 0x0A000102u &&
                absolute_start + 4 <= document.data().size() &&
                document.data()[absolute_start] == 0 && document.data()[absolute_start + 1] == 0 &&
                document.data()[absolute_start + 2] == 0 && document.data()[absolute_start + 3] == 0;
            auto parse_aligned = [&](size_t padding, std::string& parse_error) -> bool {
                r.seek(local_offset + padding);
                block.header_offset = absolute_start + padding;
                block.data_offset = absolute_start + padding;
                if (parse_bethesda_block(i, block.type, r, parse_error)) return true;
                const std::string semantic_error = parse_error;
                Reader fallback = document.reader(block.data_offset);
                std::string schema_error;
                if (schema.skip_block(fallback, block.type, document.version(), schema_error,
                                      document.user_version(), document.user_version_2())) {
                    diagnostics_[i] = "schema-skipped after semantic decoder failure: " + semantic_error;
                    parse_error.clear();
                    r.seek(local_offset + padding + fallback.tell());
                    return true;
                }
                r.seek(local_offset);
                parse_error = semantic_error + "; schema fallback failed: " + schema_error;
                return false;
            };
            if (!legacy_pad) {
                ok = parse_aligned(0, error);
            } else if (parse_aligned(4, error)) {
                ok = true;
            } else if (parse_aligned(0, error)) {
                ok = true;
            } else {
                ok = false;
                r.seek(local_offset);
                block.header_offset = absolute_start;
                block.data_offset = absolute_start;
            }
            block.data_end = document.body_offset() + r.tell();
            block.data_size = block.data_end - block.data_offset;
        } else {
            ok = parse_morrowind_block(i, block.type, r, error);
            block.data_end = r.tell();
            block.data_size = block.data_end - block.data_offset;
        }
        if (!ok) {
            std::ostringstream ss;
            ss << "block " << i << " (" << safe_token(block.type) << ") at 0x"
               << std::hex << block.data_offset;
            if (!error.empty()) ss << ": " << safe_token(error, 200);
            error = ss.str();
            return false;
        }
        block.has_known_size = true;
    }

    std::string root_error;
    if (!document.read_roots(r, root_error)) {
        // Some Bethesda streams put no legacy root footer after sized blocks.
        if (document.has_block_sizes()) {
            diagnostics_[n] = "root footer not present: " + root_error;
        } else {
            error = root_error;
            return false;
        }
    }
    return true;
}

bool Scene::parse_object_net(Reader& r, Node* node, std::string& error) {
    std::string name;
    if (!document_->read_string(r, name, error)) return false;
    if (node) node->name = name;
    if (document_->version() < V_10_0_1_0) {
        int32_t extra=-1, controller=-1;
        if (!read_ref(r,extra) || !read_ref(r,controller)) { error=r.error(); return false; }
        if (node && extra >= 0) node->extra_data.push_back(extra);
    } else {
        uint32_t count=0;
        if (!r.u32(count) || count > MAX_ARRAY) {
            error = r.error().empty()
                ? "invalid extra data count " + std::to_string(count) +
                      " at block offset 0x" + hex(static_cast<uint32_t>(r.tell()))
                : r.error();
            return false;
        }
        for (uint32_t i=0;i<count;++i) {
            int32_t x=-1;
            if (!read_ref(r,x)) { error=r.error(); return false; }
            if (node && x >= 0) node->extra_data.push_back(x);
        }
        int32_t controller=-1;
        if (!read_ref(r,controller)) { error=r.error(); return false; }
    }
    return true;
}

bool Scene::parse_bounding_volume(Reader& r, std::string& error, bool old_morrowind) {
    (void)old_morrowind;
    uint32_t type=0;
    if (!r.u32(type)) { error=r.error(); return false; }
    switch (type) {
        case 0: return r.skip(16);
        case 1: return r.skip(60);
        case 2: return r.skip(32);
        case 3: return r.skip(40);
        case 4: {
            uint32_t count=0; if(!r.u32(count)||count>4096) return false;
            for(uint32_t i=0;i<count;++i) if(!parse_bounding_volume(r,error,old_morrowind)) return false;
            return true;
        }
        case 5: return r.skip(16);
        default: error="unknown bounding volume type "+std::to_string(type); return false;
    }
}

bool Scene::parse_node(uint32_t index, const std::string& type, Reader& r, std::string& error, bool old) {
    Node& n=nodes_[index];
    if (type == "RootCollisionNode" || type == "AvoidNode")
        n.collision = true;
    if(!parse_object_net(r,&n,error)) return false;
    if(!read_av_transform_and_properties(r,n,document_->version(),document_->user_version_2(),old,error)) return false;
    uint32_t count=0; if(!r.u32(count)||count>MAX_ARRAY){error="invalid child count";return false;}
    n.children.resize(count); for(auto& c:n.children) if(!read_ref(r,c)){error=r.error();return false;}
    // Num Effects was added to Bethesda-stream NiNode blocks. Generic
    // Gamebryo 10.0.1.0 NIFs have no BS stream and end this base layout after
    // Children; consuming an effects count steals bytes from the next block.
    const uint32_t bs_stream_version = document_->user_version_2();
    if (bs_stream_version != 0 && bs_stream_version < 130) {
        uint32_t effects=0; if(!r.u32(effects)||effects>MAX_ARRAY){error="invalid effect count";return false;}
        for(uint32_t i=0;i<effects;++i){int32_t x=-1;if(!read_ref(r,x)){error=r.error();return false;}}
    }
    if(type=="NiSwitchNode" || type=="NiLODNode") { uint16_t flags=0; uint32_t active=0; if(document_->version() >= 0x0A010000u && !r.u16(flags)){error=r.error();return false;} if(!r.u32(active)){error=r.error();return false;} }
    if(type=="NiBillboardNode" && !old){ uint16_t mode=0; if(!r.u16(mode)){error=r.error();return false;} }
    if(type=="NiLODNode") {
        if(old){ if(!r.skip(12)) return false; uint32_t levels=0;if(!r.u32(levels)||levels>4096)return false; if(!r.skip(static_cast<size_t>(levels)*8))return false; }
        else { int32_t lod=-1; if(!read_ref(r,lod)){error=r.error();return false;} }
    }
    return true;
}

bool Scene::parse_geometry(uint32_t index, const std::string& type, Reader& r, std::string& error, bool old) {
    Node& n=nodes_[index];
    if(!parse_object_net(r,&n,error)) return false;
    if(!read_av_transform_and_properties(r,n,document_->version(),document_->user_version_2(),old,error)) return false;
    n.geometry=true;
    if(!read_ref(r,n.geometry_data)||!read_ref(r,n.skin_instance)){error=r.error();return false;}
    if(!old) {
        bool has_shader=false; if(!r.boolean(has_shader,false)){error=r.error();return false;}
        if(has_shader){std::string shader;int32_t extra=-1;if(!document_->read_string(r,shader,error)||!r.i32(extra)){if(error.empty())error=r.error();return false;}}
        if(type=="NiParticleSystem" || type=="NiMeshParticleSystem") { bool world=true;uint32_t modifiers=0;if(!r.boolean(world,false)||!r.u32(modifiers)||modifiers>MAX_ARRAY){error=r.error();return false;}for(uint32_t i=0;i<modifiers;++i){int32_t m=-1;if(!read_ref(r,m)){error=r.error();return false;}} }
    }
    (void)type;
    return true;
}

bool Scene::parse_geometry_data(uint32_t index, const std::string& type, Reader& r, std::string& error, bool old) {
    Geometry g; g.name=type+"#"+std::to_string(index);
    if(!old && document_->version() >= 0x0A010072u) { int32_t group_id=0; if(!r.i32(group_id)){error=r.error();return false;} }
    uint16_t nv=0;
    if(!r.u16(nv)){error=r.error();return false;}
    if(!old&&document_->version()>=0x0A010000u){uint8_t keep=0,compress=0;if(!r.u8(keep)||!r.u8(compress)){error=r.error();return false;}}
    bool has_vertices=false;
    const bool wide_legacy_bool = document_->version() <= 0x04000002u;
    if(!r.boolean(has_vertices,old ? wide_legacy_bool : false)){error=r.error();return false;}
    if(has_vertices){
        g.positions.resize(static_cast<size_t>(nv)*3);
        for(uint16_t i=0;i<nv;++i){Vector3 v;if(!r.vec3(v)){error=r.error();return false;}g.positions[i*3]=v.x;g.positions[i*3+1]=v.y;g.positions[i*3+2]=v.z;}
    }
    auto read_uv_sets = [&](uint32_t count) {
        if(count>16){error="unreasonable UV set count";return false;}
        g.uv_sets.resize(count);
        for(uint32_t set=0;set<count;++set){
            auto& uv=g.uv_sets[set];uv.resize(static_cast<size_t>(nv)*2);
            for(uint16_t i=0;i<nv;++i){float u=0,v=0;if(!r.f32(u)||!r.f32(v)){error=r.error();return false;}uv[i*2]=u;uv[i*2+1]=old?v:1.0f-v;}
        }
        if(!g.uv_sets.empty())g.uvs=g.uv_sets.front();
        return true;
    };
    uint16_t data_flags16=0;
    if(old){
        // NetImmerse/TES3 geometry keeps the common vertex attributes first.
        // The UV flags follow vertex colors; 4.0.0.2 alone adds a Has UV bool.
        bool has_normals=false;
        if(!r.boolean(has_normals,wide_legacy_bool)){error=r.error();return false;}
        if(has_normals){g.normals.resize(static_cast<size_t>(nv)*3);for(uint16_t i=0;i<nv;++i){Vector3 v;if(!r.vec3(v)){error=r.error();return false;}g.normals[i*3]=v.x;g.normals[i*3+1]=v.y;g.normals[i*3+2]=v.z;}}
        Vector3 center{};float radius=0;
        if(!r.vec3(center)||!r.f32(radius)){error=r.error();return false;}
        bool has_colors=false;
        if(!r.boolean(has_colors,wide_legacy_bool)){error=r.error();return false;}
        if(has_colors&&!read_color4_array(r,g.colors,nv)){error=r.error();return false;}
        if(!r.u16(data_flags16)){error=r.error();return false;}
        bool has_uv=true;
        if(document_->version()<=0x04000002u && !r.boolean(has_uv,true)){error=r.error();return false;}
        if(has_uv && !read_uv_sets(data_flags16&63u))return false;
    }else{
        // Bethesda NiGeometryData follows nif.xml's field order: flags precede
        // normals, then bounds/colors/UVs, consistency and additional data.
        bool has_normals=false;
        if(!r.u16(data_flags16)||!r.boolean(has_normals,false)){error=r.error();return false;}
        if(has_normals){
            g.normals.resize(static_cast<size_t>(nv)*3);
            for(uint16_t i=0;i<nv;++i){Vector3 v;if(!r.vec3(v)){error=r.error();return false;}g.normals[i*3]=v.x;g.normals[i*3+1]=v.y;g.normals[i*3+2]=v.z;}
            if(document_->version()>=0x0A010000u && (data_flags16&0x1000u)){
                if(!r.skip(static_cast<size_t>(nv)*3u*sizeof(float)*2u)){error=r.error();return false;}
            }
        }
        Vector3 center{};float radius=0;
        if(!r.vec3(center)||!r.f32(radius)){error=r.error();return false;}
        bool has_colors=false;
        if(!r.boolean(has_colors,false)){error=r.error();return false;}
        if(has_colors&&!read_color4_array(r,g.colors,nv)){error=r.error();return false;}
        if(!read_uv_sets(data_flags16&63u))return false;
        uint16_t consistency=0;int32_t additional_data=-1;
        if(document_->version()>=0x0A000100u && !r.u16(consistency)){error=r.error();return false;}
        if(document_->version()>=0x14000004u && !r.i32(additional_data)){error=r.error();return false;}
    }
    if(type=="NiLinesData") {
        for(uint16_t i=0;i<nv;++i){bool connected=false;if(!r.boolean(connected,old ? wide_legacy_bool : false)){error=r.error();return false;}}
        geometry_by_block_[index]=-1; return true;
    }
    if(type=="NiParticlesData" || type=="NiRotatingParticlesData" || type=="NiAutoNormalParticlesData") {
        // OpenMW / nif.xml TES3 (≤4.0.0.2): after NiGeometryData —
        //   NumParticles u16, ParticleRadius f32, NumActive u16, HasSizes bool,
        //   Sizes[numVertices]?, and for NiRotatingParticlesData: HasRotations + Quats.
        if(old) {
            uint16_t num_particles=0; float radius=0; uint16_t active=0; bool has_sizes=false;
            if(!r.u16(num_particles)||!r.f32(radius)||!r.u16(active)||!r.boolean(has_sizes,wide_legacy_bool)){
                error=r.error().empty()?"invalid NiParticlesData (TES3)":r.error(); return false;
            }
            (void)num_particles;
            if(has_sizes && !r.skip(static_cast<size_t>(nv)*4u)){error=r.error();return false;}
            if(type=="NiRotatingParticlesData"){
                bool has_rot=false;
                if(!r.boolean(has_rot,wide_legacy_bool)){error=r.error();return false;}
                if(has_rot && !r.skip(static_cast<size_t>(nv)*16u)){error=r.error();return false;}
            }
        } else {
            bool has_radii=false;if(!r.boolean(has_radii,false)){error=r.error();return false;}
            if(has_radii&&!r.skip(static_cast<size_t>(nv)*4))return false;
            uint16_t active=0;bool has_sizes=false;
            if(!r.u16(active)||!r.boolean(has_sizes,false)){error=r.error();return false;}
            if(has_sizes&&!r.skip(static_cast<size_t>(nv)*4))return false;
            bool has_rot=false;if(!r.boolean(has_rot,false)){error=r.error();return false;}
            if(has_rot&&!r.skip(static_cast<size_t>(nv)*16))return false;
            bool has_angles=false;if(!r.boolean(has_angles,false))return false;
            if(has_angles&&!r.skip(static_cast<size_t>(nv)*4))return false;
            bool has_axes=false;if(!r.boolean(has_axes,false))return false;
            if(has_axes&&!r.skip(static_cast<size_t>(nv)*12))return false;
        }
        geometry_by_block_[index]=-1; return true;
    }
    uint16_t num_triangles=0;if(!r.u16(num_triangles)){error=r.error();return false;}
    if(type=="NiTriShapeData" || type=="NiScreenElementsData"){
        uint32_t tri_points=0;if(!r.u32(tri_points)){error=r.error();return false;}
        bool has_triangles=true;
        if(!old && document_->version()>=0x0A010000u && !r.boolean(has_triangles,false)){
            error=r.error();return false;
        }
        if(has_triangles){
            if(tri_points/3u!=num_triangles){error="triangle point count does not match triangle count";return false;}
            g.indices.reserve(static_cast<size_t>(num_triangles)*3);
            for(uint16_t i=0;i<num_triangles;++i){uint16_t a,b,c;if(!r.u16(a)||!r.u16(b)||!r.u16(c)){error=r.error();return false;}g.indices.push_back(a);g.indices.push_back(c);g.indices.push_back(b);}
        }
        uint16_t groups=0;if(!r.u16(groups)){error=r.error();return false;}
        for(uint16_t i=0;i<groups;++i){uint16_t count=0;if(!r.u16(count)||count>nv){error="invalid match group";return false;}if(!r.skip(static_cast<size_t>(count)*2))return false;}
        if(type=="NiScreenElementsData") { uint16_t max_polys=0;if(!r.u16(max_polys))return false;if(!r.skip(static_cast<size_t>(max_polys)*8))return false;if(!r.skip(static_cast<size_t>(max_polys)*2))return false;uint16_t x=0;if(!r.u16(x)||!r.u16(x)||!r.u16(x)||!r.u16(x))return false; }
    } else if(type=="NiTriStripsData"){
        uint16_t strips=0;if(!r.u16(strips)||strips>4096){error="invalid strip count";return false;}std::vector<uint16_t> lengths(strips);for(auto& x:lengths)if(!r.u16(x)){error=r.error();return false;}
        bool has_points=true;if(!old&&document_->version()>=0x0A000103u&&!r.boolean(has_points,false)){error=r.error();return false;}
        if(has_points){for(uint16_t len:lengths){std::vector<uint16_t> pts(len);for(auto& p:pts)if(!r.u16(p)){error=r.error();return false;}for(size_t j=2;j<pts.size();++j){if((j&1)==0){g.indices.push_back(pts[j-2]);g.indices.push_back(pts[j-1]);g.indices.push_back(pts[j]);}else{g.indices.push_back(pts[j-1]);g.indices.push_back(pts[j-2]);g.indices.push_back(pts[j]);}}}}
    } else {
        error="unsupported geometry data block "+type; return false;
    }
    geometry_by_block_[index]=static_cast<int32_t>(geometries_.size());
    geometries_.push_back(std::move(g));
    return true;
}

bool Scene::parse_material(uint32_t index, Reader& r, std::string& error) {
    // NiMaterialProperty : NiProperty : NiObjectNET — has name + extra + controller
    Material m;
    if (!parse_object_net(r, nullptr, error)) return false;
    uint16_t flags = 0;
    Color3 a{1,1,1}, d{1,1,1}, s{}, e{};
    // Flags present through 10.0.1.2 (includes all TES3)
    if (document_->version() <= 0x0A000102u && !r.u16(flags)) {
        error = r.error();
        return false;
    }
    const uint32_t bs_stream = document_->user_version_2();
    if ((bs_stream <= 26 && (!r.color3(a) || !r.color3(d))) ||
        !r.color3(s) || !r.color3(e) || !r.f32(m.glossiness) || !r.f32(m.alpha)) {
        error = r.error();
        return false;
    }
    if (bs_stream > 21) {
        float emissive_multiplier = 1.0f;
        if (!r.f32(emissive_multiplier)) { error = r.error(); return false; }
        e.r *= emissive_multiplier;
        e.g *= emissive_multiplier;
        e.b *= emissive_multiplier;
    }
    m.ambient[0]=a.r; m.ambient[1]=a.g; m.ambient[2]=a.b;
    m.diffuse[0]=d.r; m.diffuse[1]=d.g; m.diffuse[2]=d.b;
    m.specular[0]=s.r; m.specular[1]=s.g; m.specular[2]=s.b;
    m.emissive[0]=e.r; m.emissive[1]=e.g; m.emissive[2]=e.b;
    material_by_block_[index] = static_cast<int32_t>(materials_.size());
    materials_.push_back(std::move(m));
    return true;
}

bool Scene::parse_texturing(uint32_t index, Reader& r, std::string& error, bool old) {
    // NiTexturingProperty : NiProperty : NiObjectNET
    if (!parse_object_net(r, nullptr, error)) return false;

    uint16_t flags16 = 0;
    const uint32_t version = document_->version();
    if ((version <= 0x0A000102u || version >= 0x14010002u) && !r.u16(flags16)) {
        error = r.error(); return false;
    }
    uint32_t apply = 0, count = 0;
    if (version >= 0x0303000Du && version <= 0x14010001u && !r.u32(apply)) {
        error = r.error(); return false;
    }
    // Apply Mode exists through 20.1.0.1, while the Flags field is absent
    // from the Oblivion 20.0.0.x layout.
    if (!r.u32(count) || count > 32) {
        error = r.error().empty() ? "invalid texturing property header" : r.error();
        return false;
    }

    // Read one optional TexDesc. Returns false on stream error.
    // bump_extras: after TexDesc, TES3 also has luma scale/offset + Matrix22.
    auto read_texdesc = [&](int32_t& src, bool bump_extras, uint32_t* uv_set_out = nullptr) -> bool {
        // nif.xml TexDesc (≤20.0.0.5 / TES3):
        //   Source Ref, Clamp u32, Filter u32, UV Set u32 (not u16!),
        //   PS2 L short, PS2 K short, Unknown Short 1 ushort (until 4.1.0.12)
        // Wrong UV width under-reads 2 bytes per map → next type length reads
        // float data (often 0x3F80 = 1.0f → "length 16256").
        if (!read_ref(r, src)) return false;
        const uint32_t version = document_->version();
        uint32_t uv = 0;
        if (version >= 0x14010003u) {
            uint16_t flags = 0;
            if (!r.u16(flags)) return false;
            if (version >= 0x14050004u) {
                uint16_t max_anisotropy = 0;
                if (!r.u16(max_anisotropy)) return false;
            }
        } else {
            uint32_t clamp = 0, filter = 0;
            if (!r.u32(clamp) || !r.u32(filter) || !r.u32(uv)) return false;
        }
        if (uv_set_out) *uv_set_out = uv;
        // PS2 L/K remain in the generic Gamebryo TexDesc through 10.4.0.1,
        // including TES4-era files; the final unknown ushort is an older
        // field that ends at 4.1.0.12. These values are present regardless
        // of whether the containing scene uses the TES3 block layout.
        if (version <= 0x0A040001u && !r.skip(4)) return false;
        if (version <= 0x0401000Cu && !r.skip(2)) return false;
        if (version >= 0x0A010000u) {
            bool transform = false;
            if (!r.boolean(transform, false)) return false;
            if (transform) {
                Vector2 tr{}, sc{}, center{};
                float rot = 0;
                uint32_t method = 0;
                if (!r.vec2(tr) || !r.vec2(sc) || !r.f32(rot) || !r.u32(method) || !r.vec2(center))
                    return false;
            }
        }
        if (bump_extras) {
            // luma bias (2f) + bump matrix 2x2 (4f)
            if (!r.skip(2*4 + 4*4)) return false;
        }
        return true;
    };

    auto read_slot = [&](int32_t& src, bool bump_extras) -> bool {
        bool has = false;
        const bool wide_legacy_bool = document_->version() <= 0x04000002u;
        if (!r.boolean(has, old ? wide_legacy_bool : false)) return false;
        if (!has) return true;
        return read_texdesc(src, bump_extras, nullptr);
    };

    // Fixed slot order: base, dark, detail, gloss, glow, [bump], [decal0..]
    int32_t base = -1, ignored = -1;
    bool base_has = false;
    const bool wide_legacy_bool = document_->version() <= 0x04000002u;
    if (!r.boolean(base_has, old ? wide_legacy_bool : false)) { error = r.error(); return false; }
    uint32_t base_uv_set = 0;
    if (base_has && !read_texdesc(base, false, &base_uv_set)) { error = r.error().empty() ? "base texture slot" : r.error(); return false; }
    if (!read_slot(ignored, false)) { error = r.error().empty() ? "dark texture slot" : r.error(); return false; }
    if (!read_slot(ignored, false)) { error = r.error().empty() ? "detail texture slot" : r.error(); return false; }
    if (!read_slot(ignored, false)) { error = r.error().empty() ? "gloss texture slot" : r.error(); return false; }
    if (!read_slot(ignored, false)) { error = r.error().empty() ? "glow texture slot" : r.error(); return false; }

    // Bump map only if TextureCount > 5 — extras ONLY when has_bump is true
    if (count > 5) {
        if (!read_slot(ignored, /*bump_extras=*/true)) {
            error = r.error().empty() ? "bump texture slot" : r.error();
            return false;
        }
    }

    const bool has_fo3_texture_slots = version >= 0x14020005u;
    if (has_fo3_texture_slots && count > 6 &&
        !read_slot(ignored, false)) {
        error = r.error().empty() ? "normal texture slot" : r.error();
        return false;
    }
    if (has_fo3_texture_slots && count > 7) {
        float parallax_offset = 0.0f;
        if (!read_slot(ignored, false) || !r.f32(parallax_offset)) {
            error = r.error().empty() ? "parallax texture slot" : r.error();
            return false;
        }
    }

    // Decal slots move after normal/parallax maps in Fallout 3 and later.
    const uint32_t first_decal_count = has_fo3_texture_slots ? 8u : 6u;
    if (count > first_decal_count) {
        const uint32_t decals = std::min<uint32_t>(4, count - first_decal_count);
        for (uint32_t i = 0; i < decals; ++i) {
            if (!read_slot(ignored, false)) {
                error = r.error().empty() ? "decal texture slot" : r.error();
                return false;
            }
        }
    }

    // Fallout 3 20.2.0.7 NiTexturingProperty blocks end after the fixed
    // texture/decal slots. The generic NIF schema's shader-texture count is
    // absent in retail FO3 blocks (the shader property owns the actual maps).
    // With sized blocks, reading it here reports a truncated integer at the
    // exact end of otherwise valid FO3 property bodies.
    const bool fo3_texturing_layout = version >= V_20_2_0_5;
    if (document_->version() >= V_10_0_1_0 && !fo3_texturing_layout) {
        uint32_t shader_count = 0;
        if (!r.u32(shader_count) || shader_count > 64) {
            error = r.error().empty() ? "shader texture count" : r.error();
            return false;
        }
        for (uint32_t i = 0; i < shader_count; ++i) {
            bool has = false;
            if (!r.boolean(has, false)) { error = r.error(); return false; }
            if (has) {
                if (!read_texdesc(ignored, false)) { error = r.error(); return false; }
                uint32_t id = 0;
                if (!r.u32(id)) { error = r.error(); return false; }
            }
        }
    }

    (void)flags16;
    (void)apply;
    base_texture_by_property_[index] = base;
    uv_set_by_property_[index] = base_uv_set;
    diagnostics_[index] = "texturing property parsed";
    return true;
}

bool Scene::parse_source_texture(uint32_t index, Reader& r, std::string& error, bool old) {
    (void)old;
    Texture t;
    if(!parse_object_net(r,nullptr,error))return false;
    uint8_t external=0;if(!r.u8(external)){error=r.error();return false;}
    const uint32_t version=document_->version();
    constexpr uint32_t V_10_0_1_3=0x0A000103u;
    constexpr uint32_t V_10_1_0_0=0x0A010000u;
    if(external){
        if(!document_->read_string(r,t.path,error))return false;
        if(version>=V_10_1_0_0){int32_t pixel=-1;if(!read_ref(r,pixel)){error=r.error();return false;}}
    }else if(version<=V_10_0_1_3){
        uint8_t internal=0;if(!r.u8(internal)){error=r.error();return false;}
        if(internal){int32_t ref=-1;if(!read_ref(r,ref)){error=r.error();return false;}}
    }else{
        std::string source;if(!document_->read_string(r,source,error))return false;
        int32_t pixel=-1;if(!read_ref(r,pixel)){error=r.error();return false;}
    }
    uint32_t layout=0,mips=0,alpha=0;if(!r.u32(layout)||!r.u32(mips)||!r.u32(alpha)){error=r.error();return false;}
    uint8_t stat=0;if(!r.u8(stat)){error=r.error();return false;}
    if(version>=0x0A010067u){bool direct=true;if(!r.boolean(direct,false)){error=r.error();return false;}}
    if(version>=V_20_2_0_5){bool persist=false;if(!r.boolean(persist,false)){error=r.error();return false;}}
    texture_by_block_[index]=static_cast<int32_t>(textures_.size());textures_.push_back(std::move(t));return true;
}

bool Scene::parse_skin_data(uint32_t index, Reader& r, std::string& error, bool old) {
    (void)old;
    Skin s;
    if(!r.transform(s.transform)){error=r.error();return false;}
    const uint32_t version = document_->version();
    uint32_t bones=0;if(!r.u32(bones)||bones>MAX_ARRAY){error="invalid bone count";return false;}
    // NiSkinData stores its optional partition link by NIF version, not by
    // whether the surrounding scene uses the TES3 decoder. The link remains
    // present in TES4 10.0.1.2 and disappears at 10.1.0.0.
    if(version>=V_4_0_0_2 && version<=V_10_1_0_0){int32_t partition=-1;if(!read_ref(r,partition)){error=r.error();return false;}}
    bool weights=true;if(version>=V_4_2_1_0){if(!r.boolean(weights,false)){error=r.error();return false;}}
    s.bone_data.resize(bones);
    for(uint32_t i=0;i<bones;++i){
        if(!r.transform(s.bone_data[i].transform)){error=r.error();return false;}
        Vector3 c{};float rad=0;if(!r.vec3(c)||!r.f32(rad)){error=r.error();return false;}
        uint16_t count=0;if(!r.u16(count)){error="invalid skin weight count";return false;}
        if(weights){s.bone_data[i].vertex_indices.resize(count);s.bone_data[i].weights.resize(count);for(uint16_t j=0;j<count;++j){if(!r.u16(s.bone_data[i].vertex_indices[j])||!r.f32(s.bone_data[i].weights[j])){error=r.error();return false;}}}
    }
    skin_by_block_[index]=static_cast<int32_t>(skins_.size());skins_.push_back(std::move(s));return true;
}

bool Scene::parse_skin_instance(uint32_t index, Reader& r, std::string& error, bool old) {
    (void)old;
    Skin s;
    if(!read_ref(r,s.data)){error=r.error();return false;}
    // The partition reference was added at 10.1.0.101. TES4 10.0.1.2 still
    // stores Skeleton Root immediately after Data, regardless of decoder path.
    if(document_->version()>=0x0A010065u){int32_t partition=-1;if(!read_ref(r,partition)){error=r.error();return false;}}
    if(!read_ref(r,s.skeleton_root)){error=r.error();return false;}
    uint32_t bones=0;if(!r.u32(bones)||bones>MAX_ARRAY){error="invalid skin instance bone count";return false;}
    s.bones.resize(bones);for(auto& b:s.bones)if(!read_ref(r,b)){error=r.error();return false;}
    skin_by_block_[index]=static_cast<int32_t>(skins_.size());skins_.push_back(std::move(s));return true;
}

bool Scene::parse_controller(uint32_t index, const std::string& type, Reader& r, std::string& error, bool old) {
    // NiTimeController base (TES3 always has Target).
    int32_t next=-1,target=-1;uint16_t flags=0;float freq=0,phase=0,start=0,stop=0;
    if(!read_ref(r,next)||!r.u16(flags)||!r.f32(freq)||!r.f32(phase)||!r.f32(start)||!r.f32(stop)||!read_ref(r,target)){
        error=r.error().empty()?"invalid NiTimeController":r.error(); return false;
    }
    auto push_ctrl = [&](int32_t data) {
        Controller c;
        c.type = type; c.target = target; c.data = data;
        c.frequency = freq; c.phase = phase; c.start_time = start; c.stop_time = stop; c.flags = flags;
        controllers_.push_back(std::move(c));
    };

    if(type=="NiKeyframeController"||type=="NiTransformController"){
        int32_t data=-1;if(!read_ref(r,data)){error=r.error();return false;}
        push_ctrl(data); return true;
    }
    if(type=="NiUVController"||type=="NiUVCoordController"){
        uint16_t set=0;int32_t data=-1;
        if(!r.u16(set)||!read_ref(r,data)){error=r.error();return false;}
        push_ctrl(data); return true;
    }
    if(type=="NiGeomMorpherController"){
        // TES3 (4.0.0.2): MorphData ref + AlwaysUpdate u8 (no morph-flags u32)
        int32_t data=-1; uint8_t always=0;
        if(!read_ref(r,data)||!r.u8(always)){error=r.error();return false;}
        push_ctrl(data); return true;
    }
    if(type=="NiAlphaController"||type=="NiRollController"||type=="NiVisController"||
       type=="NiMaterialColorController"||type=="NiLightColorController"||type=="NiFloatController"){
        int32_t data=-1; if(!read_ref(r,data)){error=r.error();return false;}
        push_ctrl(data); return true;
    }
    if(type=="NiLookAtController"){
        int32_t look=-1; if(!read_ref(r,look)){error=r.error();return false;}
        push_ctrl(look); return true;
    }
    if(type=="NiPathController"){
        // TES3: bank/smooth floats + path/percent data refs
        float bank_dir=0,max_bank=0,smooth=0; int32_t path=-1,pct=-1; uint16_t follow=0;
        if(!r.f32(bank_dir)||!r.f32(max_bank)||!r.f32(smooth)||!r.u16(follow)||
           !read_ref(r,path)||!read_ref(r,pct)){error=r.error();return false;}
        push_ctrl(path); return true;
    }
    if(type=="NiFlipController"){
        uint32_t tex_slot=0; float t0=0,delta=0; uint32_t nsrc=0;
        if(!r.u32(tex_slot)||!r.f32(t0)||!r.f32(delta)||!r.u32(nsrc)||nsrc>MAX_ARRAY){
            error=r.error().empty()?"invalid NiFlipController":r.error(); return false;
        }
        for(uint32_t i=0;i<nsrc;++i){int32_t s=-1;if(!read_ref(r,s)){error=r.error();return false;}}
        push_ctrl(-1); return true;
    }
    // Lights / candles: full emission payload (OpenMW NiParticleSystemController::read for ≥3.3.0.13)
    if(type=="NiParticleSystemController"||type=="NiBSPArrayController"){
        float speed=0,speed_var=0,decl=0,decl_var=0,planar=0,planar_var=0;
        float init_nx=0,init_ny=0,init_nz=0;
        float col[4]={}; float init_size=0, emit_start=0, emit_stop=0;
        if(!r.f32(speed)||!r.f32(speed_var)||!r.f32(decl)||!r.f32(decl_var)||
           !r.f32(planar)||!r.f32(planar_var)||
           !r.f32(init_nx)||!r.f32(init_ny)||!r.f32(init_nz)||
           !r.f32(col[0])||!r.f32(col[1])||!r.f32(col[2])||!r.f32(col[3])||
           !r.f32(init_size)||!r.f32(emit_start)||!r.f32(emit_stop)){
            error=r.error().empty()?"invalid NiParticleSystemController body":r.error(); return false;
        }
        uint8_t reset_ps=0; float birth=0, life=0, life_var=0; uint16_t emit_flags=0;
        float edim[3]={}; int32_t emitter=-1;
        if(!r.u8(reset_ps)||!r.f32(birth)||!r.f32(life)||!r.f32(life_var)||!r.u16(emit_flags)||
           !r.f32(edim[0])||!r.f32(edim[1])||!r.f32(edim[2])||!read_ref(r,emitter)){
            error=r.error().empty()?"invalid NiParticleSystemController emitter":r.error(); return false;
        }
        uint16_t num_spawn_gen=0, spawn_mult=0, num_particles=0, num_valid=0;
        float pct_spawned=0, spawn_speed_chaos=0, spawn_dir_chaos=0;
        if(!r.u16(num_spawn_gen)||!r.f32(pct_spawned)||!r.u16(spawn_mult)||
           !r.f32(spawn_speed_chaos)||!r.f32(spawn_dir_chaos)||
           !r.u16(num_particles)||!r.u16(num_valid)){
            error=r.error().empty()?"invalid NiParticleSystemController particles header":r.error(); return false;
        }
        // NiParticleInfo (TES3): vel3 + rotAxis3 + age + lifespan + lastUpdate + spawnGen u16 + code u16 = 40 bytes
        if(!r.skip(static_cast<size_t>(num_particles)*40u)){error=r.error();return false;}
        int32_t emitter_mod=-1, modifier=-1, collider=-1; uint8_t static_bound=0;
        if(!read_ref(r,emitter_mod)||!read_ref(r,modifier)||!read_ref(r,collider)||!r.u8(static_bound)){
            error=r.error().empty()?"invalid NiParticleSystemController footer":r.error(); return false;
        }
        push_ctrl(modifier); return true;
    }

    // Unknown controller: TES3 bodies are usually a single Data ref after the shared header.
    // Consume that ref when possible so the stream stays aligned; preserve it in diagnostics.
    (void)index;
    if(old){
        int32_t data=-1;
        if(r.remaining() >= 4 && read_ref(r,data)){
            diagnostics_[index] = "controller body best-effort (data ref only): " + type;
            push_ctrl(data);
            return true;
        }
        error="unsupported TES3 controller body: "+type;
        return false;
    }
    push_ctrl(-1);
    return true;
}

bool Scene::skip_property(const std::string& type, Reader& r, std::string& error, bool old) {
    // All Ni*Property types derive from NiObjectNET
    if (!parse_object_net(r, nullptr, error)) return false;
    if(type=="NiZBufferProperty"){uint16_t flags=0;if(!r.u16(flags)){error=r.error();return false;}if(document_->version()>=0x0401000Cu){uint32_t func=0;if(!r.u32(func)){error=r.error();return false;}}return true;}
    if(type=="NiVertexColorProperty"){uint16_t flags=0;uint32_t source=0,lighting=0;if(!r.u16(flags)||!r.u32(source)||!r.u32(lighting)){error=r.error();return false;}return true;}
    if(type=="NiShadeProperty"||type=="NiSpecularProperty"||type=="NiWireframeProperty"||type=="NiDitherProperty"){uint16_t flags=0;return r.u16(flags);}
    if(type=="NiStencilProperty"){
        const uint32_t version = document_->version();
        // 20.1.0.3 packs stencil state into a flag word plus ref/mask.
        if (version >= 0x14010003u) {
            uint16_t flags = 0; uint32_t ref = 0, mask = 0;
            if (!r.u16(flags) || !r.u32(ref) || !r.u32(mask)) { error = r.error(); return false; }
            return true;
        }
        // Flags exist only through 10.0.1.2. Draw Mode remains through 20.0.0.5,
        // so Oblivion and 10.2 files are enabled + seven uints with no flag word.
        uint16_t flags = 0; uint8_t enabled = 0;
        uint32_t func = 0, ref = 0, mask = 0, fail = 0, zfail = 0, pass = 0, draw = 0;
        if (version <= 0x0A000102u && !r.u16(flags)) { error = r.error(); return false; }
        if (!r.u8(enabled) || !r.u32(func) || !r.u32(ref) || !r.u32(mask) ||
            !r.u32(fail) || !r.u32(zfail) || !r.u32(pass) || !r.u32(draw)) {
            error = r.error(); return false;
        }
        (void)old;
        return true;
    }
    error="unsupported property block "+type;return false;
}

bool Scene::parse_alpha_property(uint32_t index, Reader& r, std::string& error) {
    if (!parse_object_net(r, nullptr, error)) return false;
    uint16_t flags = 0;
    uint8_t threshold = 0;
    if (!r.u16(flags) || !r.u8(threshold)) { error = r.error(); return false; }
    // NIF flags: bit 0 enables blending; bit 9 enables alpha testing. Alpha
    // testing takes precedence for cutout surfaces such as tree foliage.
    const auto mode = (flags & (1u << 9)) != 0 ? sunder::scene::AlphaMode::Mask
        : ((flags & 1u) != 0 ? sunder::scene::AlphaMode::Blend : sunder::scene::AlphaMode::Opaque);
    alpha_by_property_[index] = {mode, static_cast<float>(threshold) / 255.0f};
    return true;
}

bool Scene::to_legacy_info(NIFInfo& info, std::string& error) const {
    (void)error;
    info = NIFInfo{};
    info.version = document_->header_string();
    info.version_number = document_->version();
    info.user_version = document_->user_version();
    info.num_blocks = static_cast<uint32_t>(document_->blocks().size());
    info.root = std::make_unique<NIFNode>();
    info.root->name = "Root";

    std::unordered_set<int32_t> parented;
    for(size_t i=0;i<nodes_.size();++i) for(int32_t c:nodes_[i].children) if(c>=0) parented.insert(c);
    std::unordered_set<int32_t> active;
    std::function<std::unique_ptr<NIFNode>(int32_t)> build = [&](int32_t idx)->std::unique_ptr<NIFNode>{
        if(idx<0||idx>=static_cast<int32_t>(nodes_.size())||active.count(idx))return nullptr;
        active.insert(idx);
        const auto& b=document_->blocks()[idx];
        const auto& src=nodes_[idx];
        auto out=std::make_unique<NIFNode>();out->name=src.name.empty()?b.type:src.name;
        std::copy(src.translation,src.translation+3,out->translation);std::copy(src.rotation,src.rotation+4,out->rotation);out->scale=src.scale;
        out->is_collision = src.collision || b.type == "RootCollisionNode" || b.type == "AvoidNode";
        if(src.geometry && src.geometry_data>=0 && src.geometry_data<static_cast<int32_t>(geometry_by_block_.size())){
            int32_t gi=geometry_by_block_[src.geometry_data];
            if(gi>=0){const auto& g=geometries_[gi];NIFMesh m;m.name=g.name;m.vertices=g.positions;m.normals=g.normals;m.uvs=g.uvs;m.colors=g.colors;m.indices=g.indices;m.has_skin=src.skin_instance>=0;out->is_skin=m.has_skin;
                for(int32_t p:src.properties){
                    if(p<0||p>=static_cast<int32_t>(document_->blocks().size()))continue;
                    const auto& pt=document_->blocks()[p].type;
                    if(pt=="NiMaterialProperty"){
                        int32_t mi=material_by_block_[p];
                        if(mi>=0){const auto& sm=materials_[mi];NIFMaterial nm;nm.name=sm.name;std::copy(sm.ambient,sm.ambient+3,nm.ambient);std::copy(sm.diffuse,sm.diffuse+3,nm.diffuse);std::copy(sm.specular,sm.specular+3,nm.specular);std::copy(sm.emissive,sm.emissive+3,nm.emissive);nm.alpha=sm.alpha;nm.specular_power=sm.glossiness;m.materials.push_back(nm);}
                    } else if(pt=="NiTexturingProperty"||pt=="NiMultiTextureProperty"){
                        auto it=base_texture_by_property_.find(static_cast<uint32_t>(p));
                        if(it!=base_texture_by_property_.end() && it->second>=0 && it->second<static_cast<int32_t>(texture_by_block_.size())){
                            int32_t ti=texture_by_block_[it->second];
                            if(ti>=0 && ti<static_cast<int32_t>(textures_.size()) && !textures_[ti].path.empty()){
                                const std::string& tex=textures_[ti].path;
                                m.texture_paths.push_back(tex);
                                if(m.materials.empty())m.materials.emplace_back();
                                m.materials[0].base_texture=tex;
                                info.texture_lookup[tex]=tex;
                            }
                        }
                    }
                }
                if(src.skin_instance>=0 && src.skin_instance<static_cast<int32_t>(skin_by_block_.size())){
                    const int32_t si=skin_by_block_[src.skin_instance];
                    if(si>=0 && si<static_cast<int32_t>(skins_.size())){
                        const Skin& inst=skins_[si];
                        const int32_t sd_block=inst.data;
                        if(sd_block>=0 && sd_block<static_cast<int32_t>(skin_by_block_.size())){
                            const int32_t sd=skin_by_block_[sd_block];
                            if(sd>=0 && sd<static_cast<int32_t>(skins_.size())){
                                const Skin& sk=skins_[sd];
                                const size_t vertex_count=m.vertices.size()/3, max_influences=4;
                                m.bone_weights.assign(vertex_count*max_influences,0.0f);
                                m.bone_indices.assign(vertex_count*max_influences,0);
                                for(size_t bi=0;bi<sk.bone_data.size() && bi<inst.bones.size();++bi){
                                    const auto& bd=sk.bone_data[bi];
                                    for(size_t wi=0;wi<bd.vertex_indices.size();++wi){
                                        size_t vi=bd.vertex_indices[wi];if(vi>=vertex_count)continue;
                                        for(size_t slot=0;slot<max_influences;++slot)if(m.bone_weights[vi*max_influences+slot]==0.0f){m.bone_weights[vi*max_influences+slot]=bd.weights[wi];m.bone_indices[vi*max_influences+slot]=static_cast<uint32_t>(bi);break;}
                                    }
                                    const int32_t bn=inst.bones[bi];if(bn>=0&&bn<static_cast<int32_t>(nodes_.size()))m.bone_names.push_back(nodes_[bn].name);
                                }
                            }
                        }
                    }
                }
                out->meshes.push_back(std::move(m));
            }
        }
        for(int32_t c:src.children){auto child=build(c);if(child)out->children.push_back(std::move(child));}
        active.erase(idx);return out;
    };
    std::vector<int32_t> roots=document_->roots();
    if(roots.empty()){for(size_t i=0;i<nodes_.size();++i)if(!parented.count(static_cast<int32_t>(i))&&(is_node_type(document_->blocks()[i].type)||nodes_[i].geometry)){auto n=build(static_cast<int32_t>(i));if(n)info.root->children.push_back(std::move(n));}}
    else for(int32_t r:roots){auto n=build(r);if(n)info.root->children.push_back(std::move(n));}
    info.has_skin=!skins_.empty();info.has_animation=!controllers_.empty();
    info.has_collision=false;
    for (const auto& n : nodes_) {
        if (n.collision) { info.has_collision = true; break; }
    }
    return true;
}


bool Scene::to_scene(sunder::scene::Scene& out, std::string& error) const {
    out = sunder::scene::Scene{};
    bool has_morrowind_markers = false;
    for (const int32_t root : document_->roots()) {
        if (root < 0 || static_cast<size_t>(root) >= nodes_.size()) continue;
        std::vector<int32_t> pending = nodes_[static_cast<size_t>(root)].extra_data;
        std::unordered_set<int32_t> visited_extras;
        while (!pending.empty()) {
            const int32_t extra = pending.back();
            pending.pop_back();
            if (extra < 0 || static_cast<size_t>(extra) >= document_->blocks().size()
                || !visited_extras.insert(extra).second) continue;
            const auto& type = document_->blocks()[static_cast<size_t>(extra)].type;
            if (type == "NiIntegerExtraData" && static_cast<size_t>(extra) < integer_extra_data_.size()
                && (integer_extra_data_[static_cast<size_t>(extra)] & 32u) != 0)
                has_morrowind_markers = true;
            if (type == "NiStringExtraData") {
                const auto value = diagnostics_.find(static_cast<uint32_t>(extra));
                if (value != diagnostics_.end() && value->second == "MRK")
                    has_morrowind_markers = true;
            }
            if (static_cast<size_t>(extra) < next_extra_data_.size())
                pending.push_back(next_extra_data_[static_cast<size_t>(extra)]);
        }
    }
    out.nodes.reserve(nodes_.size());
    out.meshes.reserve(geometries_.size());
    out.materials.reserve(materials_.size());
    out.textures.reserve(textures_.size());

    for (const auto& m : materials_) {
        sunder::scene::Material dst;
        dst.name = m.name;
        dst.base_color[0] = m.diffuse[0]; dst.base_color[1] = m.diffuse[1];
        dst.base_color[2] = m.diffuse[2]; dst.base_color[3] = m.alpha;
        dst.emissive[0] = m.emissive[0]; dst.emissive[1] = m.emissive[1]; dst.emissive[2] = m.emissive[2];
        dst.roughness = m.glossiness > 0.0f ? std::clamp(1.0f - m.glossiness / 100.0f, 0.05f, 1.0f) : 1.0f;
        out.materials.push_back(std::move(dst));
    }
    for (const auto& t : textures_) out.textures.push_back(sunder::scene::Texture{t.path});
    for (const auto& g : geometries_) {
        sunder::scene::Mesh dst;
        dst.name = g.name;
        dst.positions = g.positions; dst.normals = g.normals; dst.uvs = g.uvs;
        dst.colors = g.colors; dst.indices = g.indices;
        out.meshes.push_back(std::move(dst));
    }
    std::vector<bool> base_geometry_used(out.meshes.size(), false);
    std::unordered_map<int32_t, int32_t> portable_skin_by_instance;
    const auto copy_transform = [](const NiTransform& source) {
        sunder::scene::Transform result;
        result.rotation[0] = source.Rotation.m11; result.rotation[1] = source.Rotation.m12;
        result.rotation[2] = source.Rotation.m13; result.rotation[3] = source.Rotation.m21;
        result.rotation[4] = source.Rotation.m22; result.rotation[5] = source.Rotation.m23;
        result.rotation[6] = source.Rotation.m31; result.rotation[7] = source.Rotation.m32;
        result.rotation[8] = source.Rotation.m33;
        result.translation[0] = source.Translation.x;
        result.translation[1] = source.Translation.y;
        result.translation[2] = source.Translation.z;
        result.scale = source.Scale;
        return result;
    };
    const auto portable_skin_for = [&](int32_t instance_block) -> int32_t {
        if (instance_block < 0 || static_cast<size_t>(instance_block) >= skin_by_block_.size()) return -1;
        const auto cached = portable_skin_by_instance.find(instance_block);
        if (cached != portable_skin_by_instance.end()) return cached->second;
        const int32_t instance_index = skin_by_block_[static_cast<size_t>(instance_block)];
        if (instance_index < 0 || static_cast<size_t>(instance_index) >= skins_.size()) return -1;
        const auto& instance = skins_[static_cast<size_t>(instance_index)];
        if (instance.data < 0 || static_cast<size_t>(instance.data) >= skin_by_block_.size()) return -1;
        const int32_t data_index = skin_by_block_[static_cast<size_t>(instance.data)];
        if (data_index < 0 || static_cast<size_t>(data_index) >= skins_.size()) return -1;
        const auto& data = skins_[static_cast<size_t>(data_index)];

        sunder::scene::Skin portable;
        portable.skeleton_root = instance.skeleton_root;
        portable.transform = copy_transform(data.transform);
        const size_t bone_count = data.bone_data.size();
        portable.bones.reserve(bone_count);
        for (size_t bone_index = 0; bone_index < bone_count; ++bone_index) {
            sunder::scene::SkinBone bone;
            const int32_t node = bone_index < instance.bones.size() ? instance.bones[bone_index] : -1;
            bone.node = node >= 0 && static_cast<size_t>(node) < nodes_.size() ? node : -1;
            bone.bind_transform = copy_transform(data.bone_data[bone_index].transform);
            portable.bones.push_back(std::move(bone));
        }
        const int32_t result = static_cast<int32_t>(out.skins.size());
        out.skins.push_back(std::move(portable));
        portable_skin_by_instance.emplace(instance_block, result);
        return result;
    };
    // NiMaterialProperty and NiTexturingProperty hang off the shape node, not
    // the geometry data. A shared data block can also be used by two shapes
    // with different textures, so the material is chosen per node.
    std::unordered_map<std::string, int32_t> material_cache;
    auto material_for_node = [&](const Node& node) -> int32_t {
        int32_t material_index = -1;
        std::string base_texture;
        auto alpha_mode = sunder::scene::AlphaMode::Opaque;
        float alpha_cutoff = 0.5f;
        for (int32_t property : node.properties) {
            if (property < 0 || static_cast<size_t>(property) >= document_->blocks().size()) continue;
            const auto& type = document_->blocks()[static_cast<size_t>(property)].type;
            if (type == "NiAlphaProperty") {
                const auto alpha = alpha_by_property_.find(static_cast<uint32_t>(property));
                if (alpha != alpha_by_property_.end()) {
                    alpha_mode = alpha->second.first;
                    alpha_cutoff = alpha->second.second;
                }
            } else if (type == "NiMaterialProperty" && static_cast<size_t>(property) < material_by_block_.size()) {
                material_index = material_by_block_[static_cast<size_t>(property)];
            } else if (type == "NiTexturingProperty" || type == "NiMultiTextureProperty") {
                auto ti_it = base_texture_by_property_.find(static_cast<uint32_t>(property));
                if (ti_it == base_texture_by_property_.end()) continue;
                const int32_t block = ti_it->second;
                if (block >= 0 && static_cast<size_t>(block) < texture_by_block_.size()) {
                    const int32_t ti = texture_by_block_[static_cast<size_t>(block)];
                    if (ti >= 0 && static_cast<size_t>(ti) < textures_.size())
                        base_texture = textures_[static_cast<size_t>(ti)].path;
                }
            }
        }
        if (material_index < 0 && base_texture.empty() && alpha_mode == sunder::scene::AlphaMode::Opaque) return -1;
        const std::string key = std::to_string(material_index) + "\n" + base_texture + "\n"
            + std::to_string(static_cast<int>(alpha_mode)) + "\n" + std::to_string(alpha_cutoff);
        const auto cached = material_cache.find(key);
        if (cached != material_cache.end()) return cached->second;
        sunder::scene::Material mat;
        if (material_index >= 0 && static_cast<size_t>(material_index) < out.materials.size())
            mat = out.materials[static_cast<size_t>(material_index)];
        if (!base_texture.empty()) mat.base_color_texture = base_texture;
        mat.alpha_mode = alpha_mode;
        mat.alpha_cutoff = alpha_cutoff;
        out.materials.push_back(std::move(mat));
        const int32_t created = static_cast<int32_t>(out.materials.size() - 1);
        material_cache.emplace(key, created);
        return created;
    };
    for (size_t i = 0; i < nodes_.size(); ++i) {
        const auto& n = nodes_[i];
        sunder::scene::Node dst;
        dst.name = n.name; std::copy(std::begin(n.translation), std::end(n.translation), std::begin(dst.translation));
        std::copy(std::begin(n.rotation), std::end(n.rotation), std::begin(dst.rotation)); dst.scale = n.scale;
        dst.children = n.children;
        dst.has_collision_object = n.collision_object >= 0;
        std::string name = n.name;
        for (char& c : name) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
        std::erase_if(name, [](char c) { return c == ' ' || c == '_' || c == '-'; });
        const bool bounding_box = name.ends_with("boundingbox") || name.starts_with("boundingbox")
            || name.starts_with("bbox");
        dst.collision = n.collision || bounding_box || name.starts_with("collision")
            || name.starts_with("rootcollision") || name.starts_with("collbox");
        dst.hidden = (n.flags & 1u) != 0
            || (has_morrowind_markers && name.starts_with("trieditormarker"));
        if (n.geometry_data >= 0 && static_cast<size_t>(n.geometry_data) < geometry_by_block_.size()) {
            const int32_t gi = geometry_by_block_[static_cast<size_t>(n.geometry_data)];
            if (gi >= 0) {
                int32_t mesh_index = gi;
                const int32_t mat = material_for_node(n);
                const int32_t portable_skin = portable_skin_for(n.skin_instance);
                auto& original = out.meshes[static_cast<size_t>(mesh_index)];
                const bool appearance_conflict =
                    (original.material != mat && (original.material >= 0 || mat >= 0))
                    || original.skin != portable_skin;
                if (base_geometry_used[static_cast<size_t>(gi)] && appearance_conflict) {
                    out.meshes.push_back(original);
                    mesh_index = static_cast<int32_t>(out.meshes.size() - 1);
                } else {
                    base_geometry_used[static_cast<size_t>(gi)] = true;
                }
                auto& mesh = out.meshes[static_cast<size_t>(mesh_index)];
                if (mat >= 0) mesh.material = mat;
                mesh.skin = portable_skin;
                if (portable_skin >= 0) {
                    const int32_t instance_index = skin_by_block_[static_cast<size_t>(n.skin_instance)];
                    const auto& instance = skins_[static_cast<size_t>(instance_index)];
                    const int32_t data_index = skin_by_block_[static_cast<size_t>(instance.data)];
                    const auto& data = skins_[static_cast<size_t>(data_index)];
                    const size_t vertex_count = mesh.positions.size() / 3;
                    mesh.skin_weights.clear();
                    mesh.skin_weights.resize(vertex_count);
                    const size_t bone_count = std::min(out.skins[static_cast<size_t>(portable_skin)].bones.size(),
                                                       data.bone_data.size());
                    for (size_t bone_index = 0; bone_index < bone_count; ++bone_index) {
                        const auto& source_bone = data.bone_data[bone_index];
                        const size_t influence_count = std::min(source_bone.vertex_indices.size(),
                                                                source_bone.weights.size());
                        for (size_t influence = 0; influence < influence_count; ++influence) {
                            const size_t vertex = source_bone.vertex_indices[influence];
                            const float weight = source_bone.weights[influence];
                            if (vertex >= vertex_count || !std::isfinite(weight) || weight <= 0.0f) continue;
                            mesh.skin_weights[vertex].push_back({static_cast<uint32_t>(bone_index), weight});
                        }
                    }
                }
                dst.meshes.push_back(mesh_index);
            }
        }
        if (bounding_box && n.box_bounds.size() == 15 && dst.meshes.empty()) {
            const auto& box = n.box_bounds;
            if (std::all_of(box.begin(), box.end(), [](float v) { return std::isfinite(v); })
                && box[12] > 0.0f && box[13] > 0.0f && box[14] > 0.0f) {
                sunder::scene::Mesh bounds;
                for (int corner = 0; corner < 8; ++corner) {
                    for (int component = 0; component < 3; ++component) {
                        float position = box[component];
                        for (int axis = 0; axis < 3; ++axis) {
                            const float sign = (corner & (1 << axis)) ? 1.0f : -1.0f;
                            position += box[3 + axis * 3 + component] * box[12 + axis] * sign;
                        }
                        bounds.positions.push_back(position);
                    }
                }
                bounds.indices = {0, 1, 3, 0, 3, 2, 4, 6, 7, 4, 7, 5,
                                  0, 4, 5, 0, 5, 1, 2, 3, 7, 2, 7, 6,
                                  0, 2, 6, 0, 6, 4, 1, 5, 7, 1, 7, 3};
                dst.meshes.push_back(static_cast<int32_t>(out.meshes.size()));
                out.meshes.push_back(std::move(bounds));
            }
        }
        out.nodes.push_back(std::move(dst));
    }
    if (!document_) { error = "NIF scene has no document"; return false; }
    if (!document_->roots().empty()) out.root = document_->roots().front();
    if (out.root < 0 && !out.nodes.empty()) out.root = 0;
    return true;
}

} // namespace sunder::nif
