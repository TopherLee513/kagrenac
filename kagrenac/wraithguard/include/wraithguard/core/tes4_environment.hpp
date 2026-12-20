#pragma once

#include <wraithguard/core/types.hpp>
#include <keening/tes4/records.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <string>

namespace wraithguard::tes4 {

/** Portable water surface data resolved from a TES4-family CELL water link. */
struct WaterSurfaceDescription {
    uint32_t form_id = 0;
    std::string editor_id;
    std::string noise_map;
    std::string material_id;
    bool has_visual_data = false;
    types::Color shallow_color;
    types::Color deep_color;
    types::Color reflection_color;
    float opacity = 0.0f;
    uint8_t flags = 0;
    uint16_t damage = 0;
    uint32_t sound_id = 0;
    uint32_t actor_effect_id = 0;
    std::array<float, 2> above_water_fog_distances{};
    float above_water_fog_amount = 0.0f;
    std::array<float, 3> underwater_fog{};
    std::array<float, 5> surface_properties{};
    float normal_uv_scale = 0.0f;
    std::array<float, 3> noise_layer_uv_scales{};
    std::array<float, 3> noise_layer_amplitudes{};
    std::array<uint32_t, 3> related_water_ids{};
};

/** Resolve a CELL's WATR FormID into portable visual and gameplay properties. */
std::optional<WaterSurfaceDescription> resolve_water_surface(
    const keening::tes4::WorldData& world, keening::tes4::FormID water_form_id);

} // namespace wraithguard::tes4
