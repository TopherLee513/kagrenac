#pragma once

#include <wraithguard/core/types.hpp>
#include <keening/tes4/records.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace wraithguard::tes4 {

struct WeatherSoundDescription {
    uint32_t sound_id = 0;
    uint32_t type = 0;
};

/** Portable TES4-family WTHR values with RGBA bytes normalized to 0..1 colors. */
struct WeatherDescription {
    uint32_t form_id = 0;
    std::string editor_id;
    std::array<uint32_t, 6> image_space_modifiers{};
    std::array<std::string, 4> cloud_textures;
    std::array<float, 4> cloud_layer_speeds{};
    std::array<std::array<types::Color, 4>, 4> cloud_layer_colors{};
    std::array<std::array<types::Color, 6>, 10> time_of_day_colors{};
    uint8_t time_of_day_count = 4;
    std::array<float, 6> fog{};
    uint8_t wind_speed = 0;
    uint8_t lower_cloud_speed = 0;
    uint8_t upper_cloud_speed = 0;
    uint8_t transition_delta = 0;
    uint8_t sun_glare = 0;
    uint8_t sun_damage = 0;
    uint8_t precipitation_fade_in = 0;
    uint8_t precipitation_fade_out = 0;
    uint8_t lightning_fade_in = 0;
    uint8_t lightning_fade_out = 0;
    uint8_t lightning_frequency = 0;
    uint8_t classification = 0;
    types::Color lightning_color;
    std::vector<WeatherSoundDescription> sounds;
};

struct ClimateWeatherDescription {
    uint32_t weather_id = 0;
    int32_t chance = 0;
    uint32_t global_id = 0;
    bool resolved = false;
};

/** Portable TES4-family CLMT weather weights and solar/moon timing metadata. */
struct ClimateDescription {
    uint32_t form_id = 0;
    std::string editor_id;
    std::vector<ClimateWeatherDescription> weather;
    std::string sun_texture;
    std::string sun_glare_texture;
    std::array<uint8_t, 6> timing{};
};

[[nodiscard]] std::optional<WeatherDescription> resolve_weather(
    const keening::tes4::WorldData& world, keening::tes4::FormID weather_form_id);
[[nodiscard]] std::optional<ClimateDescription> resolve_climate(
    const keening::tes4::WorldData& world, keening::tes4::FormID climate_form_id);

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

/** Resolved environment selectors and CELL lighting/fog for a TES4-family cell. */
struct CellEnvironmentDescription {
    uint32_t cell_form_id = 0;
    uint32_t worldspace_form_id = 0;
    uint32_t climate_form_id = 0;
    uint32_t water_form_id = 0;
    bool interior = true;
    bool has_water = false;
    float water_height = 0.0f;
    uint32_t ambient_color = 0;
    uint32_t sunlight_color = 0;
    uint32_t fog_color = 0;
    float fog_near = 0.0f;
    float fog_far = 0.0f;
    float fog_power = 0.0f;
    std::optional<ClimateDescription> climate;
    std::optional<WaterSurfaceDescription> water;
};

/** Resolve a CELL's WATR FormID into portable visual and gameplay properties. */
std::optional<WaterSurfaceDescription> resolve_water_surface(
    const keening::tes4::WorldData& world, keening::tes4::FormID water_form_id);
[[nodiscard]] std::optional<CellEnvironmentDescription> resolve_cell_environment(
    const keening::tes4::WorldData& world, keening::tes4::FormID cell_form_id);

} // namespace wraithguard::tes4
