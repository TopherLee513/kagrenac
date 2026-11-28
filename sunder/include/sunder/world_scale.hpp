/**
 * @file sunder/include/sunder/world_scale.hpp
 * @brief Single TES3 → Godot / meters scale used by baked export and Godowind stream.
 *
 * Morrowind exterior cells are 8192 game units on a side. Dumping those into
 * Godot 1:1 makes tiles enormous. Every LAND height, XZ placement, REFR
 * position, NIF translation, collision transform, and camera default must use
 * the same constant — never scale height and forget horizontal.
 *
 * OpenMW-style mapping: metres per TES unit ≈ 1/69.99.
 */
#pragma once

namespace sunder {

/** Metres (Godot units) per TES3 game unit. Named constant — do not hardcode. */
inline constexpr float tes3_to_godot = 1.0f / 69.99f;

/** TES3 exterior cell edge length in game units. */
inline constexpr float tes3_cell_size = 8192.0f;

/** Spacing between LAND height samples (65×65 grid over one cell). */
inline constexpr float tes3_land_step = tes3_cell_size / 64.0f;

/** Cell edge length in Godot metres after @ref tes3_to_godot. */
inline constexpr float godot_cell_size = tes3_cell_size * tes3_to_godot;

/** Convert a TES3 length/position component to Godot metres. */
inline constexpr float to_godot(float tes_units) noexcept {
    return tes_units * tes3_to_godot;
}

} // namespace sunder
