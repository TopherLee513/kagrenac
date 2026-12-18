/**
 * @file wraithguard/include/wraithguard/world_scale.hpp
 * @brief TES3 source-unit conversion at the Godot adapter boundary.
 *
 * Sunder exposes game-space dimensions and portable conversion options. This
 * adapter chooses meters as Godot's world units and owns the target-specific
 * names and conversion helpers.
 */
#pragma once

#include <sunder/tes3_units.hpp>

namespace wraithguard {

inline constexpr float tes3_to_godot = sunder::tes3_unit_to_meters;
using sunder::tes3_cell_size;
using sunder::tes3_land_step;

inline constexpr float godot_cell_size = tes3_cell_size * tes3_to_godot;

inline constexpr float to_godot(float tes_units) noexcept {
    return tes_units * tes3_to_godot;
}

} // namespace wraithguard
