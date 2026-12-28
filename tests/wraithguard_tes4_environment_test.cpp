#include <wraithguard/core/tes4_environment.hpp>
#include <wraithguard/core/tes4_terrain.hpp>

#include <cassert>
#include <cmath>
#include <limits>
#include <vector>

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
    first_overlay.alpha_vertices.push_back({663, 0.25f}); // adjacent vertex, different blend
    auto& second_overlay = land.layers.emplace_back();
    second_overlay.texture_id = 103;
    second_overlay.quadrant = 0;
    second_overlay.layer = 2;
    second_overlay.alpha = true;
    second_overlay.alpha_vertices.push_back({662, 0.5f});
    second_overlay.alpha_vertices.push_back({663, 0.75f});
    second_overlay.alpha_vertices.push_back({1089, 1.0f}); // outside the 33x33 LAND grid
    const auto terrain_blend = wraithguard::tes4::resolve_land_quadrant_blend(land, 0);
    const auto& blended_vertex = terrain_blend.vertices[4 * 17 + 2].layers;
    assert(blended_vertex[0].texture_id == 101 && close(blended_vertex[0].weight, 0.25f));
    assert(blended_vertex[1].texture_id == 102 && close(blended_vertex[1].weight, 0.25f));
    assert(blended_vertex[2].texture_id == 103 && close(blended_vertex[2].weight, 0.5f));
    const auto& adjacent_blend = terrain_blend.vertices[4 * 17 + 3].layers;
    for (std::size_t slot = 0; slot < 3; ++slot)
        assert(adjacent_blend[slot].texture_id == blended_vertex[slot].texture_id);
    assert(close(adjacent_blend[0].weight, 0.1875f));
    assert(close(adjacent_blend[1].weight, 0.0625f));
    assert(close(adjacent_blend[2].weight, 0.75f));
    assert(terrain_blend.invalid_vertex_indices == 1);
    assert(wraithguard::tes4::resolve_land_quadrant_blend(land, 4).invalid_vertex_indices == 1);

    keening::tes4::LandRecord layered_land;
    auto& layered_base = layered_land.layers.emplace_back();
    layered_base.texture_id = 200;
    layered_base.quadrant = 0;
    for (uint32_t i = 0; i < wraithguard::tes4::land_max_vertex_layers - 2; ++i) {
        auto& overlay = layered_land.layers.emplace_back();
        overlay.texture_id = 201 + i;
        overlay.quadrant = 0;
        overlay.layer = i + 1;
        overlay.alpha = true;
        overlay.alpha_vertices.push_back({16 * 33, 0.2f}); // quadrant 0's local vertex (0,0)
    }
    const auto eight_layer_blend = wraithguard::tes4::resolve_land_quadrant_blend(layered_land, 0);
    float eight_layer_total = 0.0f;
    for (const auto& layer : eight_layer_blend.vertices[0].layers)
        eight_layer_total += layer.weight;
    assert(close(eight_layer_total, 1.0f));
    assert(eight_layer_blend.truncated_vertex_layers == 0);
    auto& ninth_layer = layered_land.layers.emplace_back();
    ninth_layer.texture_id = 220;
    ninth_layer.quadrant = 0;
    ninth_layer.layer = wraithguard::tes4::land_max_vertex_layers - 1;
    ninth_layer.alpha = true;
    ninth_layer.alpha_vertices.push_back({16 * 33, 0.2f});
    const auto nine_layer_blend = wraithguard::tes4::resolve_land_quadrant_blend(layered_land, 0);
    float nine_layer_total = 0.0f;
    bool ninth_texture_retained = false;
    for (const auto& layer : nine_layer_blend.vertices[0].layers) {
        nine_layer_total += layer.weight;
        ninth_texture_retained = ninth_texture_retained || layer.texture_id == ninth_layer.texture_id;
    }
    assert(close(nine_layer_total, 1.0f));
    assert(ninth_texture_retained);
    assert(nine_layer_blend.truncated_vertex_layers == 0);
    auto& tenth_layer = layered_land.layers.emplace_back();
    tenth_layer.texture_id = 221;
    tenth_layer.quadrant = 0;
    tenth_layer.layer = wraithguard::tes4::land_max_vertex_layers;
    tenth_layer.alpha = true;
    tenth_layer.alpha_vertices.push_back({16 * 33, 0.2f});
    const auto ten_layer_blend = wraithguard::tes4::resolve_land_quadrant_blend(layered_land, 0);
    assert(ten_layer_blend.truncated_vertex_layers == 1);

    land.has_heights = true;
    land.grid_x = 1;
    land.grid_y = -2;
    land.heightmap.resize(wraithguard::tes4::land_grid_vertex_count);
    for (std::size_t i = 0; i < land.heightmap.size(); ++i)
        land.heightmap[i] = static_cast<float>(i);
    const auto terrain_mesh = wraithguard::tes4::build_land_mesh(land);
    assert(terrain_mesh.status == wraithguard::tes4::TerrainMeshStatus::Ready);
    assert(terrain_mesh.vertices.size() == wraithguard::tes4::land_grid_vertex_count);
    assert(terrain_mesh.triangle_indices.size() == 32 * 32 * 6);
    assert(terrain_mesh.vertices.front().x == 4096.0f);
    assert(terrain_mesh.vertices.front().y == -8192.0f);
    assert(terrain_mesh.vertices.back().x == 8192.0f);
    assert(terrain_mesh.vertices.back().y == -4096.0f);
    assert(terrain_mesh.vertices.back().z == 1088.0f);
    assert((std::vector<uint32_t>(terrain_mesh.triangle_indices.begin(),
                                  terrain_mesh.triangle_indices.begin() + 6)
            == std::vector<uint32_t>{0, 1, 33, 1, 34, 33}));
    land.heightmap.pop_back();
    assert(wraithguard::tes4::build_land_mesh(land).status
           == wraithguard::tes4::TerrainMeshStatus::InvalidHeightCount);
    land.heightmap.resize(wraithguard::tes4::land_grid_vertex_count, 0.0f);
    land.heightmap[12] = std::numeric_limits<float>::infinity();
    assert(wraithguard::tes4::build_land_mesh(land).status
           == wraithguard::tes4::TerrainMeshStatus::NonFiniteHeight);

    keening::tes4::WorldData terrain_world;
    keening::tes4::CellRecord terrain_cell;
    terrain_cell.form_id = 0x01000010;
    terrain_cell.land_id = 0x01000011;
    terrain_cell.worldspace_id = 0x01000012;
    terrain_cell.grid_x = 3;
    terrain_cell.grid_y = -4;
    terrain_world.cells.push_back(terrain_cell);
    auto& linked_land = terrain_world.lands.emplace_back();
    linked_land.form_id = terrain_cell.land_id;
    linked_land.cell_id = terrain_cell.form_id;
    linked_land.worldspace_id = terrain_cell.worldspace_id;
    linked_land.grid_x = terrain_cell.grid_x;
    linked_land.grid_y = terrain_cell.grid_y;
    linked_land.has_heights = true;
    linked_land.heightmap.assign(wraithguard::tes4::land_grid_vertex_count, 12.0f);
    constexpr keening::tes4::FormID base_texture_id = 0x01000013;
    constexpr keening::tes4::FormID overlay_texture_id = 0x01000014;
    linked_land.layers.push_back({});
    linked_land.layers.back().texture_id = base_texture_id;
    linked_land.layers.back().quadrant = 2;
    linked_land.layers.push_back({});
    linked_land.layers.back().texture_id = overlay_texture_id;
    linked_land.layers.back().quadrant = 2;
    linked_land.layers.back().layer = 1;
    linked_land.layers.back().alpha = true;
    linked_land.layers.back().alpha_vertices.push_back({0, 0.25f});
    constexpr keening::tes4::FormID texture_set_id = 0x01000015;
    terrain_world.ltex.push_back({});
    terrain_world.ltex.back().form_id = base_texture_id;
    terrain_world.ltex.back().editor_id = "OblivionTerrainTexture";
    terrain_world.ltex.back().texture_path = "Textures/Landscape/oblivion_ground.dds";
    terrain_world.ltex.push_back({});
    terrain_world.ltex.back().form_id = overlay_texture_id;
    terrain_world.ltex.back().editor_id = "FalloutTerrainTexture";
    terrain_world.ltex.back().texture_path = "Textures/EditorIcons/fallout_editor.dds";
    terrain_world.ltex.back().texture_set_id = texture_set_id;
    auto& texture_set = terrain_world.texture_sets.emplace_back();
    texture_set.form_id = texture_set_id;
    texture_set.texture_paths = {"Textures/Landscape/fallout_ground.dds",
                                 "Textures/Landscape/fallout_ground_n.dds"};
    terrain_world.lands_by_id[linked_land.form_id] = &linked_land;
    terrain_world.lands_by_cell_id[terrain_cell.form_id] = &linked_land;
    const auto cell_terrain = wraithguard::tes4::resolve_cell_terrain(
        terrain_world, terrain_world.cells.front());
    assert(cell_terrain.cell_id == terrain_cell.form_id);
    assert(cell_terrain.land_id == linked_land.form_id);
    assert(cell_terrain.mesh.status == wraithguard::tes4::TerrainMeshStatus::Ready);
    assert(cell_terrain.quadrant_blends[2].vertices[0].layers[0].texture_id == base_texture_id);
    assert(cell_terrain.terrain_textures.size() == 2);
    assert(cell_terrain.terrain_textures.at(base_texture_id).texture_paths.front() ==
           terrain_world.ltex[0].texture_path);
    assert(cell_terrain.terrain_textures.at(overlay_texture_id).texture_paths ==
           texture_set.texture_paths);
    assert(cell_terrain.diagnostics.empty());
    terrain_world.lands_by_id.clear();
    const auto fallback_cell_terrain = wraithguard::tes4::resolve_cell_terrain(
        terrain_world, terrain_world.cells.front());
    assert(fallback_cell_terrain.mesh.status == wraithguard::tes4::TerrainMeshStatus::Ready);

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

    auto& weather_source = world.weathers.emplace_back();
    weather_source.form_id = 0x01000050;
    weather_source.editor_id = "RainyDay";
    weather_source.image_space_modifiers = {1, 2, 3, 4, 5, 6};
    weather_source.cloud_textures = {"cloud0.dds", "cloud1.dds", "cloud2.dds", "cloud3.dds"};
    weather_source.cloud_layer_speeds = {0, 51, 128, 255};
    weather_source.cloud_layer_colors[2][1] = {25, 50, 75, 100};
    weather_source.time_of_day_count = 6;
    weather_source.time_of_day_colors[4][2] = {125, 150, 175, 200};
    weather_source.time_of_day_colors[9][5] = {210, 220, 230, 240};
    weather_source.fog = {10.0f, 20.0f, 30.0f, 40.0f, 0.5f, 0.75f};
    weather_source.wind_speed = 80;
    weather_source.lower_cloud_speed = 12;
    weather_source.upper_cloud_speed = 24;
    weather_source.transition_delta = 32;
    weather_source.sun_glare = 40;
    weather_source.sun_damage = 48;
    weather_source.precipitation_fade_in = 56;
    weather_source.precipitation_fade_out = 64;
    weather_source.lightning_fade_in = 72;
    weather_source.lightning_fade_out = 80;
    weather_source.lightning_frequency = 88;
    weather_source.classification = 3;
    weather_source.lightning_color = {200, 180, 160};
    weather_source.sounds = {{0x01000051, 1}, {0x01000052, 3}};
    world.weathers_by_id[weather_source.form_id] = &weather_source;

    auto& climate_source = world.climates.emplace_back();
    climate_source.form_id = 0x01000060;
    climate_source.editor_id = "Temperate";
    climate_source.weather = {{weather_source.form_id, 65, 0}, {0x01000099, 35, 0x01000098}};
    climate_source.sun_texture = "textures/sun.dds";
    climate_source.sun_glare_texture = "textures/glare.dds";
    climate_source.timing = {5, 7, 18, 20, 12, 8};
    world.climates_by_id[climate_source.form_id] = &climate_source;

    auto& worldspace = world.worldspaces.emplace_back();
    worldspace.form_id = 0x01000070;
    worldspace.climate_id = climate_source.form_id;
    worldspace.water_type_id = source.form_id;
    world.worldspaces_by_id[worldspace.form_id] = &worldspace;
    auto& cell = world.cells.emplace_back();
    cell.form_id = 0x01000080;
    cell.worldspace_id = worldspace.form_id;
    cell.is_interior = false;
    cell.has_water = true;
    cell.water_height = 64.0f;
    cell.ambient_color = 0x102030;
    cell.sunlight_color = 0x405060;
    cell.fog_color = 0x708090;
    cell.fog_near = 100.0f;
    cell.fog_far = 900.0f;
    cell.fog_power = 0.65f;
    world.cells_by_id[cell.form_id] = &cell;

    const auto weather = wraithguard::tes4::resolve_weather(world, weather_source.form_id);
    assert(weather.has_value());
    assert(weather->form_id == weather_source.form_id && weather->editor_id == "RainyDay");
    assert(weather->image_space_modifiers == (std::array<uint32_t, 6>{1, 2, 3, 4, 5, 6}));
    assert(weather->time_of_day_count == 6);
    assert(weather->cloud_textures == weather_source.cloud_textures);
    assert(close(weather->cloud_layer_speeds[2], 128.0f / 2550.0f));
    assert(close(weather->cloud_layer_colors[2][1].r, 25.0f / 255.0f));
    assert(close(weather->cloud_layer_colors[2][1].a, 100.0f / 255.0f));
    assert(close(weather->time_of_day_colors[4][2].b, 175.0f / 255.0f));
    assert(close(weather->time_of_day_colors[9][5].g, 220.0f / 255.0f));
    assert(weather->fog == weather_source.fog && weather->wind_speed == 80);
    assert(weather->precipitation_fade_in == 56 && weather->lightning_frequency == 88);
    assert(close(weather->lightning_color.g, 180.0f / 255.0f));
    assert(weather->sounds.size() == 2 && weather->sounds[1].sound_id == 0x01000052
        && weather->sounds[1].type == 3);
    const auto climate = wraithguard::tes4::resolve_climate(world, climate_source.form_id);
    assert(climate.has_value() && climate->editor_id == "Temperate");
    assert(climate->weather.size() == 2 && climate->weather[0].resolved
        && climate->weather[0].chance == 65 && !climate->weather[1].resolved);
    assert(climate->sun_texture == "textures/sun.dds"
        && climate->sun_glare_texture == "textures/glare.dds"
        && climate->timing == (std::array<uint8_t, 6>{5, 7, 18, 20, 12, 8}));
    assert(!wraithguard::tes4::resolve_weather(world, 0));
    assert(!wraithguard::tes4::resolve_climate(world, 0x01000099));
    const auto cell_environment = wraithguard::tes4::resolve_cell_environment(world, cell.form_id);
    assert(cell_environment.has_value() && !cell_environment->interior);
    assert(cell_environment->climate_form_id == climate_source.form_id
        && cell_environment->water_form_id == source.form_id);
    assert(cell_environment->climate.has_value() && cell_environment->water.has_value());
    assert(cell_environment->has_water && cell_environment->water_height == 64.0f);
    assert(cell_environment->ambient_color == 0x102030
        && cell_environment->sunlight_color == 0x405060
        && cell_environment->fog_color == 0x708090);
    assert(cell_environment->fog_near == 100.0f && cell_environment->fog_far == 900.0f
        && cell_environment->fog_power == 0.65f);
    assert(!wraithguard::tes4::resolve_cell_environment(world, 0x01000099));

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
