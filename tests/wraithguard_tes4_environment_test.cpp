#include <wraithguard/core/tes4_environment.hpp>
#include <wraithguard/core/tes4_terrain.hpp>

#include <cassert>
#include <cmath>

static bool close(float actual, float expected) {
    return std::abs(actual - expected) < 0.000001f;
}

int main() {
    keening::tes4::LandRecord land;
    auto& base_layer = land.layers.emplace_back();
    base_layer.texture_id = 101;
    base_layer.quadrant = 0;
    base_layer.layer = 0;
    auto& first_overlay = land.layers.emplace_back();
    first_overlay.texture_id = 102;
    first_overlay.quadrant = 0;
    first_overlay.layer = 1;
    first_overlay.alpha = true;
    first_overlay.alpha_vertices.push_back({662, 0.5f}); // global grid vertex (2,20)
    auto& second_overlay = land.layers.emplace_back();
    second_overlay.texture_id = 103;
    second_overlay.quadrant = 0;
    second_overlay.layer = 2;
    second_overlay.alpha = true;
    second_overlay.alpha_vertices.push_back({662, 0.5f});
    second_overlay.alpha_vertices.push_back({1089, 1.0f}); // outside the 33x33 LAND grid
    const auto terrain_blend = wraithguard::tes4::resolve_land_quadrant_blend(land, 0);
    const auto& blended_vertex = terrain_blend.vertices[4 * 17 + 2].layers;
    assert(blended_vertex[0].texture_id == 103 && close(blended_vertex[0].weight, 0.5f));
    assert(blended_vertex[1].texture_id == 101 && close(blended_vertex[1].weight, 0.25f));
    assert(blended_vertex[2].texture_id == 102 && close(blended_vertex[2].weight, 0.25f));
    assert(terrain_blend.invalid_vertex_indices == 1);
    assert(wraithguard::tes4::resolve_land_quadrant_blend(land, 4).invalid_vertex_indices == 1);

    keening::tes4::WorldData world;
    auto& source = world.waters.emplace_back();
    source.form_id = 0x01000042;
    source.raw_visual_data.resize(196);
    source.editor_id = "WastelandWater";
    source.noise_map = "textures/water/noise.dds";
    source.material_id = "Metal";
    source.opacity = 192;
    source.flags = 0x03;
    source.damage = 12;
    source.sound_id = 0x01000043;
    source.actor_effect_id = 0x01000044;
    source.colors[0] = {64, 128, 192, 255};
    source.colors[1] = {10, 20, 30, 40};
    source.colors[2] = {200, 180, 160, 140};
    source.above_water_fog_distances = {25.0f, 500.0f};
    source.above_water_fog_amount = 0.4f;
    source.underwater_fog = {0.7f, 5.0f, 100.0f};
    source.surface_properties = {0.2f, 0.8f, 1.1f, 40.0f, 0.6f};
    source.normal_uv_scale = 2.0f;
    source.noise_layer_uv_scales = {1.0f, 2.0f, 3.0f};
    source.noise_layer_amplitudes = {0.1f, 0.2f, 0.3f};
    source.related_water_ids = {0x01000045, 0x01000046, 0x01000047};
    world.waters_by_id[source.form_id] = &source;

    const auto surface = wraithguard::tes4::resolve_water_surface(world, source.form_id);
    assert(surface.has_value());
    assert(surface->form_id == source.form_id && surface->editor_id == "WastelandWater");
    assert(surface->noise_map == source.noise_map && surface->material_id == source.material_id);
    assert(surface->has_visual_data);
    assert(close(surface->shallow_color.r, 64.0f / 255.0f));
    assert(close(surface->shallow_color.g, 128.0f / 255.0f));
    assert(close(surface->shallow_color.b, 192.0f / 255.0f));
    assert(close(surface->shallow_color.a, 1.0f));
    assert(close(surface->deep_color.r, 10.0f / 255.0f));
    assert(close(surface->deep_color.g, 20.0f / 255.0f));
    assert(close(surface->deep_color.b, 30.0f / 255.0f));
    assert(close(surface->deep_color.a, 40.0f / 255.0f));
    assert(close(surface->opacity, 192.0f / 255.0f));
    assert(surface->flags == 3 && surface->damage == 12);
    assert(surface->sound_id == 0x01000043 && surface->actor_effect_id == 0x01000044);
    assert(surface->above_water_fog_distances == (std::array<float, 2>{25.0f, 500.0f}));
    assert(surface->above_water_fog_amount == 0.4f);
    assert(surface->underwater_fog == (std::array<float, 3>{0.7f, 5.0f, 100.0f}));
    assert(surface->surface_properties == (std::array<float, 5>{0.2f, 0.8f, 1.1f, 40.0f, 0.6f}));
    assert(surface->normal_uv_scale == 2.0f);
    assert(surface->noise_layer_uv_scales == (std::array<float, 3>{1.0f, 2.0f, 3.0f}));
    assert(surface->noise_layer_amplitudes == (std::array<float, 3>{0.1f, 0.2f, 0.3f}));
    assert(surface->related_water_ids == (std::array<uint32_t, 3>{0x01000045, 0x01000046, 0x01000047}));
    assert(!wraithguard::tes4::resolve_water_surface(world, 0));
    assert(!wraithguard::tes4::resolve_water_surface(world, 0x01000099));
    return 0;
}
