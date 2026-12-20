#include "sunder/asset_format.hpp"

#include "sunder/bsa_reader.hpp"
#include "sunder/dds_decoder.hpp"
#include "sunder/tga_decoder.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>

namespace sunder {
namespace {
std::string lowercase_extension(const std::string& filename) {
    const auto dot = filename.find_last_of('.');
    if (dot == std::string::npos) return {};
    std::string extension = filename.substr(dot);
    std::transform(extension.begin(), extension.end(), extension.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return extension;
}
}

AssetFormat AssetFormatDetector::detect(const std::vector<uint8_t>& data,
                                        const std::string& filename_hint) {
    switch (BSATypeDetector::detect_type(data)) {
    case BSAType::TES3: return AssetFormat::TES3BSA;
    case BSAType::TES4: return AssetFormat::TES4BSA;
    default: break;
    }

    if (data.size() >= 4 && data[0] == 'B' && data[1] == 'I' && data[2] == 'K' &&
        (data[3] == 'f' || data[3] == 'b' || data[3] == 'i'))
        return AssetFormat::BIK;
    if (is_dds(data)) return AssetFormat::DDS;
    if (is_tga(data)) return AssetFormat::TGA;

    static constexpr char kNetImmerse[] = "NetImmerse File Format";
    static constexpr char kGamebryo[] = "Gamebryo File Format";
    const auto starts_with = [&data](const char* signature, size_t length) {
        return data.size() >= length && std::equal(signature, signature + length, data.begin());
    };
    if (starts_with(kNetImmerse, sizeof(kNetImmerse) - 1) ||
        starts_with(kGamebryo, sizeof(kGamebryo) - 1)) {
        return lowercase_extension(filename_hint) == ".kf" ? AssetFormat::KF : AssetFormat::NIF;
    }
    return AssetFormat::Unknown;
}

AssetFormat AssetFormatDetector::detect_file(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) return AssetFormat::Unknown;
    file.seekg(0, std::ios::end);
    const auto length = file.tellg();
    if (length <= 0) return AssetFormat::Unknown;
    file.seekg(0, std::ios::beg);
    const size_t header_size = std::min<size_t>(static_cast<size_t>(length), 256);
    std::vector<uint8_t> data(header_size);
    file.read(reinterpret_cast<char*>(data.data()), static_cast<std::streamsize>(data.size()));
    if (!file) return AssetFormat::Unknown;
    return detect(data, path);
}

} // namespace sunder
