#include <wraithguard/tes4_environment_builder.hpp>

#include <wraithguard/core/tes4_environment.hpp>

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/packed_color_array.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/variant.hpp>

namespace wraithguard::godot {
namespace {

::godot::Color convert_color(const types::Color& color) {
    return {color.r, color.g, color.b, color.a};
}

::godot::Dictionary weather_dictionary(const tes4::WeatherDescription& weather) {
    ::godot::Dictionary result;
    result[::godot::Variant(::godot::String::utf8("form_id"))] = static_cast<int64_t>(weather.form_id);
    result[::godot::Variant(::godot::String::utf8("editor_id"))] = ::godot::String::utf8(weather.editor_id.c_str());
    result[::godot::Variant(::godot::String::utf8("time_of_day_count"))] = weather.time_of_day_count;

    ::godot::PackedInt32Array image_space;
    for (const auto id : weather.image_space_modifiers)
        image_space.append(static_cast<int32_t>(id));
    result[::godot::Variant(::godot::String::utf8("image_space_modifiers"))] = image_space;

    ::godot::PackedStringArray cloud_textures;
    ::godot::PackedFloat32Array cloud_speeds;
    for (std::size_t layer = 0; layer < weather.cloud_textures.size(); ++layer) {
        cloud_textures.append(::godot::String::utf8(weather.cloud_textures[layer].c_str()));
        cloud_speeds.append(weather.cloud_layer_speeds[layer]);
    }
    result[::godot::Variant(::godot::String::utf8("cloud_textures"))] = cloud_textures;
    result[::godot::Variant(::godot::String::utf8("cloud_layer_speeds"))] = cloud_speeds;

    ::godot::Array cloud_colors;
    for (const auto& layer : weather.cloud_layer_colors) {
        ::godot::PackedColorArray times;
        for (const auto& color : layer) times.append(convert_color(color));
        cloud_colors.append(times);
    }
    result[::godot::Variant(::godot::String::utf8("cloud_layer_colors"))] = cloud_colors;

    ::godot::Array time_colors;
    for (const auto& color_type : weather.time_of_day_colors) {
        ::godot::PackedColorArray times;
        for (const auto& color : color_type) times.append(convert_color(color));
        time_colors.append(times);
    }
    result[::godot::Variant(::godot::String::utf8("time_of_day_colors"))] = time_colors;

    ::godot::PackedFloat32Array fog;
    for (const auto value : weather.fog) fog.append(value);
    result[::godot::Variant(::godot::String::utf8("fog"))] = fog;
    result[::godot::Variant(::godot::String::utf8("wind_speed"))] = weather.wind_speed;
    result[::godot::Variant(::godot::String::utf8("lower_cloud_speed"))] = weather.lower_cloud_speed;
    result[::godot::Variant(::godot::String::utf8("upper_cloud_speed"))] = weather.upper_cloud_speed;
    result[::godot::Variant(::godot::String::utf8("transition_delta"))] = weather.transition_delta;
    result[::godot::Variant(::godot::String::utf8("sun_glare"))] = weather.sun_glare;
    result[::godot::Variant(::godot::String::utf8("sun_damage"))] = weather.sun_damage;
    result[::godot::Variant(::godot::String::utf8("precipitation_fade_in"))] = weather.precipitation_fade_in;
    result[::godot::Variant(::godot::String::utf8("precipitation_fade_out"))] = weather.precipitation_fade_out;
    result[::godot::Variant(::godot::String::utf8("lightning_fade_in"))] = weather.lightning_fade_in;
    result[::godot::Variant(::godot::String::utf8("lightning_fade_out"))] = weather.lightning_fade_out;
    result[::godot::Variant(::godot::String::utf8("lightning_frequency"))] = weather.lightning_frequency;
    result[::godot::Variant(::godot::String::utf8("classification"))] = weather.classification;
    result[::godot::Variant(::godot::String::utf8("lightning_color"))] = convert_color(weather.lightning_color);

    ::godot::Array sounds;
    for (const auto& sound : weather.sounds) {
        ::godot::Dictionary entry;
        entry[::godot::Variant(::godot::String::utf8("sound_id"))] = static_cast<int64_t>(sound.sound_id);
        entry[::godot::Variant(::godot::String::utf8("type"))] = sound.type;
        sounds.append(entry);
    }
    result[::godot::Variant(::godot::String::utf8("sounds"))] = sounds;
    return result;
}

} // namespace

::godot::Dictionary build_tes4_cell_environment(
    const keening::tes4::WorldData& world, uint32_t cell_form_id) {
    ::godot::Dictionary result;
    const auto environment = tes4::resolve_cell_environment(world, cell_form_id);
    if (!environment) return result;

    result[::godot::Variant(::godot::String::utf8("cell_form_id"))] = static_cast<int64_t>(environment->cell_form_id);
    result[::godot::Variant(::godot::String::utf8("worldspace_form_id"))] = static_cast<int64_t>(environment->worldspace_form_id);
    result[::godot::Variant(::godot::String::utf8("interior"))] = environment->interior;
    result[::godot::Variant(::godot::String::utf8("has_water"))] = environment->has_water;
    result[::godot::Variant(::godot::String::utf8("water_height"))] = environment->water_height;
    result[::godot::Variant(::godot::String::utf8("ambient_color"))] = static_cast<int64_t>(environment->ambient_color);
    result[::godot::Variant(::godot::String::utf8("sunlight_color"))] = static_cast<int64_t>(environment->sunlight_color);
    result[::godot::Variant(::godot::String::utf8("fog_color"))] = static_cast<int64_t>(environment->fog_color);
    result[::godot::Variant(::godot::String::utf8("fog_near"))] = environment->fog_near;
    result[::godot::Variant(::godot::String::utf8("fog_far"))] = environment->fog_far;
    result[::godot::Variant(::godot::String::utf8("fog_power"))] = environment->fog_power;
    result[::godot::Variant(::godot::String::utf8("climate_form_id"))] = static_cast<int64_t>(environment->climate_form_id);
    result[::godot::Variant(::godot::String::utf8("water_form_id"))] = static_cast<int64_t>(environment->water_form_id);

    if (environment->climate) {
        ::godot::Dictionary climate;
        climate[::godot::Variant(::godot::String::utf8("form_id"))] = static_cast<int64_t>(environment->climate->form_id);
        climate[::godot::Variant(::godot::String::utf8("editor_id"))] = ::godot::String::utf8(environment->climate->editor_id.c_str());
        climate[::godot::Variant(::godot::String::utf8("sun_texture"))] = ::godot::String::utf8(environment->climate->sun_texture.c_str());
        climate[::godot::Variant(::godot::String::utf8("sun_glare_texture"))] = ::godot::String::utf8(environment->climate->sun_glare_texture.c_str());
        ::godot::PackedByteArray timing;
        for (const auto value : environment->climate->timing) timing.append(value);
        climate[::godot::Variant(::godot::String::utf8("timing"))] = timing;
        ::godot::Array weather_choices;
        for (const auto& choice : environment->climate->weather) {
            ::godot::Dictionary entry;
            entry[::godot::Variant(::godot::String::utf8("weather_id"))] = static_cast<int64_t>(choice.weather_id);
            entry[::godot::Variant(::godot::String::utf8("chance"))] = choice.chance;
            entry[::godot::Variant(::godot::String::utf8("global_id"))] = static_cast<int64_t>(choice.global_id);
            entry[::godot::Variant(::godot::String::utf8("resolved"))] = choice.resolved;
            weather_choices.append(entry);
        }
        climate[::godot::Variant(::godot::String::utf8("weather"))] = weather_choices;
        result[::godot::Variant(::godot::String::utf8("climate"))] = climate;
    }

    if (environment->water) {
        const auto& water = *environment->water;
        ::godot::Dictionary surface;
        surface[::godot::Variant(::godot::String::utf8("form_id"))] = static_cast<int64_t>(water.form_id);
        surface[::godot::Variant(::godot::String::utf8("editor_id"))] = ::godot::String::utf8(water.editor_id.c_str());
        surface[::godot::Variant(::godot::String::utf8("noise_map"))] = ::godot::String::utf8(water.noise_map.c_str());
        surface[::godot::Variant(::godot::String::utf8("material_id"))] = ::godot::String::utf8(water.material_id.c_str());
        surface[::godot::Variant(::godot::String::utf8("has_visual_data"))] = water.has_visual_data;
        surface[::godot::Variant(::godot::String::utf8("shallow_color"))] = convert_color(water.shallow_color);
        surface[::godot::Variant(::godot::String::utf8("deep_color"))] = convert_color(water.deep_color);
        surface[::godot::Variant(::godot::String::utf8("reflection_color"))] = convert_color(water.reflection_color);
        surface[::godot::Variant(::godot::String::utf8("opacity"))] = water.opacity;
        surface[::godot::Variant(::godot::String::utf8("flags"))] = water.flags;
        surface[::godot::Variant(::godot::String::utf8("damage"))] = water.damage;
        surface[::godot::Variant(::godot::String::utf8("sound_id"))] = static_cast<int64_t>(water.sound_id);
        surface[::godot::Variant(::godot::String::utf8("actor_effect_id"))] = static_cast<int64_t>(water.actor_effect_id);
        ::godot::PackedFloat32Array above_fog;
        for (const auto value : water.above_water_fog_distances) above_fog.append(value);
        surface[::godot::Variant(::godot::String::utf8("above_water_fog_distances"))] = above_fog;
        surface[::godot::Variant(::godot::String::utf8("above_water_fog_amount"))] = water.above_water_fog_amount;
        ::godot::PackedFloat32Array underwater_fog;
        for (const auto value : water.underwater_fog) underwater_fog.append(value);
        surface[::godot::Variant(::godot::String::utf8("underwater_fog"))] = underwater_fog;
        ::godot::PackedFloat32Array properties;
        for (const auto value : water.surface_properties) properties.append(value);
        surface[::godot::Variant(::godot::String::utf8("surface_properties"))] = properties;
        surface[::godot::Variant(::godot::String::utf8("normal_uv_scale"))] = water.normal_uv_scale;
        ::godot::PackedFloat32Array noise_scales;
        ::godot::PackedFloat32Array noise_amplitudes;
        ::godot::PackedInt32Array related_water;
        for (const auto value : water.noise_layer_uv_scales) noise_scales.append(value);
        for (const auto value : water.noise_layer_amplitudes) noise_amplitudes.append(value);
        for (const auto value : water.related_water_ids)
            related_water.append(static_cast<int32_t>(value));
        surface[::godot::Variant(::godot::String::utf8("noise_layer_uv_scales"))] = noise_scales;
        surface[::godot::Variant(::godot::String::utf8("noise_layer_amplitudes"))] = noise_amplitudes;
        surface[::godot::Variant(::godot::String::utf8("related_water_ids"))] = related_water;
        result[::godot::Variant(::godot::String::utf8("water"))] = surface;
    }
    return result;
}

::godot::Dictionary build_tes4_weather(
    const keening::tes4::WorldData& world, uint32_t weather_form_id) {
    const auto weather = tes4::resolve_weather(world, weather_form_id);
    return weather ? weather_dictionary(*weather) : ::godot::Dictionary{};
}

} // namespace wraithguard::godot
