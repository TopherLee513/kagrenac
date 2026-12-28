#include <wraithguard/core/model_assets.hpp>

#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <vector>

namespace fs = std::filesystem;

namespace {
void u32(std::vector<uint8_t>& data, uint32_t value) {
    for (int shift = 0; shift < 32; shift += 8)
        data.push_back(static_cast<uint8_t>(value >> shift));
}
void i32(std::vector<uint8_t>& data, int32_t value) { u32(data, static_cast<uint32_t>(value)); }
void u16(std::vector<uint8_t>& data, uint16_t value) {
    data.push_back(static_cast<uint8_t>(value));
    data.push_back(static_cast<uint8_t>(value >> 8));
}
void f32(std::vector<uint8_t>& data, float value) {
    uint32_t bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    u32(data, bits);
}
void sized(std::vector<uint8_t>& data, const char* value) {
    const auto size = static_cast<uint32_t>(std::strlen(value));
    u32(data, size);
    data.insert(data.end(), value, value + size);
}

std::vector<uint8_t> make_kf() {
    std::vector<uint8_t> data;
    constexpr char header[] = "NetImmerse File Format, Version 4.0.0.2\n";
    data.insert(data.end(), header, header + sizeof(header) - 1);
    u32(data, 0x04000002u);
    u32(data, 4);
    sized(data, "NiSequenceStreamHelper"); sized(data, "Walk"); i32(data, 1); i32(data, 2);
    sized(data, "NiStringExtraData"); i32(data, -1); u32(data, 0); sized(data, "Bip01");
    sized(data, "NiKeyframeController");
    i32(data, -1); u16(data, 0); f32(data, 1.0f); f32(data, 0.0f);
    f32(data, 0.0f); f32(data, 1.0f); i32(data, 0); i32(data, 3);
    sized(data, "NiKeyframeData");
    u32(data, 1); u32(data, 1);
    f32(data, 0.0f); f32(data, 1.0f); f32(data, 0.0f); f32(data, 0.0f); f32(data, 0.0f);
    u32(data, 1); u32(data, 1);
    f32(data, 0.0f); f32(data, 0.0f); f32(data, 0.0f); f32(data, 0.0f);
    u32(data, 1); u32(data, 1); f32(data, 0.0f); f32(data, 1.0f);
    return data;
}
}

int main(int argc, char** argv) {
    if (argc != 2) return 1;
    const fs::path root(argv[1]);
    std::error_code ec;
    fs::remove_all(root, ec);
    fs::create_directories(root / "meshes", ec);
    const auto bytes = make_kf();
    std::ofstream output(root / "meshes" / "walk.kf", std::ios::binary);
    output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    output.close();

    sunder::AssetResolver resolver;
    if (!resolver.build(root, {})) {
        std::cerr << resolver.error() << '\n';
        return 2;
    }
    auto animation = wraithguard::prepare_animation(resolver, "meshes/WALK.KF");
    if (!animation.decoded || !animation.source.found() || animation.animation.channels.size() != 1)
        return 3;

    sunder::scene::Scene scene;
    sunder::scene::Node node;
    node.name = "bip01";
    scene.nodes.push_back(node);
    std::vector<wraithguard::ContentDiagnostic> diagnostics;
    sunder::KFSplineTrack spline_track;
    spline_track.target_name = "BIP01";
    animation.animation.spline_tracks.push_back(spline_track);
    const auto bindings = wraithguard::bind_animation(scene, animation, diagnostics);
    if (bindings.size() != 2 || bindings[0].animation_index != 0 ||
        bindings[0].channel_index != 0 || bindings[0].target_node != 0 ||
        bindings[0].spline_track || !bindings[1].spline_track ||
        bindings[1].spline_track_index != 0 || bindings[1].target_node != 0 ||
        !diagnostics.empty()) return 4;

    sunder::KFAnimation walk;
    walk.name = "Walk";
    walk.channels = animation.animation.channels;
    walk.spline_tracks = animation.animation.spline_tracks;
    sunder::KFAnimation idle;
    idle.name = "Idle";
    idle.channels = animation.animation.channels;
    idle.spline_tracks = animation.animation.spline_tracks;
    animation.animation.animations = {walk, idle};
    const auto multi_clip_bindings = wraithguard::bind_animation(scene, animation, diagnostics);
    if (multi_clip_bindings.size() != 4 || multi_clip_bindings[0].animation_index != 0 ||
        multi_clip_bindings[1].animation_index != 0 || multi_clip_bindings[2].animation_index != 1 ||
        multi_clip_bindings[3].animation_index != 1 || multi_clip_bindings[0].channel_index != 0 ||
        multi_clip_bindings[2].channel_index != 0 || !multi_clip_bindings[1].spline_track ||
        !multi_clip_bindings[3].spline_track || !diagnostics.empty()) return 6;
    animation.animation.animations.clear();

    scene.nodes.clear();
    const auto unmatched = wraithguard::bind_animation(scene, animation, diagnostics);
    if (!unmatched.empty() || diagnostics.size() != 2 ||
        diagnostics[0].issue != wraithguard::ContentIssue::MissingAnimationTarget ||
        diagnostics[1].issue != wraithguard::ContentIssue::MissingAnimationTarget) return 5;
    fs::remove_all(root, ec);
    std::cout << "Wraithguard KF assembly PASS\n";
    return 0;
}
