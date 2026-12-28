#pragma once

/** @file
 * @brief Parser and glTF sidecar exporter for KF animation data.
 */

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

struct KFAnimation {
    std::string name;
    std::vector<KFChannel> channels;
    std::vector<KFTextKey> text_keys;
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
