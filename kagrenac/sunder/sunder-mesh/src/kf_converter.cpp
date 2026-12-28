/**
 * @file sunder/src/kf_converter.cpp
 * @brief kf converter.
 */

#include "sunder/kf_converter.hpp"
#include "sunder/nif_reader.hpp"
#include "sunder/nif_schema.hpp"
#include "sunder/nif_format.hpp"
#include "kf_converter_internal.hpp"

#include <tinygltf/tiny_gltf.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstring>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <limits>
#include <map>
#include <set>

namespace sunder {
namespace fs = std::filesystem;
using nif::Reader;

namespace {
constexpr uint32_t V_MW = 0x04000002u;
constexpr size_t MAX_KEYS = 1u << 20;

tinygltf::Value number_array(const std::vector<float>& values) {
    tinygltf::Value::Array result;
    result.reserve(values.size());
    for (const float value : values) result.emplace_back(static_cast<double>(value));
    return tinygltf::Value(std::move(result));
}

tinygltf::Value::Array spline_track_array(const std::vector<KFSplineTrack>& tracks,
                                          size_t animation_index) {
    tinygltf::Value::Array result;
    for (const auto& track : tracks) {
        tinygltf::Value::Object entry;
        entry["animation_index"] = tinygltf::Value(static_cast<int>(animation_index));
        entry["target_name"] = tinygltf::Value(track.target_name);
        entry["interpolator_type"] = tinygltf::Value(track.interpolator_type);
        entry["start_time"] = tinygltf::Value(static_cast<double>(track.start_time));
        entry["stop_time"] = tinygltf::Value(static_cast<double>(track.stop_time));
        entry["control_point_count"] = tinygltf::Value(static_cast<int>(track.control_point_count));
        entry["spline_data_block"] = tinygltf::Value(track.spline_data_block);
        entry["basis_data_block"] = tinygltf::Value(track.basis_data_block);
        entry["missing_spline_data_reference"] = tinygltf::Value(track.missing_spline_data_reference);
        entry["missing_basis_data_reference"] = tinygltf::Value(track.missing_basis_data_reference);
        entry["translation_handle"] = tinygltf::Value(static_cast<int>(track.translation_handle));
        entry["rotation_handle"] = tinygltf::Value(static_cast<int>(track.rotation_handle));
        entry["scale_handle"] = tinygltf::Value(static_cast<int>(track.scale_handle));
        entry["compact_control_points"] = tinygltf::Value(track.compact_control_points);
        tinygltf::Value::Array translation, rotation;
        for (const float value : track.base_translation)
            translation.emplace_back(static_cast<double>(value));
        for (const float value : track.base_rotation_wxyz)
            rotation.emplace_back(static_cast<double>(value));
        entry["base_translation"] = tinygltf::Value(std::move(translation));
        entry["base_rotation_wxyz"] = tinygltf::Value(std::move(rotation));
        entry["base_scale"] = tinygltf::Value(static_cast<double>(track.base_scale));
        entry["translation_control_points"] = number_array(track.translation_control_points);
        entry["rotation_control_points"] = number_array(track.rotation_control_points);
        entry["scale_control_points"] = number_array(track.scale_control_points);
        result.emplace_back(std::move(entry));
    }
    return result;
}

tinygltf::Value::Array float_track_array(const std::vector<KFFloatTrack>& tracks,
                                         size_t animation_index) {
    tinygltf::Value::Array result;
    for (const auto& track : tracks) {
        tinygltf::Value::Object entry;
        entry["animation_index"] = tinygltf::Value(static_cast<int>(animation_index));
        entry["target_name"] = tinygltf::Value(track.target_name);
        entry["interpolator_type"] = tinygltf::Value(track.interpolator_type);
        entry["base_value"] = tinygltf::Value(static_cast<double>(track.base_value));
        entry["interpolation"] = tinygltf::Value(static_cast<int>(track.interpolation));
        tinygltf::Value::Array keys;
        for (const auto& key : track.keys) {
            tinygltf::Value::Object key_entry;
            key_entry["time"] = tinygltf::Value(static_cast<double>(key.time));
            key_entry["value"] = tinygltf::Value(static_cast<double>(key.value));
            key_entry["forward"] = tinygltf::Value(static_cast<double>(key.forward));
            key_entry["backward"] = tinygltf::Value(static_cast<double>(key.backward));
            key_entry["tension"] = tinygltf::Value(static_cast<double>(key.tension));
            key_entry["bias"] = tinygltf::Value(static_cast<double>(key.bias));
            key_entry["continuity"] = tinygltf::Value(static_cast<double>(key.continuity));
            keys.emplace_back(std::move(key_entry));
        }
        entry["keys"] = tinygltf::Value(std::move(keys));
        result.emplace_back(std::move(entry));
    }
    return result;
}

tinygltf::Value::Array bool_track_array(const std::vector<KFBoolTrack>& tracks,
                                        size_t animation_index) {
    tinygltf::Value::Array result;
    for (const auto& track : tracks) {
        tinygltf::Value::Object entry;
        entry["animation_index"] = tinygltf::Value(static_cast<int>(animation_index));
        entry["target_name"] = tinygltf::Value(track.target_name);
        entry["interpolator_type"] = tinygltf::Value(track.interpolator_type);
        entry["base_value"] = tinygltf::Value(track.base_value);
        entry["interpolation"] = tinygltf::Value(static_cast<int>(track.interpolation));
        tinygltf::Value::Array keys;
        for (const auto& key : track.keys) {
            tinygltf::Value::Object key_entry;
            key_entry["time"] = tinygltf::Value(static_cast<double>(key.time));
            key_entry["value"] = tinygltf::Value(key.value);
            keys.emplace_back(std::move(key_entry));
        }
        entry["keys"] = tinygltf::Value(std::move(keys));
        result.emplace_back(std::move(entry));
    }
    return result;
}

tinygltf::Value::Array point3_track_array(const std::vector<KFPoint3Track>& tracks,
                                          size_t animation_index) {
    tinygltf::Value::Array result;
    for (const auto& track : tracks) {
        tinygltf::Value::Object entry;
        entry["animation_index"] = tinygltf::Value(static_cast<int>(animation_index));
        entry["target_name"] = tinygltf::Value(track.target_name);
        entry["interpolator_type"] = tinygltf::Value(track.interpolator_type);
        entry["interpolation"] = tinygltf::Value(static_cast<int>(track.interpolation));
        tinygltf::Value::Array base;
        for (const float value : track.base_value) base.emplace_back(static_cast<double>(value));
        entry["base_value"] = tinygltf::Value(std::move(base));
        tinygltf::Value::Array keys;
        for (const auto& key : track.keys) {
            tinygltf::Value::Object key_entry;
            key_entry["time"] = tinygltf::Value(static_cast<double>(key.time));
            key_entry["value"] = tinygltf::Value(tinygltf::Value::Array{
                tinygltf::Value(static_cast<double>(key.x)),
                tinygltf::Value(static_cast<double>(key.y)),
                tinygltf::Value(static_cast<double>(key.z))});
            key_entry["forward"] = number_array({key.forward[0], key.forward[1], key.forward[2]});
            key_entry["backward"] = number_array({key.backward[0], key.backward[1], key.backward[2]});
            key_entry["tension"] = tinygltf::Value(static_cast<double>(key.tension));
            key_entry["bias"] = tinygltf::Value(static_cast<double>(key.bias));
            key_entry["continuity"] = tinygltf::Value(static_cast<double>(key.continuity));
            keys.emplace_back(std::move(key_entry));
        }
        entry["keys"] = tinygltf::Value(std::move(keys));
        result.emplace_back(std::move(entry));
    }
    return result;
}

tinygltf::Value::Array spline_float_track_array(const std::vector<KFSplineFloatTrack>& tracks,
                                                size_t animation_index) {
    tinygltf::Value::Array result;
    for (const auto& track : tracks) {
        tinygltf::Value::Object entry;
        entry["animation_index"] = tinygltf::Value(static_cast<int>(animation_index));
        entry["target_name"] = tinygltf::Value(track.target_name);
        entry["interpolator_type"] = tinygltf::Value(track.interpolator_type);
        entry["start_time"] = tinygltf::Value(static_cast<double>(track.start_time));
        entry["stop_time"] = tinygltf::Value(static_cast<double>(track.stop_time));
        entry["base_value"] = tinygltf::Value(static_cast<double>(track.base_value));
        entry["control_point_count"] = tinygltf::Value(static_cast<int>(track.control_point_count));
        entry["data_offset"] = tinygltf::Value(static_cast<int>(track.data_offset));
        entry["spline_data_block"] = tinygltf::Value(track.spline_data_block);
        entry["basis_data_block"] = tinygltf::Value(track.basis_data_block);
        entry["missing_spline_data_reference"] = tinygltf::Value(track.missing_spline_data_reference);
        entry["missing_basis_data_reference"] = tinygltf::Value(track.missing_basis_data_reference);
        entry["bias"] = tinygltf::Value(static_cast<double>(track.bias));
        entry["multiplier"] = tinygltf::Value(static_cast<double>(track.multiplier));
        entry["control_points"] = number_array(track.control_points);
        result.emplace_back(std::move(entry));
    }
    return result;
}

tinygltf::Value::Array spline_point3_track_array(const std::vector<KFSplinePoint3Track>& tracks,
                                                 size_t animation_index) {
    tinygltf::Value::Array result;
    for (const auto& track : tracks) {
        tinygltf::Value::Object entry;
        entry["animation_index"] = tinygltf::Value(static_cast<int>(animation_index));
        entry["target_name"] = tinygltf::Value(track.target_name);
        entry["interpolator_type"] = tinygltf::Value(track.interpolator_type);
        entry["start_time"] = tinygltf::Value(static_cast<double>(track.start_time));
        entry["stop_time"] = tinygltf::Value(static_cast<double>(track.stop_time));
        entry["base_value"] = number_array({track.base_value[0], track.base_value[1], track.base_value[2]});
        entry["control_point_count"] = tinygltf::Value(static_cast<int>(track.control_point_count));
        entry["data_offset"] = tinygltf::Value(static_cast<int>(track.data_offset));
        entry["spline_data_block"] = tinygltf::Value(track.spline_data_block);
        entry["basis_data_block"] = tinygltf::Value(track.basis_data_block);
        entry["missing_spline_data_reference"] = tinygltf::Value(track.missing_spline_data_reference);
        entry["missing_basis_data_reference"] = tinygltf::Value(track.missing_basis_data_reference);
        entry["bias"] = tinygltf::Value(static_cast<double>(track.bias));
        entry["multiplier"] = tinygltf::Value(static_cast<double>(track.multiplier));
        entry["control_points"] = number_array(track.control_points);
        result.emplace_back(std::move(entry));
    }
    return result;
}

tinygltf::Value::Array transform_interpolator_array(const std::vector<KFAnimation>& animations,
                                                     const KFAnimation* legacy_clip) {
    tinygltf::Value::Array result;
    const size_t count = animations.empty() ? (legacy_clip ? 1u : 0u) : animations.size();
    for (size_t animation_index = 0; animation_index < count; ++animation_index) {
        const auto& clip = animations.empty() ? *legacy_clip : animations[animation_index];
        for (const auto& channel : clip.channels) {
            if (channel.interpolator_type.empty()) continue;
            tinygltf::Value::Object entry;
            entry["animation_index"] = tinygltf::Value(static_cast<int>(animation_index));
            entry["target_name"] = tinygltf::Value(channel.target_name);
            entry["interpolator_type"] = tinygltf::Value(channel.interpolator_type);
            result.emplace_back(std::move(entry));
        }
    }
    return result;
}

struct Block {
    std::string type;
    size_t body = 0;
};

struct RawController {
    uint32_t block_index = 0;
    int32_t next = -1;
    int32_t data = -1;
    int32_t target = -1;
    float start = 0.0f;
    float stop = 0.0f;
};

struct RawExtra {
    std::string type;
    int32_t next = -1;
    std::string text;
    std::vector<KFTextKey> keys;
};

static bool read_file(const std::string& path, std::vector<uint8_t>& out, std::string& err) {
    std::ifstream f(path, std::ios::binary);
    if (!f) { err = "cannot open KF: " + path; return false; }
    f.seekg(0, std::ios::end);
    auto end = f.tellg();
    if (end < 0) { err = "cannot determine KF size"; return false; }
    f.seekg(0, std::ios::beg);
    out.resize(static_cast<size_t>(end));
    if (!out.empty()) f.read(reinterpret_cast<char*>(out.data()), static_cast<std::streamsize>(out.size()));
    if (!f && !out.empty()) { err = "failed reading KF: " + path; return false; }
    return true;
}

static bool read_ref(Reader& r, int32_t& v) { return r.i32(v); }

static bool read_key_group_float(Reader& r, std::vector<KFKeyFloat>& out, std::string& err) {
    uint32_t count = 0;
    if (!r.u32(count) || count > MAX_KEYS) { err = r.error().empty() ? "invalid float key count" : r.error(); return false; }
    out.clear(); out.reserve(count);
    if (!count) return true;
    uint32_t interpolation = 0;
    if (!r.u32(interpolation) || interpolation < 1 || interpolation > 3) {
        err = r.error().empty() ? "invalid float key interpolation" : r.error(); return false;
    }
    for (uint32_t i = 0; i < count; ++i) {
        KFKeyFloat k;
        if (!r.f32(k.time) || !r.f32(k.value)) { err = r.error(); return false; }
        if (interpolation == 2) {
            float f = 0.0f, b = 0.0f;
            if (!r.f32(f) || !r.f32(b)) { err = r.error(); return false; }
        } else if (interpolation == 3) {
            float t=0,b=0,c=0;
            if (!r.f32(t) || !r.f32(b) || !r.f32(c)) { err = r.error(); return false; }
        }
        out.push_back(k);
    }
    return true;
}

static bool read_key_group_vec3(Reader& r, std::vector<KFKeyVec3>& out, std::string& err) {
    uint32_t count = 0;
    if (!r.u32(count) || count > MAX_KEYS) { err = r.error().empty() ? "invalid vector key count" : r.error(); return false; }
    out.clear(); out.reserve(count);
    if (!count) return true;
    uint32_t interpolation = 0;
    if (!r.u32(interpolation) || interpolation < 1 || interpolation > 3) {
        err = r.error().empty() ? "invalid vector key interpolation" : r.error(); return false;
    }
    for (uint32_t i = 0; i < count; ++i) {
        KFKeyVec3 k;
        if (!r.f32(k.time) || !r.f32(k.x) || !r.f32(k.y) || !r.f32(k.z)) { err = r.error(); return false; }
        if (interpolation == 2) {
            float x=0,y=0,z=0;
            if (!r.f32(x)||!r.f32(y)||!r.f32(z)||!r.f32(x)||!r.f32(y)||!r.f32(z)) { err=r.error(); return false; }
        } else if (interpolation == 3) {
            if (!r.skip(12)) { err=r.error(); return false; }
        }
        out.push_back(k);
    }
    return true;
}

static bool read_key_group_quat(Reader& r, std::vector<KFKeyQuat>& out, uint32_t count,
                                uint32_t interpolation, std::string& err) {
    out.clear(); out.reserve(count);
    for (uint32_t i=0; i<count; ++i) {
        KFKeyQuat k;
        if (!r.f32(k.time) || !r.f32(k.w) || !r.f32(k.x) || !r.f32(k.y) || !r.f32(k.z)) { err=r.error(); return false; }
        if (interpolation == 3 && !r.skip(12)) { err=r.error(); return false; }
        out.push_back(k);
    }
    return true;
}

static KFKeyQuat euler_to_quat(float x, float y, float z) {
    const float cx=std::cos(x*0.5f), sx=std::sin(x*0.5f);
    const float cy=std::cos(y*0.5f), sy=std::sin(y*0.5f);
    const float cz=std::cos(z*0.5f), sz=std::sin(z*0.5f);
    KFKeyQuat q;
    q.w = cx*cy*cz + sx*sy*sz;
    q.x = sx*cy*cz - cx*sy*sz;
    q.y = cx*sy*cz + sx*cy*sz;
    q.z = cx*cy*sz - sx*sy*cz;
    return q;
}

static float sample_linear(const std::vector<KFKeyFloat>& keys, float t) {
    if (keys.empty()) return 0.0f;
    if (keys.size()==1 || t <= keys.front().time) return keys.front().value;
    if (t >= keys.back().time) return keys.back().value;
    for (size_t i=1;i<keys.size();++i) {
        if (t <= keys[i].time) {
            const auto& a=keys[i-1]; const auto& b=keys[i];
            const float d=b.time-a.time;
            const float u=d>1e-8f ? (t-a.time)/d : 0.0f;
            return a.value + (b.value-a.value)*u;
        }
    }
    return keys.back().value;
}

static std::vector<float> union_times(const std::array<std::vector<KFKeyFloat>,3>& axes) {
    std::set<float> times;
    for (const auto& a: axes) for (const auto& k:a) times.insert(k.time);
    return std::vector<float>(times.begin(), times.end());
}

static bool parse_blocks(const std::vector<uint8_t>& data, KFInfo& info, std::string& err) {
    Reader r(data);
    if (!r.line_string(info.version, 256) || !r.u32(info.version_number)) { err="invalid KF header: "+r.error(); return false; }
    if (info.version_number != V_MW) { err="unsupported KF version; expected Morrowind 4.0.0.2"; return false; }

    auto& schema = nif::NifSchema::instance();
    if (!schema.loaded()) {
        std::string schema_error;
        if (!schema.load(nif::default_nif_xml_path(), schema_error)) {
            err = "cannot load nif.xml: " + schema_error;
            return false;
        }
    }
    uint32_t blocks=0;
    if (!r.u32(blocks) || blocks > 100000) { err="invalid KF block count"; return false; }
    info.num_blocks=blocks;

    // TES3/NetImmerse 4.x has no block table. We parse only the small set of
    // block types valid in a Morrowind KF and therefore know every body size.
    std::vector<Block> bs;
    bs.reserve(blocks);
    std::vector<RawController> controllers;
    std::map<uint32_t, KFChannel> data_channels;
    std::vector<RawExtra> extras;
    std::vector<int32_t> root_extras;
    int32_t root_extra=-1;
    int32_t root_controller=-1;

    for (uint32_t i=0;i<blocks;++i) {
        std::string type;
        if (!r.sized_string(type)) { err="block "+std::to_string(i)+": "+r.error(); return false; }
        Block b{type,r.tell()}; bs.push_back(b);
        if (type=="NiSequenceStreamHelper") {
            if (!r.sized_string(info.name)) { err="root: "+r.error(); return false; }
            if (!read_ref(r,root_extra)) { err="root extra: "+r.error(); return false; }
            if (!read_ref(r,root_controller)) { err="root controller: "+r.error(); return false; }
        } else if (type=="NiTextKeyExtraData") {
            RawExtra ex; ex.type=type;
            uint32_t num_bytes=0;
            if (!read_ref(r,ex.next)||!r.u32(num_bytes)) { err="text extra header: "+r.error(); return false; }
            const size_t begin=r.tell(); uint32_t count=0;
            if (!r.u32(count)||count>MAX_KEYS) { err="text key count: "+r.error(); return false; }
            ex.keys.reserve(count);
            for (uint32_t k=0;k<count;++k) {
                KFTextKey tk;
                if (!r.f32(tk.time)||!r.sized_string(tk.text)) { err="text key: "+r.error(); return false; }
                ex.keys.push_back(std::move(tk));
                info.text_keys.push_back(ex.keys.back());
            }
            if (num_bytes) {
                const size_t used=r.tell()-begin;
                if (used<num_bytes && !r.skip(num_bytes-used)) { err=r.error(); return false; }
            }
            extras.push_back(std::move(ex));
        } else if (type=="NiStringExtraData") {
            RawExtra ex; ex.type=type;
            uint32_t num_bytes=0;
            if (!read_ref(r,ex.next)||!r.u32(num_bytes)||!r.sized_string(ex.text)) { err="string extra: "+r.error(); return false; }
            if (num_bytes) {
                // The string itself is part of the Num Bytes payload.
                // Do not seek past the declared size unless bytes remain.
                // Vanilla TES3 normally consumes it exactly.
                (void)num_bytes;
            }
            extras.push_back(std::move(ex));
        } else if (type=="NiKeyframeController") {
            RawController c;
            uint16_t flags=0;
            float frequency=0.0f, phase=0.0f;
            if (!read_ref(r,c.next)||!r.u16(flags)||!r.f32(frequency)||!r.f32(phase)||
                !r.f32(c.start)||!r.f32(c.stop)||!read_ref(r,c.target)||!read_ref(r,c.data)) {
                err="controller body: "+r.error(); return false;
            }
            c.block_index = i;
            controllers.push_back(c);
        } else if (type=="NiKeyframeData") {
            uint32_t nrot=0, rot_type=0;
            if (!r.u32(nrot)||nrot>MAX_KEYS) { err="rotation count: "+r.error(); return false; }
            if (nrot) {
                if (!r.u32(rot_type)||rot_type<1||rot_type>4) { err="rotation type: "+r.error(); return false; }
            }
            if (nrot && rot_type!=4) {
                std::vector<KFKeyQuat> q;
                if (!read_key_group_quat(r,q,nrot,rot_type,err)) return false;
                // Match this data to its controller later by sequence order.
                KFChannel ch;
                ch.target_name = "";
                ch.rotations = std::move(q);
                // Store temporarily in channels; controllers and data are one-to-one in vanilla KF.
                data_channels[i] = std::move(ch);
            } else if (nrot && rot_type==4) {
                float order=0;
                if (!r.f32(order)) { err=r.error(); return false; }
                (void)order;
                std::array<std::vector<KFKeyFloat>,3> axes;
                for (auto& a:axes) if (!read_key_group_float(r,a,err)) return false;
                auto times=union_times(axes);
                KFChannel ch;
                for (float t:times) ch.rotations.push_back([&](){
                    KFKeyQuat q=euler_to_quat(sample_linear(axes[0],t),sample_linear(axes[1],t),sample_linear(axes[2],t)); q.time=t; return q; }());
                data_channels[i] = std::move(ch);
            } else {
                // No rotation keys: still create a channel because translations/scales may exist.
                data_channels[i] = KFChannel{};
            }
            auto data_it = data_channels.find(i);
            if (data_it == data_channels.end()) { err="internal KF channel allocation failure"; return false; }
            auto& ch=data_it->second;
            if (!read_key_group_vec3(r,ch.translations,err) || !read_key_group_float(r,ch.scales,err)) return false;
        } else if (type=="NiSequence") {
            // Not a Morrowind KF root; reject rather than silently desynchronizing.
            err="unsupported KF root NiSequence"; return false;
        } else {
            // nif.xml is authoritative for block layout. Decode the animation
            // blocks above, but schema-skip any additional valid TES3 block so
            // one unfamiliar block cannot desynchronize the KF stream.
            std::string schema_error;
            if (!schema.skip_block(r, type, info.version_number, schema_error)) {
                err="unsupported Morrowind KF block type '"+type+"' at block "+std::to_string(i)+": "+schema_error;
                return false;
            }
        }
    }

    // The external Morrowind KF contract is a controller chain whose Data refs
    // identify NiKeyframeData blocks. Preserve that relationship instead of
    // assuming block order. StringExtraData names in the root extra-data chain
    // provide the controlled bone names.
    std::vector<std::string> names;
    int32_t cur=root_extra;
    std::set<int32_t> seen_extra;
    while (cur>=0 && static_cast<size_t>(cur)<bs.size() && !seen_extra.count(cur)) {
        seen_extra.insert(cur);
        if (bs[cur].type=="NiStringExtraData") {
            size_t ordinal=0;
            for (size_t j=0;j<static_cast<size_t>(cur);++j)
                if (bs[j].type=="NiStringExtraData") ++ordinal;
            size_t found=0;
            for (const auto& ex:extras) {
                if (ex.type=="NiStringExtraData" && found++==ordinal) { names.push_back(ex.text); break; }
            }
        }
        int32_t next=-1;
        size_t ordinal=0;
        for (size_t j=0;j<static_cast<size_t>(cur);++j)
            if (bs[j].type=="NiStringExtraData" || bs[j].type=="NiTextKeyExtraData") ++ordinal;
        size_t found=0;
        for (const auto& ex:extras) {
            if ((ex.type=="NiStringExtraData" || ex.type=="NiTextKeyExtraData") && found++==ordinal) { next=ex.next; break; }
        }
        cur=next;
    }

    std::vector<size_t> controller_order;
    cur=root_controller;
    std::set<int32_t> seen_ctrl;
    while (cur>=0 && static_cast<size_t>(cur)<bs.size() && !seen_ctrl.count(cur)) {
        seen_ctrl.insert(cur);
        if (bs[cur].type=="NiKeyframeController") {
            size_t ordinal=controllers.size();
            for(size_t j=0;j<controllers.size();++j) {
                if(controllers[j].block_index==static_cast<uint32_t>(cur)) { ordinal=j; break; }
            }
            if(ordinal>=controllers.size()) break;
            controller_order.push_back(ordinal);
            cur=controllers[ordinal].next;
        } else {
            break;
        }
    }
    if (controller_order.empty()) {
        controller_order.resize(controllers.size());
        for(size_t i=0;i<controllers.size();++i) controller_order[i]=i;
    }
    // The chain walker above intentionally remains conservative for malformed
    // KFs; deduplicate controller indices before materializing channels.
    std::set<size_t> seen_controller_indices;
    std::vector<size_t> unique_order;
    for(size_t idx:controller_order) if(idx<controllers.size() && seen_controller_indices.insert(idx).second) unique_order.push_back(idx);
    if(unique_order.empty()) for(size_t i=0;i<controllers.size();++i) unique_order.push_back(i);

    info.channels.clear();
    for(size_t ci=0;ci<unique_order.size();++ci){
        const auto& c=controllers[unique_order[ci]];
        auto it=data_channels.find(static_cast<uint32_t>(c.data));
        if(it==data_channels.end()) continue;
        KFChannel ch=it->second;
        ch.target_name = ci<names.size() && !names[ci].empty() ? names[ci] : ("bone_"+std::to_string(ci));
        info.channels.push_back(std::move(ch));
        info.stop_time=std::max(info.stop_time,c.stop);
        info.start_time=std::min(info.start_time,c.start);
    }
    if(info.channels.empty()){
        for(const auto& [idx,ch0]:data_channels){
            KFChannel ch=ch0; ch.target_name="bone_"+std::to_string(info.channels.size()); info.channels.push_back(std::move(ch));
        }
    }
    for (const auto& ch : info.channels) {
        float max_t=0.0f;
        if (!ch.translations.empty()) max_t=std::max(max_t,ch.translations.back().time);
        if (!ch.rotations.empty()) max_t=std::max(max_t,ch.rotations.back().time);
        if (!ch.scales.empty()) max_t=std::max(max_t,ch.scales.back().time);
        info.stop_time=std::max(info.stop_time,max_t);
    }
    for (const auto& k:info.text_keys) {
        const std::string lower=[&](){ std::string x=k.text; std::transform(x.begin(),x.end(),x.begin(),[](unsigned char c){return char(std::tolower(c));}); return x; }();
        if (lower.find("start")!=std::string::npos) info.start_time=std::min(info.start_time,k.time);
        if (lower.find("stop")!=std::string::npos) info.stop_time=std::max(info.stop_time,k.time);
    }
    return true;
}

static int add_scalar_accessor(tinygltf::Model& m, const std::vector<float>& data) {
    tinygltf::Buffer& b=m.buffers[0]; const size_t off=b.data.size();
    const size_t bytes=data.size()*sizeof(float); b.data.resize(off+bytes); if(bytes) std::memcpy(b.data.data()+off,data.data(),bytes);
    tinygltf::BufferView v; v.buffer=0; v.byteOffset=off; v.byteLength=bytes; int vi=m.bufferViews.size(); m.bufferViews.push_back(v);
    tinygltf::Accessor a; a.bufferView=vi; a.componentType=TINYGLTF_COMPONENT_TYPE_FLOAT; a.count=data.size(); a.type=TINYGLTF_TYPE_SCALAR; int ai=m.accessors.size(); m.accessors.push_back(a); return ai;
}

static int add_vec3_accessor(tinygltf::Model& m,const std::vector<float>& data){
    int ai=add_scalar_accessor(m,data); m.accessors[ai].type=TINYGLTF_TYPE_VEC3; m.accessors[ai].count=data.size()/3; return ai;
}
static int add_vec4_accessor(tinygltf::Model& m,const std::vector<float>& data){
    int ai=add_scalar_accessor(m,data); m.accessors[ai].type=TINYGLTF_TYPE_VEC4; m.accessors[ai].count=data.size()/4; return ai;
}

} // namespace

KFConverter::KFConverter()=default;
KFConverter::~KFConverter()=default;

bool KFConverter::parse(const std::vector<uint8_t>& data, KFInfo& info) {
    last_error_.clear(); info=KFInfo{};
    nif::Reader header(data);
    std::string header_string;
    uint32_t version = 0;
    if (!header.line_string(header_string, 256) || !header.u32(version)) {
        last_error_ = "invalid KF header: " + header.error();
        return false;
    }
    if (version == V_MW) {
        info.format_family = "TES3 NetImmerse";
        return parse_blocks(data,info,last_error_);
    }
    if (version >= 0x0A000000u) {
        return parse_tes4plus_kf(data, info, last_error_);
    }
    last_error_ = "unsupported KF version " + std::to_string(version);
    return false;
}

bool KFConverter::parse(const std::string& path, KFInfo& info) {
    std::vector<uint8_t> data;
    if (!read_file(path,data,last_error_)) return false;
    return parse(data,info);
}

bool KFConverter::to_gltf(const KFInfo& info, const std::string& output_path) {
    last_error_.clear();
    tinygltf::Model m;
    m.asset.version="2.0"; m.asset.generator="Kagrenac Sunder KFConverter";
    m.buffers.emplace_back();
    tinygltf::Scene scene; scene.name=info.name.empty()?"KF":info.name;
    m.scenes.push_back(scene); m.defaultScene=0;
    KFAnimation legacy_clip;
    const std::vector<KFAnimation>* animations = &info.animations;
    if (animations->empty()) {
        legacy_clip.name = info.name;
        legacy_clip.channels = info.channels;
        legacy_clip.text_keys = info.text_keys;
        legacy_clip.spline_tracks = info.spline_tracks;
        legacy_clip.float_tracks = info.float_tracks;
        legacy_clip.bool_tracks = info.bool_tracks;
        legacy_clip.point3_tracks = info.point3_tracks;
        legacy_clip.spline_float_tracks = info.spline_float_tracks;
        legacy_clip.spline_point3_tracks = info.spline_point3_tracks;
        legacy_clip.unsupported_channel_count = info.unsupported_channel_count;
        legacy_clip.unsupported_channel_reasons = info.unsupported_channel_reasons;
        legacy_clip.start_time = info.start_time;
        legacy_clip.stop_time = info.stop_time;
        animations = nullptr;
    }
    const size_t animation_count = animations ? animations->size() : 1;
    tinygltf::Value::Object scene_extras;
    scene_extras["source_type"] = tinygltf::Value("KF");
    scene_extras["format_family"] = tinygltf::Value(info.format_family);
    scene_extras["unsupported_channel_count"] = tinygltf::Value(static_cast<int>(info.unsupported_channel_count));
    tinygltf::Value::Array scene_unsupported_reasons;
    for (const auto& [reason, count] : info.unsupported_channel_reasons) {
        tinygltf::Value::Object entry;
        entry["reason"] = tinygltf::Value(reason);
        entry["count"] = tinygltf::Value(static_cast<int>(count));
        scene_unsupported_reasons.emplace_back(entry);
    }
    scene_extras["unsupported_channel_reasons"] = tinygltf::Value(scene_unsupported_reasons);
    tinygltf::Value::Array scene_spline_tracks;
    tinygltf::Value::Array scene_float_tracks;
    tinygltf::Value::Array scene_bool_tracks;
    tinygltf::Value::Array scene_point3_tracks;
    tinygltf::Value::Array scene_spline_float_tracks;
    tinygltf::Value::Array scene_spline_point3_tracks;
    for (size_t i = 0; i < animation_count; ++i) {
        const KFAnimation& clip = animations ? (*animations)[i] : legacy_clip;
        const auto entries = spline_track_array(clip.spline_tracks, i);
        scene_spline_tracks.insert(scene_spline_tracks.end(), entries.begin(), entries.end());
        const auto scalar_entries = float_track_array(clip.float_tracks, i);
        scene_float_tracks.insert(scene_float_tracks.end(), scalar_entries.begin(), scalar_entries.end());
        const auto bool_entries = bool_track_array(clip.bool_tracks, i);
        scene_bool_tracks.insert(scene_bool_tracks.end(), bool_entries.begin(), bool_entries.end());
        const auto point3_entries = point3_track_array(clip.point3_tracks, i);
        scene_point3_tracks.insert(scene_point3_tracks.end(), point3_entries.begin(), point3_entries.end());
        const auto spline_float_entries = spline_float_track_array(clip.spline_float_tracks, i);
        scene_spline_float_tracks.insert(scene_spline_float_tracks.end(), spline_float_entries.begin(),
                                         spline_float_entries.end());
        const auto spline_point3_entries = spline_point3_track_array(clip.spline_point3_tracks, i);
        scene_spline_point3_tracks.insert(scene_spline_point3_tracks.end(), spline_point3_entries.begin(),
                                          spline_point3_entries.end());
    }
    scene_extras["spline_tracks"] = tinygltf::Value(scene_spline_tracks);
    scene_extras["float_tracks"] = tinygltf::Value(scene_float_tracks);
    scene_extras["bool_tracks"] = tinygltf::Value(scene_bool_tracks);
    scene_extras["point3_tracks"] = tinygltf::Value(scene_point3_tracks);
    scene_extras["spline_float_tracks"] = tinygltf::Value(scene_spline_float_tracks);
    scene_extras["spline_point3_tracks"] = tinygltf::Value(scene_spline_point3_tracks);
    scene_extras["transform_interpolators"] = tinygltf::Value(
        transform_interpolator_array(info.animations, info.animations.empty() ? &legacy_clip : nullptr));
    m.scenes[0].extras = tinygltf::Value(scene_extras);
    std::map<std::string, int> nodes_by_target;
    for (size_t animation_index = 0; animation_index < animation_count; ++animation_index) {
        const KFAnimation& clip = animations ? (*animations)[animation_index] : legacy_clip;
        tinygltf::Animation anim;
        anim.name = clip.name.empty() ? "Animation" : clip.name;
        for (const auto& ch:clip.channels) {
        int ni = 0;
        const auto found_node = nodes_by_target.find(ch.target_name);
        if (found_node != nodes_by_target.end()) ni = found_node->second;
        else {
            tinygltf::Node node; node.name=ch.target_name; ni=static_cast<int>(m.nodes.size());
            m.nodes.push_back(node); m.scenes[0].nodes.push_back(ni);
            nodes_by_target.emplace(ch.target_name, ni);
        }
        auto add_channel=[&](const std::vector<float>& times,const std::vector<float>& vals,int accessor_type,const char* path,uint32_t interpolation=1){
            if(times.empty()) return;
            int ti=add_scalar_accessor(m,times);
            int vi= accessor_type==3 ? add_vec3_accessor(m,vals) : add_vec4_accessor(m,vals);
            tinygltf::AnimationSampler s; s.input=ti; s.output=vi;
            s.interpolation=interpolation==5?"STEP":(interpolation==2||interpolation==3?"CUBICSPLINE":"LINEAR");
            int si=anim.samplers.size(); anim.samplers.push_back(s);
            tinygltf::AnimationChannel c; c.sampler=si; c.target_node=ni; c.target_path=path; anim.channels.push_back(c);
        };
        auto append_vec3_keys=[&](const auto& keys,uint32_t mode,std::vector<float>& times,
                                  std::vector<float>& values) {
            times.clear(); values.clear();
            const bool cubic=mode==2 || mode==3;
            for(size_t i=0;i<keys.size();++i) {
                const auto& key=keys[i];
                times.push_back(key.time);
                const float value[3]={key.x,key.y,key.z};
                float incoming[3]={0,0,0}, outgoing[3]={0,0,0};
                if(mode==2) {
                    for(int c=0;c<3;++c) { incoming[c]=key.backward[c]; outgoing[c]=key.forward[c]; }
                } else if(mode==3 && keys.size()>1) {
                    const size_t previous=i==0?i:i-1;
                    const size_t next=i+1==keys.size()?i:i+1;
                    const float dt_previous=i==0?0.0f:key.time-keys[previous].time;
                    const float dt_next=i+1==keys.size()?0.0f:keys[next].time-key.time;
                    const float tension=key.tension, bias=key.bias, continuity=key.continuity;
                    for(int c=0;c<3;++c) {
                        const float prior_value=c==0?keys[previous].x:(c==1?keys[previous].y:keys[previous].z);
                        const float next_value=c==0?keys[next].x:(c==1?keys[next].y:keys[next].z);
                        float before=dt_previous>1.0e-8f?(value[c]-prior_value)/dt_previous:0.0f;
                        float after=dt_next>1.0e-8f?(next_value-value[c])/dt_next:before;
                        if (i == 0) before = after;
                        if (i + 1 == keys.size()) after = before;
                        incoming[c]=0.5f*(1.0f-tension)*((1.0f-continuity)*(1.0f+bias)*before+
                                                           (1.0f+continuity)*(1.0f-bias)*after);
                        outgoing[c]=0.5f*(1.0f-tension)*((1.0f+continuity)*(1.0f+bias)*before+
                                                           (1.0f-continuity)*(1.0f-bias)*after);
                    }
                }
                if(cubic) values.insert(values.end(),{incoming[0],incoming[1],incoming[2],
                    value[0],value[1],value[2],outgoing[0],outgoing[1],outgoing[2]});
                else values.insert(values.end(),{value[0],value[1],value[2]});
            }
        };
        auto append_scale_keys=[&](const auto& keys,uint32_t mode,std::vector<float>& times,
                                   std::vector<float>& values) {
            times.clear(); values.clear();
            const bool cubic=mode==2 || mode==3;
            for(size_t i=0;i<keys.size();++i) {
                const auto& key=keys[i];
                times.push_back(key.time);
                float incoming=0.0f, outgoing=0.0f;
                if(mode==2) { incoming=key.backward; outgoing=key.forward; }
                else if(mode==3 && keys.size()>1) {
                    const size_t previous=i==0?i:i-1;
                    const size_t next=i+1==keys.size()?i:i+1;
                    const float dt_previous=i==0?0.0f:key.time-keys[previous].time;
                    const float dt_next=i+1==keys.size()?0.0f:keys[next].time-key.time;
                    float before=dt_previous>1.0e-8f?(key.value-keys[previous].value)/dt_previous:0.0f;
                    float after=dt_next>1.0e-8f?(keys[next].value-key.value)/dt_next:before;
                    if (i == 0) before = after;
                    if (i + 1 == keys.size()) after = before;
                    incoming=0.5f*(1.0f-key.tension)*((1.0f-key.continuity)*(1.0f+key.bias)*before+
                                                       (1.0f+key.continuity)*(1.0f-key.bias)*after);
                    outgoing=0.5f*(1.0f-key.tension)*((1.0f+key.continuity)*(1.0f+key.bias)*before+
                                                       (1.0f-key.continuity)*(1.0f-key.bias)*after);
                }
                if(cubic) values.insert(values.end(),{incoming,incoming,incoming,
                    key.value,key.value,key.value,outgoing,outgoing,outgoing});
                else values.insert(values.end(),{key.value,key.value,key.value});
            }
        };
        std::vector<float> t,v;
        append_vec3_keys(ch.translations,ch.translation_interpolation,t,v);
        add_channel(t,v,3,"translation",ch.translation_interpolation); t.clear();v.clear();
        for(const auto& k:ch.rotations){t.push_back(k.time);v.insert(v.end(),{k.x,k.y,k.z,k.w});}
        add_channel(t,v,4,"rotation",ch.rotation_interpolation); t.clear();v.clear();
        append_scale_keys(ch.scales,ch.scale_interpolation,t,v);
        add_channel(t,v,3,"scale",ch.scale_interpolation);
    }
    tinygltf::Value::Object extras;
    extras["source_type"] = tinygltf::Value("KF");
    extras["format_family"] = tinygltf::Value(info.format_family);
    extras["unsupported_channel_count"] = tinygltf::Value(static_cast<int>(clip.unsupported_channel_count));
    tinygltf::Value::Array unsupported_reasons;
    for (const auto& [reason, count] : clip.unsupported_channel_reasons) {
        tinygltf::Value::Object entry;
        entry["reason"] = tinygltf::Value(reason);
        entry["count"] = tinygltf::Value(static_cast<int>(count));
        unsupported_reasons.emplace_back(entry);
    }
    extras["unsupported_channel_reasons"] = tinygltf::Value(unsupported_reasons);
    extras["start_time"] = tinygltf::Value(clip.start_time);
    extras["stop_time"] = tinygltf::Value(clip.stop_time);
    tinygltf::Value::Array keys;
    for (const auto& k : clip.text_keys) {
        tinygltf::Value::Object o;
        o["time"] = tinygltf::Value(k.time);
        o["text"] = tinygltf::Value(k.text);
        keys.emplace_back(o);
    }
    extras["text_keys"] = tinygltf::Value(keys);
    anim.extras = tinygltf::Value(extras);
    m.animations.push_back(std::move(anim));
    }
    tinygltf::TinyGLTF writer;
    const bool ok=writer.WriteGltfSceneToFile(&m,output_path,true,true,true,false);
    if(!ok){last_error_="failed writing glTF animation: "+output_path; return false;}
    return true;
}

bool KFConverter::convert_to_file(const std::vector<uint8_t>& data,const std::string& output_path){KFInfo info;if(!parse(data,info))return false;return to_gltf(info,output_path);}
bool KFConverter::convert_to_file(const std::string& path,const std::string& output_path){KFInfo info;if(!parse(path,info))return false;return to_gltf(info,output_path);}

} // namespace sunder
