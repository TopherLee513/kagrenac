/**
 * @file keening/include/keening/tes4/types.hpp
 * @brief TES4-family record and identifier types.
 */

// keening/include/keening/tes4/types.hpp
#pragma once

#include <cstdint>
#include <string>
#include "keening/core/types.hpp"

namespace keening::tes4 {

// Use type alias only - no struct definition
using FormID = keening::FormID;
using EditorID = std::string;
using ModelPath = std::string;
using TexturePath = std::string;
using SoundPath = std::string;

// Game constants
constexpr int LAND_SIZE = 33;  // Oblivion uses 33x33 heightmap
constexpr int LAND_SAMPLES = LAND_SIZE * LAND_SIZE;
constexpr float CELL_SIZE = 4096.0f;  // Oblivion cell size

} // namespace keening::tes4
