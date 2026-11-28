/**
 * @file sunder/include/sunder/convert.hpp
 * @brief convert.
 */

// sunder/include/sunder/convert.hpp
// Uniform convert API: always (input_path, output_path). No hidden globals.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace sunder {

struct ConvertResult {
    bool ok = false;
    std::string error;
    std::string output_path;
    std::uint64_t bytes_in = 0;
    std::uint64_t bytes_out = 0;
};

/** DDS → PNG (or path extension decides). */
ConvertResult convert_dds(const std::string& input_file, const std::string& output_file);

/** TGA → PNG */
ConvertResult convert_tga(const std::string& input_file, const std::string& output_file);

/** NIF → glTF (or glb if output ends with .glb) */
ConvertResult convert_nif(const std::string& input_file, const std::string& output_file);

/** BIK → ogv/mp4/webm (extension of output_file) */
ConvertResult convert_bik(const std::string& input_file, const std::string& output_file);

/** Dispatch by input extension (.dds .tga .nif .bik). */
ConvertResult convert_auto(const std::string& input_file, const std::string& output_file);

/** In-memory image bytes → PNG file. */
ConvertResult convert_image_bytes(const std::vector<std::uint8_t>& data,
                                  const std::string& output_png,
                                  const std::string& hint_ext /* ".dds" / ".tga" */);

} // namespace sunder
