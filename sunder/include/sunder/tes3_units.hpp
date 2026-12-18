/**
 * @file sunder/include/sunder/tes3_units.hpp
 * @brief TES3 source-unit dimensions and portable metre conversion.
 */
#pragma once

namespace sunder {

/** TES3 exterior cell edge length in source game units. */
inline constexpr float tes3_cell_size = 8192.0f;

/** Spacing between LAND height samples (65x65 grid over one cell). */
inline constexpr float tes3_land_step = tes3_cell_size / 64.0f;

/** Meters per TES3 source unit for interchange formats that require SI units. */
inline constexpr float tes3_unit_to_meters = 1.0f / 69.99f;

} // namespace sunder
