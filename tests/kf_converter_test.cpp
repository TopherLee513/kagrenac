#include <sunder/kf_converter.hpp>

#include <cstring>
#include <fstream>
#include <filesystem>
#include <iostream>
#include <vector>

namespace {
void u32(std::vector<uint8_t>& d, uint32_t v) {
    d.push_back(static_cast<uint8_t>(v)); d.push_back(static_cast<uint8_t>(v >> 8));
    d.push_back(static_cast<uint8_t>(v >> 16)); d.push_back(static_cast<uint8_t>(v >> 24));
}
void i32(std::vector<uint8_t>& d, int32_t v) { u32(d, static_cast<uint32_t>(v)); }
void u16(std::vector<uint8_t>& d, uint16_t v) { d.push_back(static_cast<uint8_t>(v)); d.push_back(static_cast<uint8_t>(v >> 8)); }
void f32(std::vector<uint8_t>& d, float v) { uint32_t x; std::memcpy(&x, &v, sizeof(x)); u32(d, x); }
void sized(std::vector<uint8_t>& d, const char* s) { const auto n = static_cast<uint32_t>(std::strlen(s)); u32(d,n); d.insert(d.end(),s,s+n); }
void sized(std::vector<uint8_t>& d, const std::string& s) { u32(d, static_cast<uint32_t>(s.size())); d.insert(d.end(), s.begin(), s.end()); }

std::vector<uint8_t> make_oblivion_kf(bool constant_keys = false, bool unsupported_interpolator = false,
                                      bool float_interpolator = false) {
    std::vector<uint8_t> d;
    const std::string header = "Gamebryo File Format, Version 20.0.0.4\n";
    d.insert(d.end(), header.begin(), header.end());
    u32(d, 0x14000004u); d.push_back(1);
    u32(d, 10); u32(d, 5); u32(d, 11);
    auto export_string = [&d](const char* text) {
        const size_t n = std::strlen(text) + 1;
        d.push_back(static_cast<uint8_t>(n));
        d.insert(d.end(), text, text + n - 1);
        d.push_back(0);
    };
    export_string("test-author"); export_string("test-process"); export_string("test-export");
    u16(d, 5);
    const char* types[] = {"NiControllerSequence",
                           float_interpolator ? "NiFloatInterpolator" : "NiTransformInterpolator",
                           float_interpolator ? "NiFloatData" : "NiTransformData",
                           "NiStringPalette", "NiTextKeyExtraData"};
    for (const char* type : types) sized(d, type);
    for (uint16_t i = 0; i < 5; ++i) u16(d, i);
    u32(d, 0);

    // One controlled bone, mapped through the sequence's string palette.
    sized(d, "Walk"); u32(d, 1); u32(d, 1);
    i32(d, unsupported_interpolator ? 3 : 1); i32(d, -1); d.push_back(0); i32(d, 3);
    u32(d, 0); u32(d, 0xffffffffu); u32(d, 0xffffffffu);
    u32(d, 0xffffffffu); u32(d, 0xffffffffu);
    f32(d, 1.0f); i32(d, 4); u32(d, 0); f32(d, 1.0f);
    f32(d, 0.0f); f32(d, 1.0f); i32(d, -1); sized(d, ""); i32(d, 3);

    if (float_interpolator) {
        f32(d, 0.5f); i32(d, 2);
        u32(d, 2); u32(d, 1);
        f32(d, 0.0f); f32(d, 0.25f); f32(d, 1.0f); f32(d, 0.75f);
    } else {
        // Pose transform plus NiTransformData reference.
        f32(d, 0.0f); f32(d, 0.0f); f32(d, 0.0f);
        f32(d, 1.0f); f32(d, 0.0f); f32(d, 0.0f); f32(d, 0.0f);
        f32(d, 1.0f); i32(d, 2);

        // One quaternion, translation, and scale key.
        u32(d, 1); u32(d, constant_keys ? 5u : 1u); f32(d, 0.0f);
        f32(d, 1.0f); f32(d, 0.0f); f32(d, 0.0f); f32(d, 0.0f);
        u32(d, 1); u32(d, constant_keys ? 5u : 2u); f32(d, 0.0f); f32(d, 1.0f); f32(d, 2.0f); f32(d, 3.0f);
        if (!constant_keys) {
            f32(d, 4.0f); f32(d, 5.0f); f32(d, 6.0f);
            f32(d, -4.0f); f32(d, -5.0f); f32(d, -6.0f);
        }
        u32(d, 1); u32(d, 3); f32(d, 0.0f); f32(d, 1.0f);
        f32(d, 0.25f); f32(d, -0.5f); f32(d, 0.75f);
    }

    sized(d, std::string("Bip01\0", 6)); u32(d, 6);
    sized(d, "Text Keys"); u32(d, 1); f32(d, 0.5f); sized(d, "FootDown");
    u32(d, 0);
    return d;
}
}

int main() {
    std::vector<uint8_t> d;
    const char* header = "NetImmerse File Format, Version 4.0.0.2\n";
    d.insert(d.end(), header, header + std::strlen(header));
    u32(d, 0x04000002u);
    u32(d, 4);

    // Block 0: animation root; extra data -> block 1, controller -> block 2.
    sized(d, "NiSequenceStreamHelper");
    sized(d, "Walk"); i32(d, 1); i32(d, 2);

    // Block 1: controlled object name. TES3 NiExtraData has next + Num Bytes + string.
    sized(d, "NiStringExtraData");
    i32(d, -1); u32(d, 0); sized(d, "Bip01");

    // Block 2: controller -> data block 3.
    sized(d, "NiKeyframeController");
    i32(d, -1); u16(d, 0); f32(d, 1.0f); f32(d, 0.0f); f32(d, 0.0f); f32(d, 1.0f); i32(d, 0); i32(d, 3);

    // Block 3: one quaternion key, one translation key, one scale key.
    sized(d, "NiKeyframeData");
    u32(d, 1); u32(d, 1);
    f32(d, 0.0f); f32(d, 1.0f); f32(d, 0.0f); f32(d, 0.0f); f32(d, 0.0f);
    u32(d, 1); u32(d, 1); f32(d, 0.0f); f32(d, 0.0f); f32(d, 0.0f); f32(d, 0.0f);
    u32(d, 1); u32(d, 1); f32(d, 0.0f); f32(d, 1.0f);

    sunder::KFConverter converter;
    sunder::KFInfo info;
    if (!converter.parse(d, info)) { std::cerr << converter.last_error() << "\n"; return 1; }
    if (info.num_blocks != 4 || info.name != "Walk" || info.channels.size() != 1 ||
        info.channels[0].target_name != "Bip01" || info.channels[0].rotations.size() != 1 ||
        info.channels[0].translations.size() != 1 || info.channels[0].scales.size() != 1) return 2;

    const auto out = std::filesystem::temp_directory_path() / "kagrenac-kf-test.anim.gltf";
    if (!converter.to_gltf(info, out.string()) || !std::filesystem::exists(out)) {
        std::cerr << converter.last_error() << "\n"; return 3;
    }
    std::ifstream gltf(out); std::string text((std::istreambuf_iterator<char>(gltf)), {});
    std::filesystem::remove(out);
    if (text.find("Walk") == std::string::npos || text.find("Bip01") == std::string::npos) return 4;
    const auto oblivion_bytes = make_oblivion_kf();
    sunder::KFInfo oblivion_info;
    if (!converter.parse(oblivion_bytes, oblivion_info) ||
        oblivion_info.format_family != "TES4+ Gamebryo" || oblivion_info.version_number != 0x14000004u ||
        oblivion_info.name != "Walk" || oblivion_info.num_blocks != 5 ||
        oblivion_info.channels.size() != 1 || oblivion_info.channels.front().target_name != "Bip01" ||
        oblivion_info.channels.front().translations.size() != 1 ||
        oblivion_info.channels.front().translation_interpolation != 2 ||
        oblivion_info.channels.front().translations.front().forward[0] != 4.0f ||
        oblivion_info.channels.front().translations.front().backward[2] != -6.0f ||
        oblivion_info.channels.front().rotations.size() != 1 ||
        oblivion_info.channels.front().scales.size() != 1 ||
        oblivion_info.channels.front().scale_interpolation != 3 ||
        oblivion_info.channels.front().scales.front().tension != 0.25f ||
        oblivion_info.channels.front().scales.front().bias != -0.5f ||
        oblivion_info.channels.front().scales.front().continuity != 0.75f ||
        oblivion_info.text_keys.size() != 1 || oblivion_info.text_keys.front().text != "FootDown" ||
        oblivion_info.unsupported_channel_count != 0) {
        std::cerr << "Oblivion 20.0 KF decode failed: " << converter.last_error() << "\n";
        return 5;
    }
    const auto oblivion_out = std::filesystem::temp_directory_path() / "kagrenac-oblivion-kf-test.anim.gltf";
    if (!converter.to_gltf(oblivion_info, oblivion_out.string()) || !std::filesystem::exists(oblivion_out)) {
        std::cerr << "Oblivion KF glTF export failed: " << converter.last_error() << "\n";
        return 6;
    }
    std::ifstream oblivion_gltf(oblivion_out);
    std::string oblivion_text((std::istreambuf_iterator<char>(oblivion_gltf)), {});
    std::filesystem::remove(oblivion_out);
    if (oblivion_text.find("TES4+ Gamebryo") == std::string::npos ||
        oblivion_text.find("CUBICSPLINE") == std::string::npos ||
        oblivion_text.find("unsupported_channel_count") == std::string::npos ||
        oblivion_text.find("FootDown") == std::string::npos) return 7;

    const auto constant_bytes = make_oblivion_kf(true);
    sunder::KFInfo constant_info;
    if (!converter.parse(constant_bytes, constant_info) || constant_info.channels.size() != 1 ||
        constant_info.channels.front().rotation_interpolation != 5 ||
        constant_info.channels.front().translation_interpolation != 5 ||
        constant_info.channels.front().translations.front().x != 1.0f) {
        std::cerr << "TES4+ constant key decode failed: " << converter.last_error() << "\n";
        return 8;
    }
    const auto constant_out = std::filesystem::temp_directory_path() / "kagrenac-constant-kf-test.anim.gltf";
    if (!converter.to_gltf(constant_info, constant_out.string())) return 9;
    std::ifstream constant_gltf(constant_out);
    std::string constant_text((std::istreambuf_iterator<char>(constant_gltf)), {});
    std::filesystem::remove(constant_out);
    if (constant_text.find("\"interpolation\": \"STEP\"") == std::string::npos) return 10;

    const auto float_bytes = make_oblivion_kf(false, false, true);
    sunder::KFInfo float_info;
    if (!converter.parse(float_bytes, float_info) || float_info.float_tracks.size() != 1 ||
        float_info.float_tracks.front().target_name != "Bip01" ||
        float_info.float_tracks.front().base_value != 0.5f ||
        float_info.float_tracks.front().keys.size() != 2 ||
        float_info.float_tracks.front().keys.back().time != 1.0f ||
        float_info.float_tracks.front().keys.back().value != 0.75f ||
        float_info.unsupported_channel_reasons.size() != 1 ||
        float_info.unsupported_channel_reasons.front().first != "parsed_float_track_not_sampled") {
        std::cerr << "TES4+ float-interpolator decode failed: " << converter.last_error() << "\n";
        return 14;
    }
    const auto float_out = std::filesystem::temp_directory_path() / "kagrenac-float-kf-test.anim.gltf";
    if (!converter.to_gltf(float_info, float_out.string())) return 15;
    std::ifstream float_gltf(float_out);
    std::string float_text((std::istreambuf_iterator<char>(float_gltf)), {});
    std::filesystem::remove(float_out);
    if (float_text.find("\"float_tracks\"") == std::string::npos ||
        float_text.find("\"base_value\": 0.5") == std::string::npos ||
        float_text.find("\"value\": 0.75") == std::string::npos) return 16;

    sunder::KFInfo spline_info;
    spline_info.format_family = "TES4+ Gamebryo";
    sunder::KFAnimation spline_clip;
    spline_clip.name = "Spline";
    sunder::KFChannel accumulated_rotation_channel;
    accumulated_rotation_channel.target_name = "Bip01";
    accumulated_rotation_channel.interpolator_type = "BSRotAccumTransfInterpolator";
    spline_clip.channels.push_back(accumulated_rotation_channel);
    sunder::KFSplineTrack spline_track;
    spline_track.target_name = "Bip01";
    spline_track.interpolator_type = "NiBSplineCompTransformInterpolator";
    spline_track.spline_data_block = 2;
    spline_track.missing_basis_data_reference = true;
    spline_track.compact_control_points = true;
    spline_track.translation_control_points = {1.0f, 2.0f, 3.0f};
    spline_clip.spline_tracks.push_back(spline_track);
    sunder::KFBoolTrack bool_track;
    bool_track.target_name = "Bip01";
    bool_track.interpolator_type = "NiBoolInterpolator";
    bool_track.base_value = true;
    bool_track.keys.push_back({0.25f, false});
    spline_clip.bool_tracks.push_back(bool_track);
    sunder::KFPoint3Track point_track;
    point_track.target_name = "Bip01";
    point_track.interpolator_type = "NiPoint3Interpolator";
    point_track.base_value = {4.0f, 5.0f, 6.0f};
    sunder::KFKeyVec3 point_key;
    point_key.time = 0.5f;
    point_key.x = 7.0f;
    point_key.y = 8.0f;
    point_key.z = 9.0f;
    point_track.keys.push_back(point_key);
    spline_clip.point3_tracks.push_back(point_track);
    sunder::KFSplineFloatTrack spline_float_track;
    spline_float_track.target_name = "Bip01";
    spline_float_track.interpolator_type = "NiBSplineCompFloatInterpolator";
    spline_float_track.start_time = 0.0f;
    spline_float_track.stop_time = 1.0f;
    spline_float_track.base_value = 0.25f;
    spline_float_track.control_point_count = 2;
    spline_float_track.data_offset = 3;
    spline_float_track.spline_data_block = 4;
    spline_float_track.basis_data_block = 5;
    spline_float_track.bias = 0.5f;
    spline_float_track.multiplier = 2.0f;
    spline_float_track.control_points = {0.75f, 1.25f};
    spline_clip.spline_float_tracks.push_back(spline_float_track);
    sunder::KFSplinePoint3Track spline_point3_track;
    spline_point3_track.target_name = "Bip01";
    spline_point3_track.interpolator_type = "NiBSplineCompPoint3Interpolator";
    spline_point3_track.base_value = {0.5f, 1.0f, 1.5f};
    spline_point3_track.control_point_count = 1;
    spline_point3_track.data_offset = 6;
    spline_point3_track.spline_data_block = 7;
    spline_point3_track.basis_data_block = 8;
    spline_point3_track.bias = 0.25f;
    spline_point3_track.multiplier = 0.75f;
    spline_point3_track.control_points = {2.0f, 3.0f, 4.0f};
    spline_clip.spline_point3_tracks.push_back(spline_point3_track);
    spline_info.animations.push_back(spline_clip);
    const auto spline_out = std::filesystem::temp_directory_path() / "kagrenac-spline-kf-test.anim.gltf";
    if (!converter.to_gltf(spline_info, spline_out.string())) return 17;
    std::ifstream spline_gltf(spline_out);
    std::string spline_text((std::istreambuf_iterator<char>(spline_gltf)), {});
    std::filesystem::remove(spline_out);
    const auto spline_points_position = spline_text.find("\"translation_control_points\"");
    const std::string spline_points = spline_points_position == std::string::npos
        ? std::string{} : spline_text.substr(spline_points_position, 128);
    if (spline_text.find("\"spline_data_block\": 2") == std::string::npos ||
        spline_text.find("\"missing_basis_data_reference\": true") == std::string::npos ||
        spline_text.find("\"bool_tracks\"") == std::string::npos ||
        spline_text.find("\"point3_tracks\"") == std::string::npos ||
        spline_text.find("\"spline_float_tracks\"") == std::string::npos ||
        spline_text.find("\"interpolator_type\": \"NiBSplineCompFloatInterpolator\"") == std::string::npos ||
        spline_text.find("\"spline_point3_tracks\"") == std::string::npos ||
        spline_text.find("\"interpolator_type\": \"NiBSplineCompPoint3Interpolator\"") == std::string::npos ||
        spline_text.find("\"transform_interpolators\"") == std::string::npos ||
        spline_text.find("\"interpolator_type\": \"BSRotAccumTransfInterpolator\"") == std::string::npos ||
        spline_points.find("1.0") == std::string::npos || spline_points.find("2.0") == std::string::npos ||
        spline_points.find("3.0") == std::string::npos) {
        std::cerr << "KF spline extras missing expected metadata: " << spline_text << '\n';
        return 18;
    }

    const auto unsupported_bytes = make_oblivion_kf(false, true);
    sunder::KFInfo unsupported_info;
    if (!converter.parse(unsupported_bytes, unsupported_info) ||
        unsupported_info.unsupported_channel_count != 1 ||
        unsupported_info.unsupported_channel_reasons.size() != 1 ||
        unsupported_info.unsupported_channel_reasons.front().first != "unsupported_interpolator_type:NiStringPalette" ||
        unsupported_info.unsupported_channel_reasons.front().second != 1) {
        std::cerr << "TES4+ unsupported channel diagnostics failed: " << converter.last_error() << "\n";
        return 11;
    }
    const auto unsupported_out = std::filesystem::temp_directory_path() / "kagrenac-unsupported-kf-test.anim.gltf";
    if (!converter.to_gltf(unsupported_info, unsupported_out.string())) return 12;
    std::ifstream unsupported_gltf(unsupported_out);
    std::string unsupported_text((std::istreambuf_iterator<char>(unsupported_gltf)), {});
    std::filesystem::remove(unsupported_out);
    if (unsupported_text.find("unsupported_channel_reasons") == std::string::npos) {
        std::cerr << "Missing unsupported KF metadata in glTF: " << unsupported_text << "\n";
        return 13;
    }

    std::cout << "KF parser/export PASS\
";
    return 0;
}
