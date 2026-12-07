#include "sunder/asset_exporter.hpp"
#include "sunder/asset_format.hpp"

#include <cassert>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

int main() {
    sunder::AssetExporter exporter;
    assert(sunder::AssetFormatDetector::detect({}) == sunder::AssetFormat::Unknown);
    assert(sunder::AssetFormatDetector::detect({'B', 'S', 'A', 0}) == sunder::AssetFormat::TES4BSA);
    assert(sunder::AssetFormatDetector::detect({0, 1, 0, 0}) == sunder::AssetFormat::TES3BSA);
    assert(sunder::AssetFormatDetector::detect({'B', 'I', 'K', 'f'}) == sunder::AssetFormat::BIK);
    assert(sunder::AssetFormatDetector::detect({'B', 'I', 'K', 'b'}) == sunder::AssetFormat::BIK);
    assert(sunder::AssetFormatDetector::detect({'B', 'I', 'K', 'i'}) == sunder::AssetFormat::BIK);

    std::vector<uint8_t> nif{'N','e','t','I','m','m','e','r','s','e',' ','F','i','l','e',' ','F','o','r','m','a','t'};
    assert(sunder::AssetFormatDetector::detect(nif, "renamed.dat") == sunder::AssetFormat::NIF);
    assert(sunder::AssetFormatDetector::detect(nif, "renamed.KF") == sunder::AssetFormat::KF);
    assert(exporter.detect_type(nif, "renamed.dat") == sunder::AssetExporter::AssetType::NIF);
    assert(exporter.detect_type(nif, "renamed.KF") == sunder::AssetExporter::AssetType::KF);

    std::vector<uint8_t> dds{'D','D','S',' '};
    assert(sunder::AssetFormatDetector::detect(dds, "wrong.tga") == sunder::AssetFormat::DDS);
    assert(exporter.detect_type(dds, "wrong.tga") == sunder::AssetExporter::AssetType::Texture);
    std::vector<uint8_t> tga(18, 0);
    tga[2] = 2;
    assert(sunder::AssetFormatDetector::detect(tga, "wrong.dds") == sunder::AssetFormat::TGA);
    assert(exporter.detect_type(tga, "wrong.dds") == sunder::AssetExporter::AssetType::Texture);

    const auto temp = std::filesystem::temp_directory_path() / "sunder-signature-detection.bik";
    {
        std::ofstream file(temp, std::ios::binary);
        const char signature[] = "BIKb\0\0\0\0";
        file.write(signature, sizeof(signature) - 1);
    }
    assert(sunder::AssetFormatDetector::detect_file(temp.string()) == sunder::AssetFormat::BIK);
    assert(exporter.detect_type(temp.string()) == sunder::AssetExporter::AssetType::Video);
    std::filesystem::remove(temp);
    return 0;
}
