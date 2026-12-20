#include <wraithguard/core/tes4_environment.hpp>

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

} // namespace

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

} // namespace wraithguard::tes4
