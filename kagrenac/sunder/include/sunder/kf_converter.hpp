#pragma once

/** @file
 * @brief Parser and glTF sidecar exporter for KF animation data.
 */

#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace sunder {

struct KFKeyFloat {
    float time = 0.0f;
    float value = 0.0f;
    float forward = 0.0f;
    float backward = 0.0f;
    float tension = 0.0f;
    float bias = 0.0f;
    float continuity = 0.0f;
};

struct KFKeyVec3 {
    float time = 0.0f;
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float forward[3] = {0.0f, 0.0f, 0.0f};
    float backward[3] = {0.0f, 0.0f, 0.0f};
    float tension = 0.0f;
    float bias = 0.0f;
    float continuity = 0.0f;
};

struct KFKeyQuat {
    float time = 0.0f;
    float w = 1.0f;
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

struct KFChannel {
    std::string target_name;
    /** Source interpolator class; distinguishes Bethesda subclasses from plain transforms. */
    std::string interpolator_type;
    std::vector<KFKeyVec3> translations;
    std::vector<KFKeyQuat> rotations;
    std::vector<KFKeyFloat> scales;
    // NIF KeyType values: 1 linear, 2 quadratic (forward/backward tangents),
    // 3 TBC (tension/bias/continuity), 5 constant/step. Rotation keys have separate semantics.
    uint32_t translation_interpolation = 1;
    uint32_t rotation_interpolation = 1;
    uint32_t scale_interpolation = 1;
};

struct KFTextKey {
    float time = 0.0f;
    std::string text;
};

/** Parsed B-spline transform control data. These are control points, not sampled keys. */
struct KFSplineTrack {
    std::string target_name;
    std::string interpolator_type;
    float start_time = 0.0f;
    float stop_time = 0.0f;
    uint32_t control_point_count = 0;
    int32_t spline_data_block = -1;
    int32_t basis_data_block = -1;
    bool missing_spline_data_reference = false;
    bool missing_basis_data_reference = false;
    uint32_t translation_handle = 0xffffffffu;
    uint32_t rotation_handle = 0xffffffffu;
    uint32_t scale_handle = 0xffffffffu;
    std::array<float, 3> base_translation{};
    std::array<float, 4> base_rotation_wxyz{1.0f, 0.0f, 0.0f, 0.0f};
    float base_scale = 1.0f;
    bool compact_control_points = false;
    // Flat tuples in x/y/z, w/x/y/z, and scalar order respectively.
    std::vector<float> translation_control_points;
    std::vector<float> rotation_control_points;
    std::vector<float> scale_control_points;
};

/** Parsed scalar interpolator data. Keys are preserved, not bound to a Godot property. */
struct KFFloatTrack {
    std::string target_name;
    std::string interpolator_type;
    float base_value = 0.0f;
    uint32_t interpolation = 1;
    std::vector<KFKeyFloat> keys;
};

struct KFBoolKey {
    float time = 0.0f;
    bool value = false;
};

struct KFBoolTrack {
    std::string target_name;
    std::string interpolator_type;
    bool base_value = false;
    uint32_t interpolation = 5;
    std::vector<KFBoolKey> keys;
};

struct KFPoint3Track {
    std::string target_name;
    std::string interpolator_type;
    std::array<float, 3> base_value{};
    uint32_t interpolation = 1;
    std::vector<KFKeyVec3> keys;
};

struct KFSplineFloatTrack {
    std::string target_name;
    std::string interpolator_type;
    float start_time = 0.0f;
    float stop_time = 0.0f;
    float base_value = 0.0f;
    uint32_t control_point_count = 0;
    uint32_t data_offset = 0xffffffffu;
    int32_t spline_data_block = -1;
    int32_t basis_data_block = -1;
    bool missing_spline_data_reference = false;
    bool missing_basis_data_reference = false;
    float bias = 0.0f;
    float multiplier = 1.0f;
    std::vector<float> control_points;
};

struct KFSplinePoint3Track {
    std::string target_name;
    std::string interpolator_type;
    float start_time = 0.0f;
    float stop_time = 0.0f;
    std::array<float, 3> base_value{};
    uint32_t control_point_count = 0;
    uint32_t data_offset = 0xffffffffu;
    int32_t spline_data_block = -1;
    int32_t basis_data_block = -1;
    bool missing_spline_data_reference = false;
    bool missing_basis_data_reference = false;
    float bias = 0.0f;
    float multiplier = 1.0f;
    std::vector<float> control_points;
};

struct KFAnimation {
    std::string name;
    std::vector<KFChannel> channels;
    std::vector<KFTextKey> text_keys;
    std::vector<KFSplineTrack> spline_tracks;
    std::vector<KFFloatTrack> float_tracks;
    std::vector<KFBoolTrack> bool_tracks;
    std::vector<KFPoint3Track> point3_tracks;
    std::vector<KFSplineFloatTrack> spline_float_tracks;
    std::vector<KFSplinePoint3Track> spline_point3_tracks;
    uint32_t unsupported_channel_count = 0;
    std::vector<std::pair<std::string, uint32_t>> unsupported_channel_reasons;
    float start_time = 0.0f;
    float stop_time = 0.0f;
};

struct KFInfo {
    std::string version;
    uint32_t version_number = 0;
    uint32_t num_blocks = 0;
    std::string name;
    std::string format_family;
    std::vector<KFChannel> channels;
    std::vector<KFTextKey> text_keys;
    std::vector<KFSplineTrack> spline_tracks;
    std::vector<KFFloatTrack> float_tracks;
    std::vector<KFBoolTrack> bool_tracks;
    std::vector<KFPoint3Track> point3_tracks;
    std::vector<KFSplineFloatTrack> spline_float_tracks;
    std::vector<KFSplinePoint3Track> spline_point3_tracks;
    /** All TES4+ NiControllerSequence clips. Legacy top-level fields mirror the first clip. */
    std::vector<KFAnimation> animations;
    uint32_t unsupported_channel_count = 0;
    std::vector<std::pair<std::string, uint32_t>> unsupported_channel_reasons;
    float start_time = 0.0f;
    float stop_time = 0.0f;
};

class KFConverter {
public:
    KFConverter();
    ~KFConverter();

    bool parse(const std::vector<uint8_t>& data, KFInfo& info);
    bool parse(const std::string& path, KFInfo& info);

    /** Write a standalone glTF animation sidecar using the output basename. */
    bool to_gltf(const KFInfo& info, const std::string& output_path);
    bool convert_to_file(const std::vector<uint8_t>& data,
                         const std::string& output_path);
    bool convert_to_file(const std::string& path,
                         const std::string& output_path);

    const std::string& last_error() const noexcept { return last_error_; }

private:
    std::string last_error_;
};

} // namespace sunder
