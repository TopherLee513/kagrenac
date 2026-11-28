#include <sunder/kf_converter.hpp>

#include <cstring>
#include <filesystem>
#include <fstream>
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
    std::cout << "KF parser/export PASS\
";
    return 0;
}
