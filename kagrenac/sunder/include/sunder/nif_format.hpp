#pragma once

/**
 * @file sunder/include/sunder/nif_format.hpp
 * @brief NIF version and format identification helpers.
 */


#include <cstdint>
#include <fstream>
#include <string>

namespace sunder {

enum class NifFormat : uint8_t {
    Unknown = 0,
    NetImmerse_4_0_0_2,
    NetImmerse_4_x,
    Gamebryo_20,
};

struct NifProbeInfo {
    NifFormat format = NifFormat::Unknown;
    std::string version_string;
    uint32_t version_number = 0;
    uint32_t user_version = 0;
    uint32_t num_blocks = 0;
    std::string path;
};

inline const char* nif_format_string(NifFormat f) {
    switch (f) {
    case NifFormat::NetImmerse_4_0_0_2: return "NetImmerse 4.0.0.2 (Morrowind)";
    case NifFormat::NetImmerse_4_x: return "NetImmerse 4.x";
    case NifFormat::Gamebryo_20: return "Gamebryo 20.x (Oblivion-era)";
    default: return "Unknown";
    }
}

inline NifProbeInfo probe_nif(const std::string& path) {
    NifProbeInfo info;
    info.path = path;
    std::ifstream f(path, std::ios::binary);
    if (!f) return info;
    std::string line;
    char c = 0;
    while (f.get(c)) {
        if (c == '\n' || c == '\0') break;
        line.push_back(c);
        if (line.size() > 256) return info;
    }
    info.version_string = line;
    f.read(reinterpret_cast<char*>(&info.version_number), 4);
    if (!f) return info;

    if (info.version_number >= 0x14000000u) {
        uint8_t endian = 1;
        f.read(reinterpret_cast<char*>(&endian), 1);
        f.read(reinterpret_cast<char*>(&info.user_version), 4);
        f.read(reinterpret_cast<char*>(&info.num_blocks), 4);
        info.format = NifFormat::Gamebryo_20;
    } else {
        f.read(reinterpret_cast<char*>(&info.num_blocks), 4);
        if (info.version_number == 0x04000002u || line.find("4.0.0.2") != std::string::npos)
            info.format = NifFormat::NetImmerse_4_0_0_2;
        else if ((info.version_number & 0xFF000000u) == 0x04000000u)
            info.format = NifFormat::NetImmerse_4_x;
    }
    return info;
}

} // namespace sunder
