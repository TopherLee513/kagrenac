#pragma once

#include <godot_cpp/variant/dictionary.hpp>

#include <keening/tes4/records.hpp>

#include <cstdint>

namespace wraithguard::godot {

/** Convert a resolved TES4-family CELL environment into an owned Godot value. */
[[nodiscard]] ::godot::Dictionary build_tes4_cell_environment(
    const keening::tes4::WorldData& world, uint32_t cell_form_id);

/** Convert a resolved TES4-family WTHR palette into an owned Godot value. */
[[nodiscard]] ::godot::Dictionary build_tes4_weather(
    const keening::tes4::WorldData& world, uint32_t weather_form_id);

} // namespace wraithguard::godot
