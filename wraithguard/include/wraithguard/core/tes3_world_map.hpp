#pragma once

/**
 * @file wraithguard/core/tes3_world_map.hpp
 * @brief Portable Vvardenfell paper-map contract.
 *
 * The relative path is under the engine user-data root. Godot resolves it as
 * `user://data_files/tes3/Morrowind-300.jpg`. Other ports use the same relative
 * path under their own user directory. The source is the square-pixel 300 dpi
 * archive.org scan (5409×6298). Cell coordinates are a fitted overlay on that
 * painted poster: image Y grows south and cell Y grows north.
 */

namespace wraithguard::tes3 {

inline constexpr char kPaperMapRelativePath[] = "data_files/tes3/Morrowind-300.jpg";
inline constexpr char kPaperMapSourceUrl[] =
    "https://dn721601.ca.archive.org/0/items/morrowind-map/Morrowind-300.jpg";

inline constexpr float kPaperMapRefWidth = 5409.0f;
inline constexpr float kPaperMapRefHeight = 6298.0f;
inline constexpr float kPaperMapOriginX = 2309.7583f;
inline constexpr float kPaperMapOriginY = 4003.2745f;
inline constexpr float kPaperMapScaleX = 133.1703f;
inline constexpr float kPaperMapScaleY = -130.5002f;

}  // namespace wraithguard::tes3
