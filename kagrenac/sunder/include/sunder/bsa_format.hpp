/**
 * @file sunder/include/sunder/bsa_format.hpp
 * @brief bsa format.
 */

#pragma once
#include <array>
#include <cstdint>
#include <fstream>
#include <string>

namespace sunder {

enum class BsaFormat : uint8_t {
    Unknown = 0,
    TES3,  // version 0x00000100
    TES4,  // 103 / 104 (Oblivion+)
};

struct BsaProbeInfo {
    BsaFormat format = BsaFormat::Unknown;
    uint32_t version = 0;
    std::string path;
};

inline const char* bsa_format_string(BsaFormat f) {
    switch (f) {
    case BsaFormat::TES3: return "TES3";
    case BsaFormat::TES4: return "TES4";
    default: return "Unknown";
    }
}

/** The later archive family currently decoded by Sunder. */
inline constexpr bool is_supported_tes4_bsa_version(uint32_t version) {
    return version == 103u || version == 104u;
}

/** Read the signature and version field without parsing the directory. */
inline BsaProbeInfo probe_bsa(const std::string& path) {
    BsaProbeInfo info;
    info.path = path;
    std::ifstream stream(path, std::ios::binary);
    std::array<uint8_t, 4> bytes{};
    if (!stream.read(reinterpret_cast<char*>(bytes.data()), bytes.size())) return info;

    if (bytes == std::array<uint8_t, 4>{0, 1, 0, 0}) {
        info.version = 0x100;
        info.format = BsaFormat::TES3;
    } else if (bytes == std::array<uint8_t, 4>{'B', 'S', 'A', 0} &&
               stream.read(reinterpret_cast<char*>(bytes.data()), bytes.size())) {
        info.version = uint32_t(bytes[0]) | (uint32_t(bytes[1]) << 8) |
            (uint32_t(bytes[2]) << 16) | (uint32_t(bytes[3]) << 24);
        if (is_supported_tes4_bsa_version(info.version)) info.format = BsaFormat::TES4;
    }
    return info;
}

} // namespace sunder
