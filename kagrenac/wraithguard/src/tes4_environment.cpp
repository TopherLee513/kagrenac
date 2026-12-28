#include <wraithguard/core/tes4_environment.hpp>

#include <algorithm>
#include <cstddef>

namespace wraithguard::tes4 {
namespace {

types::Color rgba(const keening::tes4::WeatherRgba& color) {
    constexpr float scale = 1.0f / 255.0f;
    return {
        color[0] * scale,
        color[1] * scale,
        color[2] * scale,
        color[3] * scale,
    };
}

types::Color rgb(const std::array<uint8_t, 3>& color) {
    constexpr float scale = 1.0f / 255.0f;
    return {color[0] * scale, color[1] * scale, color[2] * scale, 1.0f};
}

} // namespace

std::optional<WeatherDescription> resolve_weather(
    const keening::tes4::WorldData& world, keening::tes4::FormID weather_form_id) {
    const auto found = world.weathers_by_id.find(weather_form_id);
    if (weather_form_id == 0 || found == world.weathers_by_id.end() || found->second == nullptr)
        return std::nullopt;

    const auto& source = *found->second;
    WeatherDescription result;
    result.form_id = source.form_id;
    result.editor_id = source.editor_id;
    result.image_space_modifiers = source.image_space_modifiers;
    result.time_of_day_count = source.time_of_day_count;
    result.cloud_textures = source.cloud_textures;
    for (std::size_t i = 0; i < result.cloud_layer_speeds.size(); ++i)
        result.cloud_layer_speeds[i] = static_cast<float>(source.cloud_layer_speeds[i]) / 2550.0f;
    for (std::size_t layer = 0; layer < result.cloud_layer_colors.size(); ++layer)
        for (std::size_t time = 0; time < result.cloud_layer_colors[layer].size(); ++time)
            result.cloud_layer_colors[layer][time] = rgba(source.cloud_layer_colors[layer][time]);
    for (std::size_t color = 0; color < result.time_of_day_colors.size(); ++color)
        for (std::size_t time = 0; time < std::min<std::size_t>(source.time_of_day_count,
                                                                result.time_of_day_colors[color].size()); ++time)
            result.time_of_day_colors[color][time] = rgba(source.time_of_day_colors[color][time]);
    result.fog = source.fog;
    result.wind_speed = source.wind_speed;
    result.lower_cloud_speed = source.lower_cloud_speed;
    result.upper_cloud_speed = source.upper_cloud_speed;
    result.transition_delta = source.transition_delta;
    result.sun_glare = source.sun_glare;
    result.sun_damage = source.sun_damage;
    result.precipitation_fade_in = source.precipitation_fade_in;
    result.precipitation_fade_out = source.precipitation_fade_out;
    result.lightning_fade_in = source.lightning_fade_in;
    result.lightning_fade_out = source.lightning_fade_out;
    result.lightning_frequency = source.lightning_frequency;
    result.classification = source.classification;
    result.lightning_color = rgb(source.lightning_color);
    result.sounds.reserve(source.sounds.size());
    for (const auto& sound : source.sounds)
        result.sounds.push_back({sound.sound_id, sound.type});
    return result;
}

std::optional<ClimateDescription> resolve_climate(
    const keening::tes4::WorldData& world, keening::tes4::FormID climate_form_id) {
    const auto found = world.climates_by_id.find(climate_form_id);
    if (climate_form_id == 0 || found == world.climates_by_id.end() || found->second == nullptr)
        return std::nullopt;

    const auto& source = *found->second;
    ClimateDescription result;
    result.form_id = source.form_id;
    result.editor_id = source.editor_id;
    result.sun_texture = source.sun_texture;
    result.sun_glare_texture = source.sun_glare_texture;
    result.timing = source.timing;
    result.weather.reserve(source.weather.size());
    for (const auto& entry : source.weather) {
        result.weather.push_back({entry.weather_id, entry.chance, entry.global_id,
            world.weathers_by_id.contains(entry.weather_id)
                && world.weathers_by_id.at(entry.weather_id) != nullptr});
    }
    return result;
}

std::optional<WaterSurfaceDescription> resolve_water_surface(
    const keening::tes4::WorldData& world, keening::tes4::FormID water_form_id) {
    const auto found = world.waters_by_id.find(water_form_id);
    if (water_form_id == 0 || found == world.waters_by_id.end() || found->second == nullptr)
        return std::nullopt;

    const auto& source = *found->second;
    WaterSurfaceDescription result;
    result.form_id = source.form_id;
    result.editor_id = source.editor_id;
    result.noise_map = source.noise_map;
    result.material_id = source.material_id;
    result.has_visual_data = source.raw_visual_data.size() == 196;
    result.shallow_color = rgba(source.colors[0]);
    result.deep_color = rgba(source.colors[1]);
    result.reflection_color = rgba(source.colors[2]);
    result.opacity = static_cast<float>(source.opacity) / 255.0f;
    result.flags = source.flags;
    result.damage = source.damage;
    result.sound_id = source.sound_id;
    result.actor_effect_id = source.actor_effect_id;
    result.above_water_fog_distances = source.above_water_fog_distances;
    result.above_water_fog_amount = source.above_water_fog_amount;
    result.underwater_fog = source.underwater_fog;
    result.surface_properties = source.surface_properties;
    result.normal_uv_scale = source.normal_uv_scale;
    result.noise_layer_uv_scales = source.noise_layer_uv_scales;
    result.noise_layer_amplitudes = source.noise_layer_amplitudes;
    for (std::size_t i = 0; i < result.related_water_ids.size(); ++i)
        result.related_water_ids[i] = source.related_water_ids[i];
    return result;
}

std::optional<CellEnvironmentDescription> resolve_cell_environment(
    const keening::tes4::WorldData& world, keening::tes4::FormID cell_form_id) {
    const auto cell_found = world.cells_by_id.find(cell_form_id);
    if (cell_form_id == 0 || cell_found == world.cells_by_id.end() || cell_found->second == nullptr)
        return std::nullopt;

    const auto& cell = *cell_found->second;
    CellEnvironmentDescription result;
    result.cell_form_id = cell.form_id;
    result.worldspace_form_id = cell.worldspace_id;
    result.interior = cell.is_interior;
    result.has_water = cell.has_water;
    result.water_height = cell.water_height;
    result.ambient_color = cell.ambient_color;
    result.sunlight_color = cell.sunlight_color;
    result.fog_color = cell.fog_color;
    result.fog_near = cell.fog_near;
    result.fog_far = cell.fog_far;
    result.fog_power = cell.fog_power;

    const keening::tes4::WorldspaceRecord* worldspace = nullptr;
    if (const auto found = world.worldspaces_by_id.find(cell.worldspace_id);
        found != world.worldspaces_by_id.end()) worldspace = found->second;
    result.climate_form_id = cell.climate_id != 0 ? cell.climate_id
        : worldspace ? worldspace->climate_id : 0;
    result.water_form_id = cell.water_type_id != 0 ? cell.water_type_id
        : worldspace ? worldspace->water_type_id : 0;
    result.climate = resolve_climate(world, result.climate_form_id);
    result.water = resolve_water_surface(world, result.water_form_id);
    return result;
}

} // namespace wraithguard::tes4
