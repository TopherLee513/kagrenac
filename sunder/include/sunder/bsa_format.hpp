/**
 * @file sunder/include/sunder/bsa_format.hpp
 * @brief bsa format.
 */

#pragma once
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

/** Read BSA version field only — no directory parse. */
inline BsaProbeInfo probe_bsa(const std::string& path) {
    BsaProbeInfo info;
    info.path = path;
    std::ifstream f(path, std::ios::binary);
    if (!f) return info;
    char magic[5] = {};
    f.read(magic, 4);
    if (std::string(magic, 4) != "BSA\0" && std::string(magic, 3) != "BSA") {
        // TES3 may not use "BSA\0" the same way — still read version at known offset
    }
    // TES4+: magic "BSA\0", then version uint32
    // TES3: different header; version often at offset 4 as 0x100
    uint32_t ver = 0;
    f.read(reinterpret_cast<char*>(&ver), 4);
    info.version = ver;
    if (ver == 0x00000100) info.format = BsaFormat::TES3;
    else if (ver == 103 || ver == 104 || ver == 0x67 || ver == 0x68) info.format = BsaFormat::TES4;
    else if (ver == 0x67 || ver == 0x68) info.format = BsaFormat::TES4;
    // Some files store 103 decimal
    if (ver == 103 || ver == 104) info.format = BsaFormat::TES4;
    return info;
}

} // namespace sunder
