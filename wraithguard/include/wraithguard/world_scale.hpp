/**
 * @file wraithguard/include/wraithguard/world_scale.hpp
 * @brief Re-export of the shared TES3→Godot scale for Wraithguard callers.
 *
 * The authoritative constant lives in sunder/world_scale.hpp so Sunder terrain
 * conversion, Wraithguard scene export, and Godowind streaming share one value.
 */
#pragma once

#include <sunder/world_scale.hpp>

namespace wraithguard {

using sunder::tes3_to_godot;
using sunder::tes3_cell_size;
using sunder::tes3_land_step;
using sunder::godot_cell_size;
using sunder::to_godot;

} // namespace wraithguard
