#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace sunder {

/** File formats recognized from their container or file signature. */
enum class AssetFormat {
    Unknown,
    TES3BSA,
    TES4BSA,
    BIK,
    NIF,
    KF,
    DDS,
    TGA
};

/** Signature based asset dispatch shared by archive readers and converters. */
class AssetFormatDetector {
public:
    static AssetFormat detect(const std::vector<uint8_t>& data,
                              const std::string& filename_hint = {});
    static AssetFormat detect_file(const std::string& path);
};

} // namespace sunder
