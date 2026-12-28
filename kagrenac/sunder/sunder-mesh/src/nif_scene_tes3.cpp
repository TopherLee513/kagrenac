/**
 * @file sunder/src/nif_scene_tes3.cpp
 * @brief TES3 NetImmerse block decoding.
 */
#include "sunder/nif_scene.hpp"
#include "sunder/nif_schema.hpp"
#include "nif_scene_internal.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <unordered_set>

namespace sunder::nif {

bool Scene::parse_morrowind_block(uint32_t index, const std::string& type, Reader& r, std::string& error) {
    if (type == "NiAlphaProperty") return parse_alpha_property(index, r, error);
    if(is_node_type(type)) return parse_node(index,type,r,error,true);
    if(is_geometry_type(type)) return parse_geometry(index,type,r,error,true);
    if(is_geometry_data_type(type)) return parse_geometry_data(index,type,r,error,true);
    if(is_material_type(type)) return parse_material(index,r,error);
    if(is_texturing_type(type)) return parse_texturing(index,r,error,true);
    if(is_texture_type(type)) return parse_source_texture(index,r,error,true);
    if(type=="NiSkinData") return parse_skin_data(index,r,error,true);
    if(type=="NiSkinInstance") return parse_skin_instance(index,r,error,true);
    if(is_controller_type(type)) {
        if(type=="NiKeyframeData"||type=="NiTransformData"){ std::string serr; if(nif::NifSchema::instance().skip_block(r,type,document_->version(),serr,document_->user_version(),document_->user_version_2())) return true; error=serr; return false; }
        return parse_controller(index,type,r,error,true);
    }
    if(type=="NiStringExtraData"){
        // TES3 NiExtraData: Next + NumBytes, then StringData; pad remainder of NumBytes.
        int32_t next=-1; uint32_t num_bytes=0;
        if(!read_ref(r,next)||!r.u32(num_bytes)){error=r.error();return false;}
        next_extra_data_[index] = next;
        const size_t payload_start = r.tell();
        if(!r.sized_string(diagnostics_[index])){error=r.error();return false;}
        if(num_bytes > 0){
            const size_t consumed = r.tell() - payload_start;
            if(consumed < num_bytes && !r.skip(num_bytes - consumed)){error=r.error();return false;}
        }
        return true;
    }
    if(type=="NiTextKeyExtraData"){
        // TES3 NiExtraData: Next + NumBytes, then NumTextKeys + (time,string)*; pad to NumBytes.
        int32_t next=-1; uint32_t num_bytes=0, count=0;
        if(!read_ref(r,next)||!r.u32(num_bytes)){
            error=r.error().empty()?"invalid NiTextKeyExtraData":r.error(); return false;
        }
        const size_t payload_start = r.tell();
        if(!r.u32(count)||count>MAX_ARRAY){
            error=r.error().empty()?"invalid NiTextKeyExtraData count":r.error(); return false;
        }
        for(uint32_t i=0;i<count;++i){
            float tt=0; std::string s;
            if(!r.f32(tt)||!r.sized_string(s)){error=r.error();return false;}
        }
        if(num_bytes > 0){
            const size_t consumed = r.tell() - payload_start;
            if(consumed < num_bytes && !r.skip(num_bytes - consumed)){error=r.error();return false;}
        }
        return true;
    }
    if(type=="NiFloatExtraData"){
        int32_t next=-1; float v=0;
        if(!read_ref(r,next)||!r.f32(v)){error=r.error();return false;}
        return true;
    }
    if(type=="NiIntegerExtraData"){
        int32_t next=-1; uint32_t v=0;
        if(!read_ref(r,next)||!r.u32(v)){error=r.error();return false;}
        next_extra_data_[index] = next;
        integer_extra_data_[index] = v;
        return true;
    }
    if(type=="NiBinaryExtraData"){
        int32_t next=-1; uint32_t n=0;
        if(!read_ref(r,next)||!r.u32(n)||n>MAX_ARRAY){error=r.error();return false;}
        if(!r.skip(n)){error=r.error();return false;}
        return true;
    }
    if(type=="NiMorphData"){
        // OpenMW NiMorphData / KeyMapT(morph=true) for TES3 (≤10.1.0.0):
        //   NumMorphs, NumVerts, RelativeTargets (u8)
        //   for each morph:
        //     NumKeys (u32), Interpolation (u32)  — interp always present for morph,
        //                                           even when NumKeys==0
        //     keys: Linear/Constant → (time,value) f32×2
        //           Quadratic      → (time,value,intan,outtan) f32×4
        //           TCB            → (time,value,tension,continuity,bias) …
        //     Vertices: Vector3[NumVerts] ALWAYS (target deltas), independent of keys
        uint32_t num_morphs=0, num_verts=0;
        if(!r.u32(num_morphs)||num_morphs>4096||!r.u32(num_verts)||num_verts>MAX_ARRAY){
            error="invalid NiMorphData header"; return false;
        }
        uint8_t relative=0;
        if(!r.u8(relative)){error=r.error();return false;}
        for(uint32_t mi=0; mi<num_morphs; ++mi){
            uint32_t nkeys=0, interp=0;
            if(!r.u32(nkeys)||nkeys>256){error="invalid NiMorphData key count"; return false;}
            // morph=true → always read interpolation type (OpenMW KeyMapT)
            if(!r.u32(interp)){error=r.error();return false;}
            for(uint32_t k=0;k<nkeys;++k){
                // time + value (float key), plus tangents for quadratic
                if(!r.skip(8)){error=r.error();return false;} // time, value
                if(interp==2){ // Quadratic
                    if(!r.skip(8)){error=r.error();return false;} // intan, outtan
                } else if(interp==3){ // TCB
                    if(!r.skip(12)){error=r.error();return false;} // tension, continuity, bias
                }
            }
            // Always a full vertex-delta array after the key group
            if(!r.skip(static_cast<size_t>(num_verts)*12u)){error=r.error();return false;}
        }
        (void)relative;
        diagnostics_[index]="NiMorphData consumed";
        return true;
    }
    if(type=="NiUVData"){
        for(int i=0;i<4;++i) if(!skip_key_group(r,4)){error=r.error();return false;}
        return true;
    }
    if(type=="NiFloatData"){ return skip_key_group(r,4); }
    if(type=="NiPosData"){ return skip_key_group(r,12); }
    if(type=="NiColorData"){ return skip_key_group(r,16); }
    if(type=="NiBoolData"){ return skip_key_group(r,1); }
    if(type=="NiVisData"){
        // OpenMW: count + (time float + visibility uint8)*count  — NOT bool32
        uint32_t n=0; if(!r.u32(n)||n>MAX_ARRAY){error=r.error();return false;}
        for(uint32_t i=0;i<n;++i){
            float t=0; uint8_t vis=0;
            if(!r.f32(t)||!r.u8(vis)){error=r.error();return false;}
        }
        return true;
    }
    if(type.rfind("Ni",0)==0 && (type.find("Property")!=std::string::npos || type=="NiShadeProperty")) return skip_property(type,r,error,true);

    // ── TES3 particle modifiers (OpenMW components/nif/particle.cpp) ──
    // Base NiParticleModifier: Next ref + Controller ref (≥3.3.0.13).
    auto read_particle_modifier_base = [&]() -> bool {
        int32_t next=-1, ctrl=-1;
        if(!read_ref(r,next)||!read_ref(r,ctrl)){error=r.error();return false;}
        return true;
    };
    if(type=="NiParticleGrowFade"){
        if(!read_particle_modifier_base()) return false;
        float grow=0,fade=0; if(!r.f32(grow)||!r.f32(fade)){error=r.error();return false;}
        return true;
    }
    if(type=="NiParticleColorModifier"){
        if(!read_particle_modifier_base()) return false;
        int32_t data=-1; if(!read_ref(r,data)){error=r.error();return false;}
        return true;
    }
    if(type=="NiGravity"){
        if(!read_particle_modifier_base()) return false;
        float decay=0,force=0; uint32_t ftype=0;
        float pos[3]={}, dir[3]={};
        if(!r.f32(decay)||!r.f32(force)||!r.u32(ftype)||
           !r.f32(pos[0])||!r.f32(pos[1])||!r.f32(pos[2])||
           !r.f32(dir[0])||!r.f32(dir[1])||!r.f32(dir[2])){error=r.error();return false;}
        return true;
    }
    if(type=="NiParticleBomb"){
        if(!read_particle_modifier_base()) return false;
        float range=0,dur=0,strength=0,start_t=0; uint32_t decay_t=0,sym=0;
        float pos[3]={}, dir[3]={};
        if(!r.f32(range)||!r.f32(dur)||!r.f32(strength)||!r.f32(start_t)||
           !r.u32(decay_t)||!r.u32(sym)||
           !r.f32(pos[0])||!r.f32(pos[1])||!r.f32(pos[2])||
           !r.f32(dir[0])||!r.f32(dir[1])||!r.f32(dir[2])){error=r.error();return false;}
        return true;
    }
    if(type=="NiParticleRotation"){
        if(!read_particle_modifier_base()) return false;
        uint8_t random_axis=0; float axis[3]={}, speed=0;
        if(!r.u8(random_axis)||!r.f32(axis[0])||!r.f32(axis[1])||!r.f32(axis[2])||!r.f32(speed)){
            error=r.error();return false;
        }
        return true;
    }
    if(type=="NiSphericalCollider"){
        if(!read_particle_modifier_base()) return false;
        // TES3 (<4.2.0.2): bounce only; no spawn/die-on-collision bools
        float bounce=0, radius=0, center[3]={};
        if(!r.f32(bounce)||!r.f32(radius)||
           !r.f32(center[0])||!r.f32(center[1])||!r.f32(center[2])){error=r.error();return false;}
        return true;
    }
    if(type=="NiPlanarCollider"){
        if(!read_particle_modifier_base()) return false;
        float bounce=0; float extents[2]={}, pos[3]={}, xv[3]={}, yv[3]={}, nrm[3]={}, dist=0;
        if(!r.f32(bounce)||!r.f32(extents[0])||!r.f32(extents[1])||
           !r.f32(pos[0])||!r.f32(pos[1])||!r.f32(pos[2])||
           !r.f32(xv[0])||!r.f32(xv[1])||!r.f32(xv[2])||
           !r.f32(yv[0])||!r.f32(yv[1])||!r.f32(yv[2])||
           !r.f32(nrm[0])||!r.f32(nrm[1])||!r.f32(nrm[2])||!r.f32(dist)){error=r.error();return false;}
        return true;
    }

    // ── TES3 lights / dynamic effects (NiAVObject + effect payload) ──
    if(type=="NiPointLight"||type=="NiDirectionalLight"||type=="NiAmbientLight"||
       type=="NiSpotLight"||type=="NiTextureEffect"){
        Node tmp;
        if(!parse_object_net(r,&tmp,error)) return false;
        if(!read_av_transform_and_properties(r,tmp,document_->version(),document_->user_version_2(),/*old=*/true,error)) return false;
        // NiDynamicEffect: list of affected nodes
        uint32_t naffected=0;
        if(!r.u32(naffected)||naffected>MAX_ARRAY){error=r.error().empty()?"bad dynamic effect list":r.error();return false;}
        std::vector<int32_t> affected;
        affected.reserve(naffected);
        for(uint32_t i=0;i<naffected;++i){int32_t a=-1;if(!read_ref(r,a)){error=r.error();return false;} affected.push_back(a);}
        if(type=="NiTextureEffect"){
            if(!r.skip(9*4 + 3*4)){error=r.error();return false;} // matrix33 + vec3
            uint32_t filter=0, clamp=0, ttype=0, coord=0;
            int32_t src=-1; uint8_t clip_en=0;
            if(!r.u32(filter)||!r.u32(clamp)||!r.u32(ttype)||!r.u32(coord)||
               !read_ref(r,src)||!r.u8(clip_en)||!r.skip(16)){
                error=r.error().empty()?"invalid NiTextureEffect":r.error(); return false;
            }
            if(!r.skip(4)){error=r.error();return false;} // PS2
            if(!r.skip(2)){error=r.error();return false;} // unknown short ≤4.1.0.12
            return true;
        }
        // NiLight: dimmer + ambient/diffuse/specular Color3
        Light L;
        L.type = type;
        L.block_index = static_cast<int32_t>(index);
        L.name = tmp.name;
        for(int i=0;i<3;++i) L.translation[i]=tmp.translation[i];
        for(int i=0;i<4;++i) L.rotation[i]=tmp.rotation[i];
        L.scale = tmp.scale;
        L.affected_nodes = std::move(affected);
        if(!r.f32(L.dimmer)||
           !r.f32(L.ambient[0])||!r.f32(L.ambient[1])||!r.f32(L.ambient[2])||
           !r.f32(L.diffuse[0])||!r.f32(L.diffuse[1])||!r.f32(L.diffuse[2])||
           !r.f32(L.specular[0])||!r.f32(L.specular[1])||!r.f32(L.specular[2])){error=r.error();return false;}
        if(type=="NiPointLight"){
            if(!r.f32(L.constant)||!r.f32(L.linear)||!r.f32(L.quadratic)){error=r.error();return false;}
        }
        if(type=="NiSpotLight"){
            if(!r.f32(L.constant)||!r.f32(L.linear)||!r.f32(L.quadratic)||
               !r.f32(L.cutoff)||!r.f32(L.exponent)){error=r.error();return false;}
        }
        lights_.push_back(std::move(L));
        return true;
    }

    // First-person skeletons (base_anim*.1st.nif) embed NiCamera.
    if(type=="NiCamera"){
        Node tmp;
        if(!parse_object_net(r,&tmp,error)) return false;
        if(!read_av_transform_and_properties(r,tmp,document_->version(),document_->user_version_2(),/*old=*/true,error)) return false;
        // TES3 NiCamera after AVObject: frustum L/R/T/B/N/F (6 floats) + viewport L/R/T/B + LOD (5 floats)
        Camera cam;
        cam.block_index = static_cast<int32_t>(index);
        cam.name = tmp.name;
        for(int i=0;i<3;++i) cam.translation[i]=tmp.translation[i];
        for(int i=0;i<4;++i) cam.rotation[i]=tmp.rotation[i];
        cam.scale = tmp.scale;
        if(!r.f32(cam.frustum_left)||!r.f32(cam.frustum_right)||
           !r.f32(cam.frustum_top)||!r.f32(cam.frustum_bottom)||
           !r.f32(cam.frustum_near)||!r.f32(cam.frustum_far)){error=r.error();return false;}
        // viewport + LOD adjust (5 floats on TES3)
        if(!r.skip(5*4)){error=r.error();return false;}
        int32_t scene=-1;
        if(!read_ref(r,scene)){error=r.error();return false;}
        cam.scene_ref = scene;
        uint32_t nscreen=0;
        if(!r.u32(nscreen)||nscreen>MAX_ARRAY){error=r.error();return false;}
        for(uint32_t i=0;i<nscreen;++i){int32_t s=-1; if(!read_ref(r,s)){error=r.error();return false;}}
        if(cam.frustum_right > cam.frustum_left && cam.frustum_top > cam.frustum_bottom)
            cam.aspect = (cam.frustum_right - cam.frustum_left) / (cam.frustum_top - cam.frustum_bottom);
        cameras_.push_back(std::move(cam));
        return true;
    }

    if(type=="NiVertWeightsExtraData"){
        int32_t next=-1; uint32_t nbytes=0; uint16_t n=0;
        if(!read_ref(r,next)||!r.u32(nbytes)||!r.u16(n)){error=r.error();return false;}
        if(!r.skip(static_cast<size_t>(n)*4u)){error=r.error();return false;}
        return true;
    }

    // Embedded pixel buffers (tx_crystal_*.nif etc.) — consume without decoding to RGBA.
    // nif.xml: NiPixelData inherits NiPixelFormat member layout (fake inherit).
    if(type=="NiPixelData"){
        const uint32_t ver = document_->version();
        // NiPixelFormat ≤10.4.0.1: PixelFormat u32 + RGBA masks 4×u32 + bpp u32
        // + Old Fast Compare byte[8]. Tiling u32 only since 10.1.0.0.
        if (!r.skip(4 + 4*4 + 4 + 8)) {
            error = r.error().empty() ? "truncated NiPixelFormat header" : r.error();
            return false;
        }
        if (ver >= 0x0A010000u && ver <= 0x0A040001u) {
            if (!r.skip(4)) { error = r.error(); return false; } // Tiling
        }
        int32_t palette = -1;
        if (!read_ref(r, palette)) { error = r.error(); return false; }
        uint32_t num_mips = 0, bpp = 0;
        if (!r.u32(num_mips) || num_mips > 32 || !r.u32(bpp)) {
            error = r.error().empty() ? "bad NiPixelData mip header" : r.error();
            return false;
        }
        for (uint32_t i = 0; i < num_mips; ++i) {
            if (!r.skip(12)) { // MipMap: width, height, offset
                error = r.error().empty() ? "truncated NiPixelData mipmap" : r.error();
                return false;
            }
        }
        uint32_t num_pixels = 0;
        if (!r.u32(num_pixels) || num_pixels > 64u * 1024u * 1024u) {
            error = r.error().empty() ? "bad NiPixelData pixel count" : r.error();
            return false;
        }
        if (ver >= 0x0A040002u) {
            uint32_t num_faces = 1;
            if (!r.u32(num_faces) || num_faces == 0 || num_faces > 6) {
                error = "bad NiPixelData face count";
                return false;
            }
            const uint64_t total = static_cast<uint64_t>(num_pixels) * num_faces;
            if (total > 64ull * 1024ull * 1024ull || !r.skip(static_cast<size_t>(total))) {
                error = r.error().empty() ? "truncated NiPixelData pixels" : r.error();
                return false;
            }
        } else {
            if (!r.skip(num_pixels)) {
                error = r.error().empty() ? "truncated NiPixelData pixels" : r.error();
                return false;
            }
        }
        return true;
    }
    if(type=="NiPalette"){
        // nif.xml: Has Alpha byte + Num Entries u32 + entries (BGRA or similar)×N
        uint8_t has_alpha = 0;
        if (!r.u8(has_alpha)) { error = r.error(); return false; }
        uint32_t n = 0;
        if (!r.u32(n) || n > 1024) {
            error = r.error().empty() ? "bad NiPalette entry count" : r.error();
            return false;
        }
        if (!r.skip(static_cast<size_t>(n) * 4u)) {
            error = r.error().empty() ? "truncated NiPalette" : r.error();
            return false;
        }
        return true;
    }

    // Common empty/base Morrowind objects.
    static const std::unordered_set<std::string> empty={
        "NiObject","NiObjectNET","NiProperty","NiTexture","NiGeometry","NiTriBasedGeom",
        "NiTriBasedGeomData","NiTimeController","NiInterpController","NiSingleInterpController",
        "NiInterpolator","NiSequenceStreamHelper","NiAccumulator","NiClusterAccumulator",
        "NiAlphaAccumulator","NiParticleModifier","NiEmitterModifier","NiExtraData"
    };
    if(empty.count(type)) return true;
    if(type.empty()){
        error="stream desync (empty block type) — previous block likely mis-sized";
        return false;
    }

    // Fallback: nif.xml schema-driven skip so unknown types stay aligned.
    {
        auto& schema = NifSchema::instance();
        if (!schema.loaded()) {
            std::string serr;
            const std::string path = default_nif_xml_path();
            if (!schema.load(path, serr)) {
                error = "unsupported Morrowind block type " + safe_token(type) +
                        " (nif.xml not loaded: " + serr + ")";
                return false;
            }
        }
        if (schema.skip_block(r, type, document_->version(), error,
                              document_->user_version(), document_->user_version_2()))
            return true;
        error = "unsupported Morrowind block type " + safe_token(type) + " (schema: " + safe_token(error, 160) + ")";
        return false;
    }
}



} // namespace sunder::nif
