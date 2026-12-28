/**
 * @file sunder/src/kf_tes4plus.cpp
 * @brief Version-driven KF sequence and transform-track decoding for TES4+ NIF families.
 */
#include "kf_converter_internal.hpp"

#include "sunder/nif_document.hpp"
#include "sunder/nif_scene.hpp"
#include "sunder/nif_structs.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace sunder {
namespace {
constexpr uint32_t MAX_KF_KEYS = 1u << 20;
constexpr uint32_t V_10_1_0_103 = 0x0A010067u;
constexpr uint32_t V_10_1_0_104 = 0x0A010068u;
constexpr uint32_t V_10_1_0_106 = 0x0A01006Au;
constexpr uint32_t V_10_1_0_110 = 0x0A01006Eu;
constexpr uint32_t V_10_1_0_113 = 0x0A010071u;
constexpr uint32_t V_10_4_0_1 = 0x0A040001u;

struct SequenceTrack {
    int32_t interpolator = -1;
    std::string target_name;
    uint32_t target_name_offset = UINT32_MAX;
};

bool read_float_keys(nif::Reader& reader, std::vector<KFKeyFloat>& keys,
                     uint32_t& interpolation, std::string& error) {
    uint32_t count = 0;
    if (!reader.u32(count) || count > MAX_KF_KEYS) {
        error = reader.error().empty() ? "invalid KF float-key count" : reader.error();
        return false;
    }
    keys.clear();
    keys.reserve(count);
    if (count == 0) return true;
    if (!reader.u32(interpolation) || ((interpolation < 1 || interpolation > 3) && interpolation != 5)) {
        error = reader.error().empty()
            ? "invalid KF float-key interpolation " + std::to_string(interpolation)
            : reader.error();
        return false;
    }
    for (uint32_t i = 0; i < count; ++i) {
        KFKeyFloat key;
        if (!reader.f32(key.time) || !reader.f32(key.value)) { error = reader.error(); return false; }
        if (!std::isfinite(key.time) || !std::isfinite(key.value)) {
            error = "non-finite KF float key";
            return false;
        }
        if (interpolation == 2 && (!reader.f32(key.forward) || !reader.f32(key.backward))) {
            error = reader.error(); return false;
        }
        if (interpolation == 3 && (!reader.f32(key.tension) || !reader.f32(key.bias) ||
                                   !reader.f32(key.continuity))) {
            error = reader.error(); return false;
        }
        if (!std::isfinite(key.forward) || !std::isfinite(key.backward) ||
            !std::isfinite(key.tension) || !std::isfinite(key.bias) ||
            !std::isfinite(key.continuity)) {
            error = "non-finite KF float interpolation data";
            return false;
        }
        keys.push_back(key);
    }
    return true;
}

bool read_vec3_keys(nif::Reader& reader, std::vector<KFKeyVec3>& keys,
                    uint32_t& interpolation, std::string& error) {
    uint32_t count = 0;
    if (!reader.u32(count) || count > MAX_KF_KEYS) {
        error = reader.error().empty() ? "invalid KF vector-key count" : reader.error();
        return false;
    }
    keys.clear();
    keys.reserve(count);
    if (count == 0) return true;
    if (!reader.u32(interpolation) || ((interpolation < 1 || interpolation > 3) && interpolation != 5)) {
        error = reader.error().empty()
            ? "invalid KF vector-key interpolation " + std::to_string(interpolation)
            : reader.error();
        return false;
    }
    for (uint32_t i = 0; i < count; ++i) {
        KFKeyVec3 key;
        if (!reader.f32(key.time) || !reader.f32(key.x) || !reader.f32(key.y) || !reader.f32(key.z)) {
            error = reader.error(); return false;
        }
        if (!std::isfinite(key.time) || !std::isfinite(key.x) || !std::isfinite(key.y) || !std::isfinite(key.z)) {
            error = "non-finite KF vector key";
            return false;
        }
        if (interpolation == 2) {
            for (float& value : key.forward) if (!reader.f32(value)) { error = reader.error(); return false; }
            for (float& value : key.backward) if (!reader.f32(value)) { error = reader.error(); return false; }
        }
        if (interpolation == 3 && (!reader.f32(key.tension) || !reader.f32(key.bias) ||
                                   !reader.f32(key.continuity))) {
            error = reader.error(); return false;
        }
        for (const float value : key.forward) if (!std::isfinite(value)) {
            error = "non-finite KF vector forward tangent"; return false;
        }
        for (const float value : key.backward) if (!std::isfinite(value)) {
            error = "non-finite KF vector backward tangent"; return false;
        }
        if (!std::isfinite(key.tension) || !std::isfinite(key.bias) ||
            !std::isfinite(key.continuity)) {
            error = "non-finite KF vector interpolation data"; return false;
        }
        keys.push_back(key);
    }
    return true;
}

std::vector<float> union_times(const std::array<std::vector<KFKeyFloat>, 3>& axes) {
    std::set<float> time_set;
    for (const auto& axis : axes) for (const auto& key : axis) time_set.insert(key.time);
    return {time_set.begin(), time_set.end()};
}

void record_unsupported_channel(KFInfo& info, std::string reason) {
    ++info.unsupported_channel_count;
    const auto existing = std::find_if(info.unsupported_channel_reasons.begin(),
        info.unsupported_channel_reasons.end(), [&](const auto& entry) {
            return entry.first == reason;
        });
    if (existing != info.unsupported_channel_reasons.end()) {
        ++existing->second;
    } else {
        info.unsupported_channel_reasons.emplace_back(std::move(reason), 1u);
    }
}

constexpr uint32_t MAX_KF_CONTROL_POINTS = 1u << 22;

bool read_spline_control_data(nif::Document& document, int32_t data_ref, int32_t basis_ref,
                              uint32_t& control_point_count, std::vector<float>& float_points,
                              std::vector<int16_t>& compact_points, std::string& error) {
    if (data_ref < 0 || basis_ref < 0 ||
        static_cast<size_t>(data_ref) >= document.blocks().size() ||
        static_cast<size_t>(basis_ref) >= document.blocks().size()) {
        error = "invalid B-spline data or basis reference (data=" + std::to_string(data_ref) +
            ", basis=" + std::to_string(basis_ref) + ")";
        return false;
    }
    const auto& basis_block = document.blocks()[static_cast<size_t>(basis_ref)];
    if (basis_block.type != "NiBSplineBasisData") {
        error = "B-spline basis reference targets " + basis_block.type;
        return false;
    }
    auto basis_reader = document.reader(basis_block.data_offset, basis_block.data_size);
    if (!basis_reader.u32(control_point_count) || control_point_count > MAX_KF_CONTROL_POINTS) {
        error = basis_reader.error().empty() ? "invalid B-spline control-point count" : basis_reader.error();
        return false;
    }

    const auto& data_block = document.blocks()[static_cast<size_t>(data_ref)];
    if (data_block.type != "NiBSplineData") {
        error = "B-spline data reference targets " + data_block.type;
        return false;
    }
    auto data_reader = document.reader(data_block.data_offset, data_block.data_size);
    uint32_t float_count = 0;
    if (!data_reader.u32(float_count) || float_count > MAX_KF_CONTROL_POINTS * 4u ||
        float_count > data_reader.remaining() / sizeof(float)) {
        error = data_reader.error().empty() ? "invalid B-spline float-control count" : data_reader.error();
        return false;
    }
    float_points.clear();
    float_points.reserve(float_count);
    for (uint32_t i = 0; i < float_count; ++i) {
        float value = 0.0f;
        if (!data_reader.f32(value) || !std::isfinite(value)) {
            error = data_reader.error().empty() ? "non-finite B-spline float control point" : data_reader.error();
            return false;
        }
        float_points.push_back(value);
    }
    uint32_t compact_count = 0;
    if (!data_reader.u32(compact_count) || compact_count > MAX_KF_CONTROL_POINTS * 4u ||
        compact_count > data_reader.remaining() / sizeof(int16_t)) {
        error = data_reader.error().empty() ? "invalid B-spline compact-control count" : data_reader.error();
        return false;
    }
    compact_points.clear();
    compact_points.reserve(compact_count);
    for (uint32_t i = 0; i < compact_count; ++i) {
        int16_t value = 0;
        if (!data_reader.i16(value)) { error = data_reader.error(); return false; }
        compact_points.push_back(value);
    }
    return true;
}

bool copy_spline_points(uint32_t handle, uint32_t point_count, size_t tuple_size,
                        const std::vector<float>& float_points,
                        const std::vector<int16_t>& compact_points,
                        bool compact, float bias, float half_range,
                        std::vector<float>& output, std::string& error) {
    output.clear();
    if (handle == 0xffffu || handle == 0xffffffffu) return true;
    const size_t points_size = static_cast<size_t>(point_count);
    if (tuple_size != 0 && points_size > std::numeric_limits<size_t>::max() / tuple_size) {
        error = "B-spline control-point range overflow";
        return false;
    }
    const size_t value_count = points_size * tuple_size;
    const size_t begin = static_cast<size_t>(handle);
    const size_t end = begin + value_count;
    if (end < begin) { error = "B-spline control-point range overflow"; return false; }
    const size_t available = compact ? compact_points.size() : float_points.size();
    if (end > available) {
        error = "B-spline control-point handle exceeds its source array";
        return false;
    }
    if (compact && (!std::isfinite(bias) || !std::isfinite(half_range))) {
        error = "non-finite B-spline compact scale";
        return false;
    }
    output.reserve(value_count);
    for (size_t i = begin; i < end; ++i) {
        const float value = compact
            ? bias + static_cast<float>(compact_points[i]) * half_range / 32767.0f
            : float_points[i];
        if (!std::isfinite(value)) { error = "non-finite decoded B-spline control point"; return false; }
        output.push_back(value);
    }
    return true;
}

bool parse_spline_transform(nif::Document& document, uint32_t block_index,
                            std::string target_name, KFSplineTrack& track,
                            std::string& error) {
    const auto& block = document.blocks()[block_index];
    track.target_name = std::move(target_name);
    track.interpolator_type = block.type;
    track.compact_control_points = block.type == "NiBSplineCompTransformInterpolator";
    auto reader = document.reader(block.data_offset, block.data_size);
    nif::Vector3 translation;
    nif::Quaternion rotation;
    int32_t spline_ref = -1, basis_ref = -1;
    if (!reader.f32(track.start_time) || !reader.f32(track.stop_time) ||
        !reader.i32(spline_ref) || !reader.i32(basis_ref) ||
        !reader.vec3(translation) || !reader.quaternion(rotation) || !reader.f32(track.base_scale)) {
        error = reader.error();
        return false;
    }
    if (document.version() <= 0x0A01006Du) {
        bool valid = false;
        for (int i = 0; i < 3; ++i) if (!reader.boolean(valid, false)) {
            error = reader.error();
            return false;
        }
    }
    if (!reader.u32(track.translation_handle) || !reader.u32(track.rotation_handle) ||
        !reader.u32(track.scale_handle)) {
        error = reader.error();
        return false;
    }
    float translation_bias = 0.0f, translation_range = 1.0f;
    float rotation_bias = 0.0f, rotation_range = 1.0f;
    float scale_bias = 0.0f, scale_range = 1.0f;
    if (track.compact_control_points &&
        (!reader.f32(translation_bias) || !reader.f32(translation_range) ||
         !reader.f32(rotation_bias) || !reader.f32(rotation_range) ||
         !reader.f32(scale_bias) || !reader.f32(scale_range))) {
        error = reader.error();
        return false;
    }
    if (!std::isfinite(track.start_time) || !std::isfinite(track.stop_time) ||
        !std::isfinite(track.base_scale) || !std::isfinite(translation.x) ||
        !std::isfinite(translation.y) || !std::isfinite(translation.z) ||
        !std::isfinite(rotation.w) || !std::isfinite(rotation.x) ||
        !std::isfinite(rotation.y) || !std::isfinite(rotation.z)) {
        error = "non-finite B-spline transform base value";
        return false;
    }
    track.base_translation = {translation.x, translation.y, translation.z};
    track.base_rotation_wxyz = {rotation.w, rotation.x, rotation.y, rotation.z};

    if (spline_ref < -1 || basis_ref < -1 ||
        (spline_ref >= 0 && static_cast<size_t>(spline_ref) >= document.blocks().size()) ||
        (basis_ref >= 0 && static_cast<size_t>(basis_ref) >= document.blocks().size())) {
        error = "out-of-range B-spline data or basis reference";
        return false;
    }
    track.spline_data_block = spline_ref;
    track.basis_data_block = basis_ref;
    if (spline_ref >= 0 && document.blocks()[static_cast<size_t>(spline_ref)].type != "NiBSplineData") {
        error = "B-spline data reference targets " + document.blocks()[static_cast<size_t>(spline_ref)].type;
        return false;
    }
    if (basis_ref >= 0 && document.blocks()[static_cast<size_t>(basis_ref)].type != "NiBSplineBasisData") {
        error = "B-spline basis reference targets " + document.blocks()[static_cast<size_t>(basis_ref)].type;
        return false;
    }
    if (spline_ref == -1 || basis_ref == -1) {
        track.missing_spline_data_reference = spline_ref == -1 && basis_ref >= 0;
        track.missing_basis_data_reference = basis_ref == -1 && spline_ref >= 0;
        return true;
    }
    std::vector<float> float_points;
    std::vector<int16_t> compact_points;
    if (!read_spline_control_data(document, spline_ref, basis_ref, track.control_point_count,
                                  float_points, compact_points, error)) return false;
    return copy_spline_points(track.translation_handle, track.control_point_count, 3,
                              float_points, compact_points, track.compact_control_points,
                              translation_bias, translation_range, track.translation_control_points, error) &&
           copy_spline_points(track.rotation_handle, track.control_point_count, 4,
                              float_points, compact_points, track.compact_control_points,
                              rotation_bias, rotation_range, track.rotation_control_points, error) &&
           copy_spline_points(track.scale_handle, track.control_point_count, 1,
                              float_points, compact_points, track.compact_control_points,
                              scale_bias, scale_range, track.scale_control_points, error);
}

bool parse_spline_float(nif::Document& document, uint32_t block_index,
                        std::string target_name, KFSplineFloatTrack& track,
                        std::string& error) {
    const auto& block = document.blocks()[block_index];
    track.target_name = std::move(target_name);
    track.interpolator_type = block.type;
    auto reader = document.reader(block.data_offset, block.data_size);
    int32_t spline_ref = -1, basis_ref = -1;
    if (!reader.f32(track.start_time) || !reader.f32(track.stop_time) ||
        !reader.i32(spline_ref) || !reader.i32(basis_ref) || !reader.f32(track.base_value) ||
        !reader.u32(track.data_offset) || !reader.f32(track.bias) || !reader.f32(track.multiplier)) {
        error = reader.error();
        return false;
    }
    if (!std::isfinite(track.start_time) || !std::isfinite(track.stop_time) ||
        !std::isfinite(track.base_value) || !std::isfinite(track.bias) ||
        !std::isfinite(track.multiplier)) {
        error = "non-finite KF B-spline float interpolator value";
        return false;
    }
    if (spline_ref < -1 || basis_ref < -1 ||
        (spline_ref >= 0 && static_cast<size_t>(spline_ref) >= document.blocks().size()) ||
        (basis_ref >= 0 && static_cast<size_t>(basis_ref) >= document.blocks().size())) {
        error = "out-of-range B-spline float data or basis reference";
        return false;
    }
    track.spline_data_block = spline_ref;
    track.basis_data_block = basis_ref;
    if (spline_ref >= 0 && document.blocks()[static_cast<size_t>(spline_ref)].type != "NiBSplineData") {
        error = "B-spline float data reference targets " + document.blocks()[static_cast<size_t>(spline_ref)].type;
        return false;
    }
    if (basis_ref >= 0 && document.blocks()[static_cast<size_t>(basis_ref)].type != "NiBSplineBasisData") {
        error = "B-spline float basis reference targets " + document.blocks()[static_cast<size_t>(basis_ref)].type;
        return false;
    }
    if (spline_ref == -1 || basis_ref == -1) {
        track.missing_spline_data_reference = spline_ref == -1 && basis_ref >= 0;
        track.missing_basis_data_reference = basis_ref == -1 && spline_ref >= 0;
        return true;
    }
    std::vector<float> float_points;
    std::vector<int16_t> compact_points;
    if (!read_spline_control_data(document, spline_ref, basis_ref, track.control_point_count,
                                  float_points, compact_points, error)) return false;
    return copy_spline_points(track.data_offset, track.control_point_count, 1,
                              float_points, compact_points, true, track.bias, track.multiplier,
                              track.control_points, error);
}

bool parse_spline_point3(nif::Document& document, uint32_t block_index,
                         std::string target_name, KFSplinePoint3Track& track,
                         std::string& error) {
    const auto& block = document.blocks()[block_index];
    track.target_name = std::move(target_name);
    track.interpolator_type = block.type;
    auto reader = document.reader(block.data_offset, block.data_size);
    int32_t spline_ref = -1, basis_ref = -1;
    if (!reader.f32(track.start_time) || !reader.f32(track.stop_time) ||
        !reader.i32(spline_ref) || !reader.i32(basis_ref) ||
        !reader.f32(track.base_value[0]) || !reader.f32(track.base_value[1]) ||
        !reader.f32(track.base_value[2]) || !reader.u32(track.data_offset) ||
        !reader.f32(track.bias) || !reader.f32(track.multiplier)) {
        error = reader.error();
        return false;
    }
    if (!std::isfinite(track.start_time) || !std::isfinite(track.stop_time) ||
        !std::isfinite(track.base_value[0]) || !std::isfinite(track.base_value[1]) ||
        !std::isfinite(track.base_value[2]) || !std::isfinite(track.bias) ||
        !std::isfinite(track.multiplier)) {
        error = "non-finite KF B-spline point3 interpolator value";
        return false;
    }
    if (spline_ref < -1 || basis_ref < -1 ||
        (spline_ref >= 0 && static_cast<size_t>(spline_ref) >= document.blocks().size()) ||
        (basis_ref >= 0 && static_cast<size_t>(basis_ref) >= document.blocks().size())) {
        error = "out-of-range B-spline point3 data or basis reference";
        return false;
    }
    track.spline_data_block = spline_ref;
    track.basis_data_block = basis_ref;
    if (spline_ref >= 0 && document.blocks()[static_cast<size_t>(spline_ref)].type != "NiBSplineData") {
        error = "B-spline point3 data reference targets " + document.blocks()[static_cast<size_t>(spline_ref)].type;
        return false;
    }
    if (basis_ref >= 0 && document.blocks()[static_cast<size_t>(basis_ref)].type != "NiBSplineBasisData") {
        error = "B-spline point3 basis reference targets " + document.blocks()[static_cast<size_t>(basis_ref)].type;
        return false;
    }
    if (spline_ref == -1 || basis_ref == -1) {
        track.missing_spline_data_reference = spline_ref == -1 && basis_ref >= 0;
        track.missing_basis_data_reference = basis_ref == -1 && spline_ref >= 0;
        return true;
    }
    std::vector<float> float_points;
    std::vector<int16_t> compact_points;
    if (!read_spline_control_data(document, spline_ref, basis_ref, track.control_point_count,
                                  float_points, compact_points, error)) return false;
    return copy_spline_points(track.data_offset, track.control_point_count, 3,
                              float_points, compact_points, true, track.bias, track.multiplier,
                              track.control_points, error);
}

bool parse_float_interpolator(nif::Document& document, uint32_t block_index,
                              std::string target_name, KFFloatTrack& track,
                              std::string& error) {
    const auto& block = document.blocks()[block_index];
    track.target_name = std::move(target_name);
    track.interpolator_type = block.type;
    auto reader = document.reader(block.data_offset, block.data_size);
    int32_t data_ref = -1;
    if (!reader.f32(track.base_value) || !reader.i32(data_ref)) {
        error = reader.error();
        return false;
    }
    if (!std::isfinite(track.base_value)) {
        error = "non-finite KF float-interpolator base value";
        return false;
    }
    if (data_ref == -1) return true;
    if (data_ref < 0 || static_cast<size_t>(data_ref) >= document.blocks().size()) {
        error = "invalid KF float-data reference";
        return false;
    }
    const auto& data_block = document.blocks()[static_cast<size_t>(data_ref)];
    if (data_block.type != "NiFloatData") {
        error = "KF float-data reference targets " + data_block.type;
        return false;
    }
    auto data_reader = document.reader(data_block.data_offset, data_block.data_size);
    return read_float_keys(data_reader, track.keys, track.interpolation, error);
}

bool parse_point3_interpolator(nif::Document& document, uint32_t block_index,
                               std::string target_name, KFPoint3Track& track,
                               std::string& error) {
    const auto& block = document.blocks()[block_index];
    track.target_name = std::move(target_name);
    track.interpolator_type = block.type;
    auto reader = document.reader(block.data_offset, block.data_size);
    nif::Vector3 base;
    int32_t data_ref = -1;
    if (!reader.vec3(base) || !reader.i32(data_ref)) {
        error = reader.error();
        return false;
    }
    if (!std::isfinite(base.x) || !std::isfinite(base.y) || !std::isfinite(base.z)) {
        error = "non-finite KF point-interpolator base value";
        return false;
    }
    track.base_value = {base.x, base.y, base.z};
    if (data_ref == -1) return true;
    if (data_ref < 0 || static_cast<size_t>(data_ref) >= document.blocks().size()) {
        error = "invalid KF point-data reference";
        return false;
    }
    const auto& data_block = document.blocks()[static_cast<size_t>(data_ref)];
    if (data_block.type != "NiPosData") {
        error = "KF point-data reference targets " + data_block.type;
        return false;
    }
    auto data_reader = document.reader(data_block.data_offset, data_block.data_size);
    return read_vec3_keys(data_reader, track.keys, track.interpolation, error);
}

bool parse_bool_interpolator(nif::Document& document, uint32_t block_index,
                             std::string target_name, KFBoolTrack& track,
                             std::string& error) {
    const auto& block = document.blocks()[block_index];
    track.target_name = std::move(target_name);
    track.interpolator_type = block.type;
    auto reader = document.reader(block.data_offset, block.data_size);
    int32_t data_ref = -1;
    if (!reader.boolean(track.base_value, document.version() < 0x04010001u) ||
        !reader.i32(data_ref)) {
        error = reader.error();
        return false;
    }
    if (data_ref == -1) return true;
    if (data_ref < 0 || static_cast<size_t>(data_ref) >= document.blocks().size()) {
        error = "invalid KF boolean-data reference";
        return false;
    }
    const auto& data_block = document.blocks()[static_cast<size_t>(data_ref)];
    if (data_block.type != "NiBoolData") {
        error = "KF boolean-data reference targets " + data_block.type;
        return false;
    }
    auto data_reader = document.reader(data_block.data_offset, data_block.data_size);
    uint32_t count = 0;
    if (!data_reader.u32(count) || count > MAX_KF_KEYS) {
        error = data_reader.error().empty() ? "invalid KF boolean-key count" : data_reader.error();
        return false;
    }
    if (count == 0) return true;
    if (!data_reader.u32(track.interpolation) ||
        (track.interpolation != 1 && track.interpolation != 5)) {
        error = data_reader.error().empty() ? "invalid KF boolean interpolation" : data_reader.error();
        return false;
    }
    track.keys.clear();
    track.keys.reserve(count);
    for (uint32_t i = 0; i < count; ++i) {
        KFBoolKey key;
        uint8_t value = 0;
        if (!data_reader.f32(key.time) || !data_reader.u8(value)) {
            error = data_reader.error();
            return false;
        }
        if (!std::isfinite(key.time)) {
            error = "non-finite KF boolean-key time";
            return false;
        }
        key.value = value != 0;
        track.keys.push_back(key);
    }
    return true;
}

float sample_keys(const std::vector<KFKeyFloat>& keys, uint32_t interpolation, float time) {
    if (keys.empty()) return 0.0f;
    if (keys.size() == 1 || time <= keys.front().time) return keys.front().value;
    if (time >= keys.back().time) return keys.back().value;
    for (size_t i = 1; i < keys.size(); ++i) {
        if (time <= keys[i].time) {
            const auto& a = keys[i - 1];
            const auto& b = keys[i];
            if (interpolation == 5) return time < b.time ? a.value : b.value;
            const float delta = b.time - a.time;
            const float amount = delta > 1e-8f ? (time - a.time) / delta : 0.0f;
            return a.value + (b.value - a.value) * amount;
        }
    }
    return keys.back().value;
}

KFKeyQuat euler_to_quat(float x, float y, float z, float time) {
    const float cx = std::cos(x * 0.5f), sx = std::sin(x * 0.5f);
    const float cy = std::cos(y * 0.5f), sy = std::sin(y * 0.5f);
    const float cz = std::cos(z * 0.5f), sz = std::sin(z * 0.5f);
    KFKeyQuat value;
    value.time = time;
    value.w = cx * cy * cz + sx * sy * sz;
    value.x = sx * cy * cz - cx * sy * sz;
    value.y = cx * sy * cz + sx * cy * sz;
    value.z = cx * cy * sz - sx * sy * cz;
    return value;
}

bool read_transform_data(nif::Document& document, uint32_t block_index,
                         KFChannel& channel, std::string& error) {
    const auto& block = document.blocks()[block_index];
    auto reader = document.reader(block.data_offset, block.data_size);
    uint32_t rotation_count = 0;
    if (!reader.u32(rotation_count) || rotation_count > MAX_KF_KEYS) {
        error = reader.error().empty() ? "invalid KF rotation-key count" : reader.error();
        return false;
    }
    if (rotation_count != 0) {
        uint32_t rotation_type = 0;
        if (!reader.u32(rotation_type) || rotation_type < 1 || rotation_type > 5) {
            error = reader.error().empty()
                ? "invalid KF rotation interpolation " + std::to_string(rotation_type)
                : reader.error();
            return false;
        }
        if (rotation_type == 4) {
            std::array<std::vector<KFKeyFloat>, 3> axes;
            std::array<uint32_t, 3> axis_modes{1, 1, 1};
            for (size_t axis_index = 0; axis_index < axes.size(); ++axis_index) {
                if (!read_float_keys(reader, axes[axis_index], axis_modes[axis_index], error)) return false;
            }
            const bool all_constant = std::all_of(axis_modes.begin(), axis_modes.end(),
                [](uint32_t mode) { return mode == 5; });
            channel.rotation_interpolation = all_constant ? 5 : 1;
            for (const float time : union_times(axes)) {
                channel.rotations.push_back(euler_to_quat(
                    sample_keys(axes[0], axis_modes[0], time),
                    sample_keys(axes[1], axis_modes[1], time),
                    sample_keys(axes[2], axis_modes[2], time), time));
            }
        } else {
            channel.rotation_interpolation = rotation_type;
            channel.rotations.reserve(rotation_count);
            for (uint32_t i = 0; i < rotation_count; ++i) {
                KFKeyQuat key;
                nif::Quaternion quaternion;
                if (!reader.f32(key.time) || !reader.quaternion(quaternion)) {
                    error = reader.error(); return false;
                }
                if (!std::isfinite(key.time)) { error = "non-finite KF rotation key"; return false; }
                key.w = quaternion.w; key.x = quaternion.x; key.y = quaternion.y; key.z = quaternion.z;
                if (rotation_type == 3 && !reader.skip(3u * sizeof(float))) { error = reader.error(); return false; }
                channel.rotations.push_back(key);
            }
        }
    }
    return read_vec3_keys(reader, channel.translations, channel.translation_interpolation, error) &&
           read_float_keys(reader, channel.scales, channel.scale_interpolation, error);
}

bool resolve_palette_name(const std::string& palette, uint32_t offset, std::string& value) {
    if (offset >= palette.size()) return false;
    const size_t end = palette.find('\0', offset);
    if (end == std::string::npos) return false;
    value.assign(palette, offset, end - offset);
    return true;
}

bool read_text_keys(nif::Document& document, int32_t block_index,
                    std::vector<KFTextKey>& text_keys, std::string& error) {
    if (block_index < 0 || static_cast<size_t>(block_index) >= document.blocks().size()) return true;
    const auto& block = document.blocks()[static_cast<size_t>(block_index)];
    if (block.type != "NiTextKeyExtraData") return true;
    auto reader = document.reader(block.data_offset, block.data_size);
    std::string name;
    uint32_t count = 0;
    if (!document.read_string(reader, name, error) || !reader.u32(count) || count > MAX_KF_KEYS) {
        if (error.empty()) error = reader.error().empty() ? "invalid KF text-key count" : reader.error();
        return false;
    }
    text_keys.clear();
    text_keys.reserve(count);
    for (uint32_t i = 0; i < count; ++i) {
        KFTextKey key;
        if (!reader.f32(key.time) || !document.read_string(reader, key.text, error)) {
            if (error.empty()) error = reader.error();
            return false;
        }
        if (!std::isfinite(key.time)) { error = "non-finite KF text-key time"; return false; }
        text_keys.push_back(std::move(key));
    }
    return true;
}

bool parse_sequence(nif::Document& document, uint32_t sequence_index,
                    KFInfo& info, std::vector<SequenceTrack>& tracks,
                    int32_t& text_key_ref, std::string& palette, std::string& error) {
    const auto& block = document.blocks()[sequence_index];
    auto reader = document.reader(block.data_offset, block.data_size);
    const uint32_t version = document.version();
    const uint32_t bs_stream = document.user_version_2();
    int32_t sequence_palette_ref = -1;
    if (!document.read_string(reader, info.name, error)) return false;

    if (version <= V_10_1_0_103) {
        std::string accumulation_root;
        if (!document.read_string(reader, accumulation_root, error) || !reader.i32(text_key_ref)) {
            if (error.empty()) error = reader.error();
            return false;
        }
    }
    uint32_t track_count = 0;
    if (!reader.u32(track_count) || track_count > MAX_KF_KEYS) {
        error = reader.error().empty() ? "invalid KF controlled-block count" : reader.error();
        return false;
    }
    uint32_t array_grow_by = 1;
    if (version >= V_10_1_0_106 && !reader.u32(array_grow_by)) { error = reader.error(); return false; }
    tracks.clear();
    tracks.reserve(track_count);
    for (uint32_t i = 0; i < track_count; ++i) {
        SequenceTrack track;
        if (version <= V_10_1_0_103) {
            if (!document.read_string(reader, track.target_name, error)) return false;
        }
        if (version >= V_10_1_0_106 && !reader.i32(track.interpolator)) {
            error = reader.error(); return false;
        }
        if (version <= 0x14050000u && !reader.skip(sizeof(int32_t))) { error = reader.error(); return false; }
        if (version >= V_10_1_0_104 && version <= V_10_1_0_110 &&
            !reader.skip(sizeof(int32_t) + sizeof(uint16_t))) { error = reader.error(); return false; }
        if (version >= V_10_1_0_106 && bs_stream != 0 && !reader.skip(sizeof(uint8_t))) {
            error = reader.error(); return false;
        }
        if (version >= V_10_1_0_104 && version <= V_10_1_0_113) {
            for (int name_index = 0; name_index < 5; ++name_index) {
                std::string field;
                if (!document.read_string(reader, field, error)) return false;
                if (name_index == 0) track.target_name = std::move(field);
            }
        } else if (version >= 0x0A020000u && version <= 0x14010000u) {
            int32_t palette_ref = -1;
            if (!reader.i32(palette_ref) || !reader.u32(track.target_name_offset) || !reader.skip(4u * sizeof(uint32_t))) {
                error = reader.error(); return false;
            }
            if (palette_ref >= 0 && static_cast<size_t>(palette_ref) < document.blocks().size() &&
                document.blocks()[static_cast<size_t>(palette_ref)].type == "NiStringPalette") {
                const auto& palette_block = document.blocks()[static_cast<size_t>(palette_ref)];
                auto palette_reader = document.reader(palette_block.data_offset, palette_block.data_size);
                uint32_t stored_length = 0;
                if (!palette_reader.sized_string(palette) || !palette_reader.u32(stored_length)) {
                    error = palette_reader.error().empty() ? "invalid KF string palette" : palette_reader.error();
                    return false;
                }
                if (stored_length != palette.size()) {
                    error = "KF string-palette length mismatch";
                    return false;
                }
            }
        } else if (version >= 0x14010001u) {
            for (int name_index = 0; name_index < 5; ++name_index) {
                std::string field;
                if (!document.read_string(reader, field, error)) return false;
                if (name_index == 0) track.target_name = std::move(field);
            }
        }
        tracks.push_back(std::move(track));
    }

    if (version > V_10_1_0_103) {
        float weight = 1.0f, frequency = 1.0f, phase = 0.0f, start = 0.0f, stop = 0.0f;
        uint32_t cycle_type = 0;
        int32_t manager = -1;
        if (!reader.f32(weight) || !reader.i32(text_key_ref) || !reader.u32(cycle_type) ||
            !reader.f32(frequency) || (version <= V_10_4_0_1 && !reader.f32(phase)) ||
            !reader.f32(start) || !reader.f32(stop)) {
            error = reader.error(); return false;
        }
        if (version == V_10_1_0_106 && !reader.skip(sizeof(uint8_t))) { error = reader.error(); return false; }
        std::string accumulation_root;
        if (!reader.i32(manager) || !document.read_string(reader, accumulation_root, error)) {
            if (error.empty()) error = reader.error();
            return false;
        }
        if (std::isfinite(start) && std::abs(start) < 1.0e20f) info.start_time = start;
        if (std::isfinite(stop) && std::abs(stop) < 1.0e20f) info.stop_time = stop;
        if (version >= 0x14020007u) {
            if (bs_stream >= 24 && bs_stream <= 28) {
                if (!reader.skip(sizeof(int32_t))) { error = reader.error(); return false; }
            } else if (bs_stream > 28) {
                uint16_t note_arrays = 0;
                if (!reader.u16(note_arrays) || note_arrays > 4096 ||
                    !reader.skip(static_cast<size_t>(note_arrays) * sizeof(int32_t))) {
                    error = reader.error().empty() ? "invalid KF animation-note array count" : reader.error();
                    return false;
                }
            }
        }
    }

    if (version >= V_10_1_0_113 && version <= 0x14010000u && !reader.i32(sequence_palette_ref)) {
        error = reader.error();
        return false;
    }
    if (palette.empty() && sequence_palette_ref >= 0 &&
        static_cast<size_t>(sequence_palette_ref) < document.blocks().size() &&
        document.blocks()[static_cast<size_t>(sequence_palette_ref)].type == "NiStringPalette") {
        const auto& palette_block = document.blocks()[static_cast<size_t>(sequence_palette_ref)];
        auto palette_reader = document.reader(palette_block.data_offset, palette_block.data_size);
        uint32_t stored_length = 0;
        if (!palette_reader.sized_string(palette) || !palette_reader.u32(stored_length) || stored_length != palette.size()) {
            error = palette_reader.error().empty() ? "invalid KF sequence string palette" : palette_reader.error();
            return false;
        }
    }

    if (tracks.empty()) {
        error = "KF controller sequence has no controlled blocks";
        return false;
    }
    info.format_family = "TES4+ Gamebryo";
    return true;
}

} // namespace

bool parse_tes4plus_kf(const std::vector<uint8_t>& data, KFInfo& info, std::string& error) {
    nif::Document document;
    if (!document.parse(data, error)) {
        error = "invalid TES4+ KF NIF document: " + error;
        return false;
    }
    if (document.version() < 0x0A000000u) {
        error = "KF is not a TES4+ Gamebryo version";
        return false;
    }
    nif::Scene scene;
    if (!scene.parse(document, error)) {
        error = "invalid TES4+ KF block stream: " + error;
        return false;
    }
    info.version = document.header_string();
    info.version_number = document.version();
    info.num_blocks = static_cast<uint32_t>(document.blocks().size());
    info.format_family = "TES4+ Gamebryo";

    std::vector<uint32_t> sequences;
    for (const auto& block : document.blocks()) if (block.type == "NiControllerSequence") sequences.push_back(block.index);
    if (sequences.empty()) {
        error = "TES4+ KF has no NiControllerSequence root";
        return false;
    }
    for (const auto sequence_index : sequences) {
        KFInfo clip_info;
        std::vector<SequenceTrack> tracks;
        std::string palette;
        int32_t text_keys = -1;
        if (!parse_sequence(document, sequence_index, clip_info, tracks, text_keys, palette, error)) {
            error = "invalid KF controller sequence " + std::to_string(sequence_index) + ": " + error;
            return false;
        }
        for (auto& track : tracks) {
            if (track.target_name.empty() && track.target_name_offset != UINT32_MAX)
                resolve_palette_name(palette, track.target_name_offset, track.target_name);
            if (track.target_name.empty())
                track.target_name = "bone_" + std::to_string(clip_info.channels.size());
            if (track.interpolator < 0 || static_cast<size_t>(track.interpolator) >= document.blocks().size()) {
                record_unsupported_channel(clip_info, "invalid_interpolator_reference");
                continue;
            }
            const auto& interpolator_block = document.blocks()[static_cast<size_t>(track.interpolator)];
            const bool accumulated_rotation =
                interpolator_block.type == "BSRotAccumTransfInterpolator";
            if (interpolator_block.type != "NiTransformInterpolator" && !accumulated_rotation) {
                if (interpolator_block.type == "NiBSplineTransformInterpolator" ||
                    interpolator_block.type == "NiBSplineCompTransformInterpolator") {
                    KFSplineTrack spline_track;
                    if (!parse_spline_transform(document, static_cast<uint32_t>(track.interpolator),
                                                std::move(track.target_name), spline_track, error)) {
                        error = "invalid KF B-spline transform: " + error;
                        return false;
                    }
                    const std::string reason = spline_track.missing_basis_data_reference
                        ? "parsed_spline_track_missing_basis_reference"
                        : (spline_track.missing_spline_data_reference
                            ? "parsed_spline_track_missing_data_reference"
                            : "parsed_spline_track_not_sampled");
                    clip_info.spline_tracks.push_back(std::move(spline_track));
                    record_unsupported_channel(clip_info, reason);
                    continue;
                }
                if (interpolator_block.type == "NiBSplineCompFloatInterpolator") {
                    KFSplineFloatTrack spline_float_track;
                    if (!parse_spline_float(document, static_cast<uint32_t>(track.interpolator),
                                            std::move(track.target_name), spline_float_track, error)) {
                        if (error == "non-finite KF B-spline float interpolator value") {
                            record_unsupported_channel(clip_info, "invalid_spline_float_numeric_value");
                            continue;
                        }
                        error = "invalid KF compressed B-spline float track: " + error;
                        return false;
                    }
                    const std::string reason = spline_float_track.missing_basis_data_reference
                        ? "parsed_spline_float_missing_basis_reference"
                        : (spline_float_track.missing_spline_data_reference
                            ? "parsed_spline_float_missing_data_reference"
                            : "parsed_spline_float_not_sampled");
                    clip_info.spline_float_tracks.push_back(std::move(spline_float_track));
                    record_unsupported_channel(clip_info, reason);
                    continue;
                }
                if (interpolator_block.type == "NiBSplineCompPoint3Interpolator") {
                    KFSplinePoint3Track spline_point3_track;
                    if (!parse_spline_point3(document, static_cast<uint32_t>(track.interpolator),
                                             std::move(track.target_name), spline_point3_track, error)) {
                        if (error == "non-finite KF B-spline point3 interpolator value") {
                            record_unsupported_channel(clip_info, "invalid_spline_point3_numeric_value");
                            continue;
                        }
                        error = "invalid KF compressed B-spline point3 track: " + error;
                        return false;
                    }
                    const std::string reason = spline_point3_track.missing_basis_data_reference
                        ? "parsed_spline_point3_missing_basis_reference"
                        : (spline_point3_track.missing_spline_data_reference
                            ? "parsed_spline_point3_missing_data_reference"
                            : "parsed_spline_point3_not_sampled");
                    clip_info.spline_point3_tracks.push_back(std::move(spline_point3_track));
                    record_unsupported_channel(clip_info, reason);
                    continue;
                }
                if (interpolator_block.type == "NiFloatInterpolator") {
                    KFFloatTrack float_track;
                    if (!parse_float_interpolator(document, static_cast<uint32_t>(track.interpolator),
                                                  std::move(track.target_name), float_track, error)) {
                        error = "invalid KF float interpolator: " + error;
                        return false;
                    }
                    clip_info.float_tracks.push_back(std::move(float_track));
                    record_unsupported_channel(clip_info, "parsed_float_track_not_sampled");
                    continue;
                }
                if (interpolator_block.type == "NiPoint3Interpolator") {
                    KFPoint3Track point_track;
                    if (!parse_point3_interpolator(document, static_cast<uint32_t>(track.interpolator),
                                                   std::move(track.target_name), point_track, error)) {
                        error = "invalid KF point interpolator: " + error;
                        return false;
                    }
                    clip_info.point3_tracks.push_back(std::move(point_track));
                    record_unsupported_channel(clip_info, "parsed_point3_track_not_sampled");
                    continue;
                }
                if (interpolator_block.type == "NiBoolInterpolator" ||
                    interpolator_block.type == "NiBoolTimelineInterpolator") {
                    KFBoolTrack bool_track;
                    if (!parse_bool_interpolator(document, static_cast<uint32_t>(track.interpolator),
                                                 std::move(track.target_name), bool_track, error)) {
                        error = "invalid KF boolean interpolator: " + error;
                        return false;
                    }
                    clip_info.bool_tracks.push_back(std::move(bool_track));
                    record_unsupported_channel(clip_info, "parsed_boolean_track_not_sampled");
                    continue;
                }
                record_unsupported_channel(clip_info,
                    "unsupported_interpolator_type:" + interpolator_block.type);
                continue;
            }
            auto interpolator = document.reader(interpolator_block.data_offset, interpolator_block.data_size);
            nif::Vector3 translation;
            nif::Quaternion rotation;
            float scale = 1.0f;
            if (!interpolator.vec3(translation) || !interpolator.quaternion(rotation) || !interpolator.f32(scale)) {
                error = interpolator.error();
                return false;
            }
            if (document.version() <= 0x0A01006Du) {
                bool valid = false;
                for (int i = 0; i < 3; ++i)
                    if (!interpolator.boolean(valid, false)) { error = interpolator.error(); return false; }
            }
            int32_t data_ref = -1;
            if (!interpolator.i32(data_ref)) { error = interpolator.error(); return false; }

            KFChannel channel;
            channel.target_name = std::move(track.target_name);
            channel.interpolator_type = interpolator_block.type;
            if (data_ref >= 0 && static_cast<size_t>(data_ref) < document.blocks().size() &&
                document.blocks()[static_cast<size_t>(data_ref)].type == "NiTransformData") {
                if (!read_transform_data(document, static_cast<uint32_t>(data_ref), channel, error)) {
                    error = "invalid KF transform data: " + error;
                    return false;
                }
            } else if (data_ref >= 0) {
                if (static_cast<size_t>(data_ref) >= document.blocks().size()) {
                    record_unsupported_channel(clip_info, "invalid_transform_data_reference");
                } else {
                    const auto& data_block = document.blocks()[static_cast<size_t>(data_ref)];
                    record_unsupported_channel(clip_info,
                        "unsupported_transform_data_type:" + data_block.type);
                }
                continue;
            }
            if (!channel.translations.empty() || !channel.rotations.empty() || !channel.scales.empty())
                clip_info.channels.push_back(std::move(channel));
            if (accumulated_rotation)
                record_unsupported_channel(clip_info, "parsed_BSRotAccumTransfInterpolator_not_sampled");
        }
        if (!read_text_keys(document, text_keys, clip_info.text_keys, error)) return false;

        for (const auto& channel : clip_info.channels) {
            const auto extend = [&clip_info](float time) {
                if (std::isfinite(time)) clip_info.stop_time = std::max(clip_info.stop_time, time);
            };
            if (!channel.translations.empty()) extend(channel.translations.back().time);
            if (!channel.rotations.empty()) extend(channel.rotations.back().time);
            if (!channel.scales.empty()) extend(channel.scales.back().time);
        }
        for (const auto& track : clip_info.float_tracks) {
            if (!track.keys.empty() && std::isfinite(track.keys.back().time))
                clip_info.stop_time = std::max(clip_info.stop_time, track.keys.back().time);
        }
        for (const auto& track : clip_info.point3_tracks) {
            if (!track.keys.empty() && std::isfinite(track.keys.back().time))
                clip_info.stop_time = std::max(clip_info.stop_time, track.keys.back().time);
        }
        for (const auto& track : clip_info.bool_tracks) {
            if (!track.keys.empty() && std::isfinite(track.keys.back().time))
                clip_info.stop_time = std::max(clip_info.stop_time, track.keys.back().time);
        }
        for (const auto& track : clip_info.spline_float_tracks)
            if (std::isfinite(track.stop_time)) clip_info.stop_time = std::max(clip_info.stop_time, track.stop_time);
        for (const auto& track : clip_info.spline_point3_tracks)
            if (std::isfinite(track.stop_time)) clip_info.stop_time = std::max(clip_info.stop_time, track.stop_time);
        for (const auto& key : clip_info.text_keys)
            clip_info.stop_time = std::max(clip_info.stop_time, key.time);

        KFAnimation animation;
        animation.name = clip_info.name;
        animation.channels = std::move(clip_info.channels);
        animation.text_keys = std::move(clip_info.text_keys);
        animation.spline_tracks = std::move(clip_info.spline_tracks);
        animation.float_tracks = std::move(clip_info.float_tracks);
        animation.bool_tracks = std::move(clip_info.bool_tracks);
        animation.point3_tracks = std::move(clip_info.point3_tracks);
        animation.spline_float_tracks = std::move(clip_info.spline_float_tracks);
        animation.spline_point3_tracks = std::move(clip_info.spline_point3_tracks);
        animation.unsupported_channel_count = clip_info.unsupported_channel_count;
        animation.unsupported_channel_reasons = std::move(clip_info.unsupported_channel_reasons);
        animation.start_time = clip_info.start_time;
        animation.stop_time = clip_info.stop_time;
        if (info.animations.empty()) {
            info.name = animation.name;
            info.channels = animation.channels;
            info.text_keys = animation.text_keys;
            info.spline_tracks = animation.spline_tracks;
            info.float_tracks = animation.float_tracks;
            info.bool_tracks = animation.bool_tracks;
            info.point3_tracks = animation.point3_tracks;
            info.spline_float_tracks = animation.spline_float_tracks;
            info.spline_point3_tracks = animation.spline_point3_tracks;
            info.start_time = animation.start_time;
            info.stop_time = animation.stop_time;
        }
        info.unsupported_channel_count += animation.unsupported_channel_count;
            for (const auto& [reason, count] : animation.unsupported_channel_reasons) {
                const auto existing = std::find_if(info.unsupported_channel_reasons.begin(),
                    info.unsupported_channel_reasons.end(), [&](const auto& entry) {
                        return entry.first == reason;
                    });
                if (existing != info.unsupported_channel_reasons.end()) existing->second += count;
                else info.unsupported_channel_reasons.emplace_back(reason, count);
            }
        info.animations.push_back(std::move(animation));
    }
    return true;
}

} // namespace sunder
