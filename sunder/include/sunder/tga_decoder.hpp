#pragma once

/**
 * @file sunder/include/sunder/tga_decoder.hpp
 * @brief TGA image decoding into standard image data.
 */


#include <cstdint>
#include <vector>

namespace sunder {

bool decode_tga(const std::vector<uint8_t>& data,
                int& width, int& height, int& channels,
                std::vector<uint8_t>& pixels);

bool is_tga(const std::vector<uint8_t>& data);

} // namespace sunder