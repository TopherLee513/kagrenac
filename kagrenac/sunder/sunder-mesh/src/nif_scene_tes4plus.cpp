/**
 * @file sunder/src/nif_scene_tes4plus.cpp
 * @brief TES4+ Bethesda/Gamebryo block decoding.
 */
#include "sunder/nif_scene.hpp"
#include "sunder/nif_schema.hpp"
#include "nif_scene_internal.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <unordered_set>

namespace sunder::nif {

bool Scene::parse_bethesda_block(uint32_t index, const std::string& type, Reader& r, std::string& error) {
    if (type == "NiAlphaProperty") return parse_alpha_property(index, r, error);
    const bool old=false;
    if (type == "NiIntegerExtraData") {
        // TES4-family NiExtraData stores its object name before the payload;
        // unlike TES3 it has no linked-list reference or byte-count prefix.
        std::string name;
        uint32_t value = 0;
        if (!document_->read_string(r, name, error)) return false;
        if (!r.u32(value)) {
            error = r.error().empty() ? "invalid NiIntegerExtraData" : r.error();
            return false;
        }
        diagnostics_[index] = std::move(name);
        integer_extra_data_[index] = value;
        return true;
    }
    if (type == "NiControllerSequence" && document_->version() >= 0x14020007u) {
        const uint32_t version = document_->version();
        const uint32_t bs_stream = document_->user_version_2();
        const uint32_t v10_1_0_103 = 0x0A010067u;
        const uint32_t v10_1_0_104 = 0x0A010068u;
        const uint32_t v10_1_0_106 = 0x0A01006Au;
        const uint32_t v10_1_0_110 = 0x0A01006Eu;
        const uint32_t v10_1_0_113 = 0x0A010071u;
        const uint32_t v10_4_0_1 = 0x0A040001u;
        std::string sequence_name;
        if (!document_->read_string(r, sequence_name, error)) return false;

        if (version <= v10_1_0_103) {
            std::string accum_root;
            int32_t text_keys = -1;
            if (!document_->read_string(r, accum_root, error) || !read_ref(r, text_keys)) {
                if (error.empty()) error = r.error();
                return false;
            }
        }

        // NiSequence is the base class and serializes its block array before
        // NiControllerSequence's timing/manager fields.
        uint32_t controlled_blocks = 0;
        if (!r.u32(controlled_blocks) || controlled_blocks > MAX_ARRAY) {
            error = r.error().empty() ? "invalid controlled block count" : r.error();
            return false;
        }
        uint32_t array_grow_by = 1;
        if (version >= v10_1_0_106 && !r.u32(array_grow_by)) { error = r.error(); return false; }

        for (uint32_t block = 0; block < controlled_blocks; ++block) {
            if (version <= v10_1_0_103) {
                std::string target_name;
                if (!document_->read_string(r, target_name, error)) return false;
            }
            if (version >= v10_1_0_106) {
                int32_t interpolator = -1;
                if (!read_ref(r, interpolator)) { error = r.error(); return false; }
            }
            if (version <= 0x14050000u) {
                int32_t controller = -1;
                if (!read_ref(r, controller)) { error = r.error(); return false; }
            }
            if (version >= v10_1_0_104 && version <= v10_1_0_110) {
                int32_t blend_interpolator = -1;
                uint16_t blend_index = 0;
                if (!read_ref(r, blend_interpolator) || !r.u16(blend_index)) {
                    error = r.error(); return false;
                }
            }
            if (version >= v10_1_0_106 && bs_stream != 0) {
                uint8_t priority = 0;
                if (!r.u8(priority)) { error = r.error(); return false; }
            }
            if (version >= v10_1_0_104 && version <= v10_1_0_113) {
                for (int name = 0; name < 5; ++name) {
                    std::string field;
                    if (!document_->read_string(r, field, error)) return false;
                }
            } else if (version >= 0x0A020000u && version <= 0x14010000u) {
                int32_t string_palette = -1;
                if (!read_ref(r, string_palette) || !r.skip(5u * sizeof(uint32_t))) {
                    error = r.error(); return false;
                }
            } else if (version >= 0x14010001u) {
                for (int name = 0; name < 5; ++name) {
                    std::string field;
                    if (!document_->read_string(r, field, error)) return false;
                }
            }
        }

        if (version > v10_1_0_103) {
            float weight = 1.0f, frequency = 1.0f, phase = 0.0f, start = 0.0f, stop = 0.0f;
            int32_t text_keys = -1, manager = -1;
            uint32_t cycle_type = 0;
            if (!r.f32(weight) || !read_ref(r, text_keys) || !r.u32(cycle_type) ||
                !r.f32(frequency) || (version <= v10_4_0_1 && !r.f32(phase)) ||
                !r.f32(start) || !r.f32(stop)) {
                error = r.error(); return false;
            }
            if (version == v10_1_0_106) {
                bool play_backwards = false;
                if (!r.boolean(play_backwards, false)) { error = r.error(); return false; }
            }
            if (!read_ref(r, manager)) { error = r.error(); return false; }
            std::string accum_root;
            if (!document_->read_string(r, accum_root, error)) return false;

            if (version >= 0x14020007u) {
                if (bs_stream >= 24 && bs_stream <= 28) {
                    int32_t anim_notes = -1;
                    if (!read_ref(r, anim_notes)) { error = r.error(); return false; }
                }
                if (bs_stream > 28) {
                    uint16_t note_arrays = 0;
                    if (!r.u16(note_arrays)) {
                        error = r.error().empty() ? "invalid animation note array count" : r.error();
                        return false;
                    }
                    for (uint16_t note = 0; note < note_arrays; ++note) {
                        int32_t anim_notes = -1;
                        if (!read_ref(r, anim_notes)) { error = r.error(); return false; }
                    }
                }
            }
        }
        diagnostics_[index] = "controller sequence parsed";
        return true;
    }
    if (type == "NiFloatExtraDataController" && document_->version() >= 0x14020007u) {
        // NiFloatExtraDataController inherits NiSingleInterpController and
        // NiTimeController. Consume the common timing/target fields and the
        // versioned interpolator/name fields so the block table stays aligned.
        const uint32_t version = document_->version();
        int32_t next_controller = -1;
        uint16_t flags = 0;
        float frequency = 1.0f, phase = 0.0f, start = 0.0f, stop = 0.0f;
        int32_t target = -1;
        if (!read_ref(r, next_controller) || !r.u16(flags) || !r.f32(frequency) ||
            !r.f32(phase) || !r.f32(start) || !r.f32(stop) || !read_ref(r, target)) {
            error = r.error(); return false;
        }
        if (version >= 0x0A010068u && version <= 0x0A01006Cu) {
            bool manager_controlled = false;
            if (!r.boolean(manager_controlled, false)) { error = r.error(); return false; }
        }
        if (version >= 0x0A010068u) {
            int32_t interpolator = -1;
            if (!read_ref(r, interpolator)) { error = r.error(); return false; }
        }
        if (version >= 0x0A020000u) {
            std::string extra_data_name;
            if (!document_->read_string(r, extra_data_name, error)) return false;
            diagnostics_[index] = std::move(extra_data_name);
        }
        if (version <= 0x0A010000u) {
            uint8_t extra_bytes = 0;
            if (!r.u8(extra_bytes) || !r.skip(7u) || !r.skip(extra_bytes)) {
                error = r.error(); return false;
            }
        }
        if (version <= 0x0A010067u) {
            int32_t data = -1;
            if (!read_ref(r, data)) { error = r.error(); return false; }
        }
        return true;
    }
    if (document_->version() == 0x14000004u &&
        (type == "NiPSysPlanarCollider" || type == "NiPSysSphericalCollider")) {
        // Oblivion 20.0.0.4 particle colliders omit the later
        // NiPSysCollider::Collider Object reference. Keeping that reference
        // here consumes the first four bytes of the following un-sized block,
        // which can desynchronize the rest of a particle-heavy NIF.
        float bounce = 0.0f;
        bool spawn_on_collide = false;
        bool die_on_collide = false;
        int32_t spawn_modifier = -1;
        int32_t parent = -1;
        int32_t next_collider = -1;
        if (!r.f32(bounce) || !r.boolean(spawn_on_collide, false) ||
            !r.boolean(die_on_collide, false) || !read_ref(r, spawn_modifier) ||
            !read_ref(r, parent) || !read_ref(r, next_collider)) {
            error = r.error().empty() ? "invalid Oblivion particle collider base" : r.error();
            return false;
        }
        if (type == "NiPSysPlanarCollider") {
            float width = 0.0f, height = 0.0f;
            Vector3 x_axis{}, y_axis{};
            if (!r.f32(width) || !r.f32(height) || !r.vec3(x_axis) || !r.vec3(y_axis)) {
                error = r.error().empty() ? "invalid Oblivion planar particle collider" : r.error();
                return false;
            }
        } else {
            float radius = 0.0f;
            if (!r.f32(radius)) {
                error = r.error().empty() ? "invalid Oblivion spherical particle collider" : r.error();
                return false;
            }
        }
        return true;
    }
    if(is_node_type(type)) return parse_node(index,type,r,error,old);
    if(is_geometry_type(type)) return parse_geometry(index,type,r,error,old);
    if(is_geometry_data_type(type)) return parse_geometry_data(index,type,r,error,old);
    if(is_material_type(type)) return parse_material(index,r,error);
    if(is_texturing_type(type)) return parse_texturing(index,r,error,old);
    if(is_texture_type(type)) return parse_source_texture(index,r,error,old);
    if(type=="NiSkinData") return parse_skin_data(index,r,error,old);
    if(type=="NiSkinInstance") return parse_skin_instance(index,r,error,old);
    if(type=="NiSkinPartition") {
        // Oblivion's partition format is well-defined but is only needed for hardware skinning;
        // consume it completely so later blocks remain aligned.
        uint32_t partitions=0;if(!r.u32(partitions)||partitions>4096){error="invalid skin partition count";return false;}
        const uint32_t version = document_->version();
        for (uint32_t p = 0; p < partitions; ++p) {
            uint16_t nv = 0, nt = 0, nb = 0, ns = 0, nw = 0;
            if (!r.u16(nv) || !r.u16(nt) || !r.u16(nb) || !r.u16(ns) || !r.u16(nw)) {
                error = r.error(); return false;
            }
            if (!r.skip(static_cast<size_t>(nb) * sizeof(uint16_t))) { error = r.error(); return false; }

            // The 10.1+ partition structure adds presence flags for the vertex
            // map and weights. Older 10.0.1.2 streams store those arrays
            // unconditionally; their Has Faces flag is also absent.
            const bool has_presence_flags = version >= 0x0A010000u;
            bool has_map = true;
            if (has_presence_flags && !r.boolean(has_map, false)) { error = r.error(); return false; }
            if (has_map && !r.skip(static_cast<size_t>(nv) * sizeof(uint16_t))) { error = r.error(); return false; }

            bool has_weights = true;
            if (has_presence_flags && !r.boolean(has_weights, false)) { error = r.error(); return false; }
            if (has_weights && !r.skip(static_cast<size_t>(nv) * nw * sizeof(float))) {
                error = r.error(); return false;
            }

            std::vector<uint16_t> strip_lengths(ns);
            for (auto& length : strip_lengths) {
                if (!r.u16(length)) { error = r.error(); return false; }
            }

            bool has_faces = true;
            if (has_presence_flags && !r.boolean(has_faces, false)) { error = r.error(); return false; }
            if (has_faces) {
                if (ns == 0) {
                    if (!r.skip(static_cast<size_t>(nt) * 3u * sizeof(uint16_t))) {
                        error = r.error(); return false;
                    }
                } else {
                    for (const uint16_t length : strip_lengths) {
                        if (!r.skip(static_cast<size_t>(length) * sizeof(uint16_t))) {
                            error = r.error(); return false;
                        }
                    }
                }
            }

            bool has_indices = false;
            if (!r.boolean(has_indices, false)) { error = r.error(); return false; }
            if (has_indices && !r.skip(static_cast<size_t>(nv) * nw)) { error = r.error(); return false; }
        }
        return true;
    }
    if (type == "NiKeyframeData" || type == "NiTransformData") {
        std::string schema_error;
        if (nif::NifSchema::instance().skip_block(r, type, document_->version(), schema_error,
                                                   document_->user_version(), document_->user_version_2()))
            return true;
        error = schema_error;
        return false;
    }
    if (is_controller_type(type)) {
        // These Bethesda-era controller bodies share the compact
        // NiTimeController + data-ref layout decoded above. ControllerManager,
        // ControllerSequence, MultiTargetTransformController, and the many
        // other controller subclasses append different fields. Treating every
        // name containing "Controller" as that layout silently left bytes in
        // the stream and shifted every following un-sized block.
        if (type == "NiKeyframeController" || type == "NiTransformController" ||
            type == "NiFlipController")
            return parse_controller(index, type, r, error, false);
        std::string schema_error;
        if (nif::NifSchema::instance().skip_block(r, type, document_->version(), schema_error,
                                                   document_->user_version(), document_->user_version_2()))
            return true;
        error = schema_error;
        return false;
    }
    if(type=="NiCamera"){Node tmp; if(!parse_object_net(r,&tmp,error))return false; const bool oldcam=document_->version()<V_10_0_1_0; if(!read_av_transform_and_properties(r,tmp,document_->version(),document_->user_version_2(),oldcam,error))return false; if(!oldcam){uint16_t flags=0;bool ortho=false;if(!r.u16(flags)||!r.skip(6*4)||!r.boolean(ortho,false)||!r.skip(5*4))return false;}else{if(!r.skip(6*4+5*4))return false;} int32_t scene=-1;if(!read_ref(r,scene))return false;uint32_t n=0;if(!r.u32(n))return false;if(!oldcam&&!r.u32(n))return false;return true;}
    if(type=="NiBoolData"){return skip_key_group(r,1);}
    if(type=="NiFloatData"){return skip_key_group(r,4);}
    if(type=="NiPosData"){return skip_key_group(r,12);}
    if(type=="NiColorData"){return skip_key_group(r,16);}
    if(type=="NiUVData"){for(int i=0;i<4;++i)if(!skip_key_group(r,4))return false;return true;}
    if(type=="NiRotData"){uint32_t n=0;if(!r.u32(n))return false;if(n){uint32_t t=0;if(!r.u32(t))return false;if(t!=4){for(uint32_t i=0;i<n;++i){if(!r.skip(20))return false;if(t==3&&!r.skip(12))return false;}}else{if(!skip_key_group(r,4)||!skip_key_group(r,4)||!skip_key_group(r,4))return false;}}return true;}
    if(type=="NiStringExtraData"){
        // Gamebryo 20.x inherits the named NiExtraData header; the legacy
        // Next Extra Data reference exists only through NIF 4.2.2.0.
        std::string name, value;
        if (!document_->read_string(r,name,error) || !document_->read_string(r,value,error)) return false;
        return true;
    }
    if(type=="NiTextKeyExtraData"){
        // NiExtraData carries a name from 10.0.1.0. The Next Extra Data link
        // exists only through 4.2.2.0, which the Morrowind parser still reads.
        std::string name; uint32_t count=0;
        if(!document_->read_string(r,name,error)||!r.u32(count)||count>MAX_ARRAY){
            error=r.error().empty()?"invalid NiTextKeyExtraData":r.error(); return false;
        }
        for(uint32_t i=0;i<count;++i){float t=0;std::string s;if(!r.f32(t)||!document_->read_string(r,s,error)){if(error.empty())error=r.error();return false;}}
        return true;
    }
    if(type.rfind("Ni",0)==0 && type.find("Property")!=std::string::npos) return skip_property(type,r,error,false);
    // Schema decoding safely advances unsupported blocks even in Oblivion's
    // un-sized block streams. When no schema path is available, a block-size
    // table still provides a safe opaque-preservation boundary.
    std::string schema_error;
    if (NifSchema::instance().skip_block(r, type, document_->version(), schema_error,
                                         document_->user_version(), document_->user_version_2())) {
        diagnostics_[index] = "schema-skipped unsupported block";
        return true;
    }
    if(document_->has_block_sizes()) { diagnostics_[index]="preserved unsupported block"; return true; }
    error="unsupported TES4+ Gamebryo block type "+type+" (no block-size table available)";return false;
}


} // namespace sunder::nif
