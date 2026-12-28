// Shared internal NIF parsing helpers. Kept private to Sunder translation units.
#pragma once

#include "sunder/nif_scene.hpp"
#include "sunder/nif_structs.hpp"
#include "sunder/nif_schema.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <string>
#include <vector>

namespace sunder::nif {
namespace {
// Maximum array size for safety
constexpr uint32_t MAX_ARRAY = 10000000u;  // 10 million elements max

// Sanitize strings for error messages (never dump binary NIF payloads to the terminal).
[[maybe_unused]] static std::string safe_token(const std::string& s, size_t max = 64) {
    static const char* hexd = "0123456789abcdef";
    std::string out;
    out.reserve(std::min(s.size(), max));
    for (unsigned char c : s) {
        if (out.size() >= max) { out += "..."; break; }
        if (c >= 32 && c < 127) out.push_back(static_cast<char>(c));
        else {
            out.push_back('\\');
            out.push_back('x');
            out.push_back(hexd[c >> 4]);
            out.push_back(hexd[c & 15]);
        }
    }
    return out;
}

[[maybe_unused]] static bool is_plausible_block_type(const std::string& t) {
    if (t.empty() || t.size() > 128) return false;
    // Morrowind/Gamebryo type names are ASCII identifiers, often Ni*/BS*/Root*/Avoid*
    if (!std::isalpha(static_cast<unsigned char>(t[0])) && t[0] != '_') return false;
    for (unsigned char c : t) {
        if (std::isalnum(c) || c == '_' || c == ' ') continue;
        return false;
    }
    return true;
}

[[maybe_unused]] static bool is_plausible_object_name(const std::string& name) {
    // Scene-object names are human-readable identifiers. Binary block data can
    // accidentally look like a legal sized-string length in an unaligned
    // generic 10.0.1.0 stream, so reject control bytes before trusting a probe.
    return std::all_of(name.begin(), name.end(), [](unsigned char c) {
        return c >= 0x20u && c != 0x7fu;
    });
}


// Helper functions that were missing
static bool read_ref(Reader& r, int32_t& v) { return r.i32(v); }

[[maybe_unused]] static bool read_color4_array(Reader& r, std::vector<float>& out, uint16_t count) {
    out.resize(static_cast<size_t>(count) * 4u);
    for (uint16_t i = 0; i < count; ++i) {
        Color4 c;
        if (!r.color4(c)) return false;
        out[i*4+0] = c.r;
        out[i*4+1] = c.g;
        out[i*4+2] = c.b;
        out[i*4+3] = c.a;
    }
    return true;
}

static Quaternion matrix_to_quaternion(const Matrix33& m) {
    Quaternion q;
    const float trace = m.m11 + m.m22 + m.m33;
    if (trace > 0.0f) {
        const float s = std::sqrt(std::max(1e-20f, trace + 1.0f)) * 2.0f;
        q.w = 0.25f * s;
        q.x = (m.m32 - m.m23) / s;
        q.y = (m.m13 - m.m31) / s;
        q.z = (m.m21 - m.m12) / s;
    } else if (m.m11 > m.m22 && m.m11 > m.m33) {
        const float s = std::sqrt(std::max(1e-20f, 1.0f + m.m11 - m.m22 - m.m33)) * 2.0f;
        q.w = (m.m32 - m.m23) / s;
        q.x = 0.25f * s;
        q.y = (m.m12 + m.m21) / s;
        q.z = (m.m13 + m.m31) / s;
    } else if (m.m22 > m.m33) {
        const float s = std::sqrt(std::max(1e-20f, 1.0f + m.m22 - m.m11 - m.m33)) * 2.0f;
        q.w = (m.m13 - m.m31) / s;
        q.x = (m.m12 + m.m21) / s;
        q.y = 0.25f * s;
        q.z = (m.m23 + m.m32) / s;
    } else {
        const float s = std::sqrt(std::max(1e-20f, 1.0f + m.m33 - m.m11 - m.m22)) * 2.0f;
        q.w = (m.m21 - m.m12) / s;
        q.x = (m.m13 + m.m31) / s;
        q.y = (m.m23 + m.m32) / s;
        q.z = 0.25f * s;
    }
    return q;
}

[[maybe_unused]] static bool skip_key_group(Reader& r, uint32_t value_size, bool wide_bool_unused = false) {
    (void)wide_bool_unused;
    uint32_t count = 0;
    if (!r.u32(count) || count > MAX_ARRAY) return false;
    if (count == 0) return true;
    uint32_t interpolation = 0;
    if (!r.u32(interpolation)) return false;
    size_t key_size = 4 + value_size;
    if (interpolation == 2) key_size += value_size * 2;
    else if (interpolation == 3) key_size += 12;
    return r.skip(static_cast<size_t>(count) * key_size);
}


namespace {
    constexpr uint32_t V_4_0_0_2  = 0x04000002u;
    constexpr uint32_t V_4_1_0_1  = 0x04010001u;  // NIF boolean width changed to one byte
    // Version thresholds actually referenced by this translation unit
    constexpr uint32_t V_4_2_1_0  = 0x04020100u;  // skin weights bool
    constexpr uint32_t V_10_1_0_0 = 0x0A010000u;  // TES4 skin partition ref boundary
    constexpr uint32_t V_10_0_1_0 = 0x0A000100u;  // Gamebryo 10.0.1.0 field layout
    constexpr uint32_t V_20_2_0_5 = 0x14020005u;  // Skyrim-era extras
}

// Reimplemented without aliasing tricks.
static bool read_av_transform_and_properties(Reader& r, Node& node, uint32_t version,
                                            uint32_t bs_stream_version, bool old,
                                            std::string& error) {
    if (old) {
        // TES3 / NetImmerse 4.0.0.2: Flags are uint16 (not uint32).
        // Reading u32 here desyncs the stream → "invalid child count" / "truncated integer".
        uint16_t flags=0; Vector3 tr{}, vel{}; Matrix33 rot{}; float scale=1; uint32_t props=0;
        if(!r.u16(flags)||!r.vec3(tr)||!r.matrix33(rot)||!r.f32(scale)||!r.vec3(vel)||!r.u32(props)||props>MAX_ARRAY) {
            error = r.error().empty() ? "invalid NiAVObject (TES3)" : r.error();
            return false;
        }
        node.flags=flags; node.translation[0]=tr.x;node.translation[1]=tr.y;node.translation[2]=tr.z;
        const Quaternion q=matrix_to_quaternion(rot); node.rotation[0]=q.x;node.rotation[1]=q.y;node.rotation[2]=q.z;node.rotation[3]=q.w; node.scale=scale;
        node.properties.resize(props); for(auto& p:node.properties) if(!read_ref(r,p)){error=r.error();return false;}
        bool has_bv=false;
        if(!r.boolean(has_bv, version < V_4_1_0_1)){error=r.error();return false;}
        if(has_bv){
            uint32_t bv_type=0;
            if(!r.u32(bv_type)){error=r.error();return false;}
            // OpenMW BoundingVolume::Type: BASE=0xFFFFFFFF, SPHERE=0, BOX=1, CAPSULE=2,
            // LOZENGE=3, UNION=4, HALFSPACE=5
            switch(bv_type){
                case 0xFFFFFFFFu: break; // BASE_BV — empty
                case 0: if(!r.skip(16)) {error=r.error();return false;} break; // sphere
                case 1:
                    node.box_bounds.resize(15);
                    for (float& component : node.box_bounds) {
                        if (!r.f32(component)) { error = r.error(); return false; }
                    }
                    break;
                case 2: if(!r.skip(32)) {error=r.error();return false;} break; // capsule
                case 3: if(!r.skip(40)) {error=r.error();return false;} break; // lozenge
                case 4: { // union
                    uint32_t count=0; if(!r.u32(count)||count>4096){error="bad union BV";return false;}
                    for(uint32_t i=0;i<count;++i){
                        uint32_t t2=0; if(!r.u32(t2)){error=r.error();return false;}
                        if(t2==0xFFFFFFFFu) continue;
                        size_t skipn = (t2==0?16:t2==1?60:t2==2?32:t2==3?40:t2==5?16:0);
                        if(skipn==0){error="unknown nested BV";return false;}
                        if(!r.skip(skipn)){error=r.error();return false;}
                    }
                    break;
                }
                case 5: if(!r.skip(16)) {error=r.error();return false;} break; // halfspace
                default: error="unknown bounding volume type "+std::to_string(bv_type); return false;
            }
        }
        return true;
    }
    uint32_t flags=0; Vector3 tr{}; Matrix33 rot{}; float scale=1; uint32_t props=0;
    const bool wide_flags = bs_stream_version > 26;
    const bool flags_ok = wide_flags ? r.u32(flags) : [&]() {
        uint16_t compact = 0;
        if (!r.u16(compact)) return false;
        flags = compact;
        return true;
    }();
    if(!flags_ok||!r.vec3(tr)||!r.matrix33(rot)||!r.f32(scale)||!r.u32(props)||props>MAX_ARRAY){error=r.error();return false;}
    node.flags=flags; node.translation[0]=tr.x;node.translation[1]=tr.y;node.translation[2]=tr.z;
    const Quaternion q=matrix_to_quaternion(rot); node.rotation[0]=q.x;node.rotation[1]=q.y;node.rotation[2]=q.z;node.rotation[3]=q.w;node.scale=scale;
    node.properties.resize(props); for(auto& p:node.properties) if(!read_ref(r,p)){error=r.error();return false;}
    if(version >= V_10_0_1_0) { if(!read_ref(r,node.collision_object)){error=r.error();return false;} }
    return true;
}


} // namespace
} // namespace sunder::nif
