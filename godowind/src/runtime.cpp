#include <wraithguard/core/tes3_world_map.hpp>
#include <wraithguard/tes3_transform.hpp>
/**
 * @file runtime.cpp
 * @brief GodowindRuntime — stream Data Files into live Godot nodes.
 */

#include "godowind/runtime.hpp"
#include "godowind/kagrenac_bridge.hpp"
#include "godowind/runtime_cache.hpp"
#include <keening/core/save_game.hpp>
#include <godot_cpp/core/memory.hpp>

#include <godot_cpp/classes/box_mesh.hpp>
#include <godot_cpp/classes/box_shape3d.hpp>
#include <godot_cpp/classes/capsule_shape3d.hpp>
#include <godot_cpp/classes/area3d.hpp>
#include <godot_cpp/classes/cylinder_mesh.hpp>
#include <godot_cpp/classes/dir_access.hpp>
#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/static_body3d.hpp>
#include <godot_cpp/classes/collision_shape3d.hpp>
#include <godot_cpp/classes/concave_polygon_shape3d.hpp>
#include <godot_cpp/classes/omni_light3d.hpp>
#include <godot_cpp/classes/plane_mesh.hpp>
#include <godot_cpp/classes/rendering_server.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/packed_scene.hpp>
#include <godot_cpp/classes/project_settings.hpp>
#include <godot_cpp/classes/sphere_mesh.hpp>
#include <godot_cpp/classes/audio_stream.hpp>
#include <godot_cpp/classes/audio_stream_wav.hpp>
#include <godot_cpp/classes/audio_stream_mp3.hpp>
#include <godot_cpp/classes/audio_stream_ogg_vorbis.hpp>
#include <godot_cpp/classes/audio_stream_player3d.hpp>
#include <godot_cpp/classes/audio_stream_player.hpp>
#include <godot_cpp/classes/visual_instance3d.hpp>
#include <godot_cpp/classes/light3d.hpp>
#include <godot_cpp/classes/standard_material3d.hpp>
#include <godot_cpp/classes/base_material3d.hpp>
#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/image_texture.hpp>
#include <godot_cpp/classes/mesh.hpp>
#include <godot_cpp/classes/os.hpp>
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/shader.hpp>
#include <godot_cpp/classes/shader_material.hpp>
#include <godot_cpp/classes/texture2d_array.hpp>
#include <godot_cpp/variant/utility_functions.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/packed_color_array.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <godot_cpp/variant/transform3d.hpp>
#include <godot_cpp/variant/vector2.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <keening/esm_reader.hpp>
#include <keening/plugin.hpp>
#include <keening/tes3/record_parser.hpp>
#include <keening/tes4/record_parser.hpp>
#include <keening/tes3/morrowind_ini.hpp>
#include <sunder/bik_converter.hpp>
#include <sunder/stream.hpp>
#include <sunder/dds_decoder.hpp>
#include <sunder/tga_decoder.hpp>
#include <sunder/terrain.hpp>
#include <wraithguard/world_scale.hpp>
#include <sunder/nif_converter.hpp>
#include <sunder/nif_schema.hpp>
#include <wraithguard/asset_builder.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <cstring>
#include <exception>
#include <array>
#include <functional>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <string_view>

namespace fs = std::filesystem;

namespace godowind {

namespace {

std::string gd_to_std(const godot::String& s) {
    godot::CharString utf = s.utf8();
    return std::string(utf.get_data(), utf.length());
}

godot::String std_to_gd(const std::string& s) {
    return godot::String::utf8(s.c_str());
}

godot::MeshInstance3D* make_debug_marker(const std::string& name,
                                          const godot::Transform3D& transform,
                                          const godot::Color& color,
                                          const std::string& kind,
                                          bool visible,
                                          const godot::Ref<godot::ArrayMesh>& model) {
    auto* marker = memnew(godot::MeshInstance3D);
    marker->set_name(std_to_gd(name));
    marker->set_transform(transform.orthonormalized());
    marker->set_meta("kagrenac_marker", true);
    marker->set_meta("kagrenac_marker_kind", std_to_gd(kind));
    marker->set_visible(visible);
    marker->set_cast_shadows_setting(godot::GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
    auto material = godot::Ref<godot::StandardMaterial3D>();
    material.instantiate();
    material->set_shading_mode(godot::BaseMaterial3D::SHADING_MODE_UNSHADED);
    material->set_albedo(color);
    if (model.is_valid() && model->get_surface_count() > 0) {
        marker->set_mesh(model);
        for (int surface = 0; surface < model->get_surface_count(); ++surface)
            marker->set_surface_override_material(surface, material);
        return marker;
    }
    if (kind == "door") {
        godot::Ref<godot::BoxMesh> door;
        door.instantiate();
        door->set_size(godot::Vector3(0.42f, 0.72f, 0.10f));
        marker->set_mesh(door);
    } else if (kind == "sound") {
        godot::Ref<godot::SphereMesh> dot;
        dot.instantiate();
        dot->set_radius(0.06f);
        dot->set_height(0.12f);
        marker->set_mesh(dot);
    } else {
        godot::Ref<godot::SphereMesh> sphere;
        sphere.instantiate();
        sphere->set_radius(0.12f);
        sphere->set_height(0.24f);
        marker->set_mesh(sphere);
    }
    marker->set_surface_override_material(0, material);
    return marker;
}

void report_load_progress(godowind::GodowindRuntime* runtime,
                          const std::string& phase,
                          const std::string& item,
                          int current,
                          int total) {
    if (!runtime) return;
    runtime->emit_signal("load_progress", std_to_gd(phase), std_to_gd(item), current, total);
    // Streaming builds Godot objects on the main thread. Force occasional
    // redraws so the loading overlay can show progress during large CELL loads.
    if (current == 1 || current == total || current % 8 == 0) {
        if (auto* rendering_server = godot::RenderingServer::get_singleton())
            rendering_server->force_draw();
    }
}

std::string lower_copy(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

int plugin_rank(const std::string& filename_lower) {
    if (filename_lower == "morrowind.esm") return 0;
    if (filename_lower == "tribunal.esm") return 1;
    if (filename_lower == "bloodmoon.esm") return 2;
    if (filename_lower.size() >= 4 && filename_lower.ends_with(".esm")) return 50;
    return 100;
}

std::string sanitize_node_name(std::string s) {
    for (char& c : s) {
        if (c == '/' || c == '\\' || c == ':' || c == '%' || c == '"' || c == '.' || c == ' ')
            c = '_';
    }
    if (s.empty()) s = "ref";
    if (s.size() > 48) s.resize(48);
    return s;
}

// LAND uses one-based indexes into its own plugin's LTEX namespace.
void bind_land_textures(keening::tes3::WorldData& world, size_t first_land, size_t first_ltex) {
    constexpr uint16_t missing = UINT16_MAX;
    std::unordered_map<int, uint16_t> slots;
    for (size_t i = first_ltex; i < world.ltex.size() && i + 1 < missing; ++i) {
        if (world.ltex[i].index >= 0)
            slots[world.ltex[i].index] = static_cast<uint16_t>(i + 1);
    }
    for (size_t i = first_land; i < world.lands.size(); ++i) {
        for (auto& tex : world.lands[i].texture_indices) {
            if (tex == 0) continue;
            const auto slot = slots.find(tex - 1);
            tex = slot == slots.end() ? missing : slot->second;
        }
    }
}

// godot-cpp builds with -fno-exceptions; never use std::stoi/try here.
std::optional<int> parse_int_nothrow(std::string_view text) {
    int value = 0;
    const char* first = text.data();
    const char* last = first + text.size();
    auto [ptr, ec] = std::from_chars(first, last, value);
    if (ec != std::errc{} || ptr != last) return std::nullopt;
    return value;
}

godot::Ref<godot::AudioStream> decode_audio_stream(
    const std::vector<uint8_t>& bytes, const std::string& path, bool loop) {
    const std::string extension = lower_copy(fs::path(path).extension().string());
    godot::PackedByteArray packed;
    if (extension == ".ogg") {
        packed.resize(static_cast<int64_t>(bytes.size()));
        if (!bytes.empty()) std::memcpy(packed.ptrw(), bytes.data(), bytes.size());
        auto ogg = godot::AudioStreamOggVorbis::load_from_buffer(packed);
        if (ogg.is_valid()) ogg->set_loop(loop);
        return ogg;
    }
    if (extension == ".mp3") {
        packed.resize(static_cast<int64_t>(bytes.size()));
        if (!bytes.empty()) std::memcpy(packed.ptrw(), bytes.data(), bytes.size());
        auto mp3 = godot::Ref<godot::AudioStreamMP3>();
        mp3.instantiate();
        mp3->set_data(packed);
        mp3->set_loop(loop);
        return mp3;
    }
    if (extension != ".wav" || bytes.size() < 12 ||
        std::memcmp(bytes.data(), "RIFF", 4) != 0 || std::memcmp(bytes.data() + 8, "WAVE", 4) != 0)
        return {};

    const auto u16 = [&](size_t at) -> uint16_t {
        return static_cast<uint16_t>(bytes[at]) | static_cast<uint16_t>(bytes[at + 1] << 8);
    };
    const auto u32 = [&](size_t at) -> uint32_t {
        return static_cast<uint32_t>(bytes[at]) | (static_cast<uint32_t>(bytes[at + 1]) << 8) |
            (static_cast<uint32_t>(bytes[at + 2]) << 16) | (static_cast<uint32_t>(bytes[at + 3]) << 24);
    };
    uint16_t format = 0, channels = 0, bits = 0;
    uint32_t sample_rate = 0;
    size_t data_at = 0, data_size = 0;
    for (size_t at = 12; at + 8 <= bytes.size();) {
        const uint32_t chunk_size = u32(at + 4);
        const size_t payload = at + 8;
        if (chunk_size > bytes.size() - payload) return {};
        if (std::memcmp(bytes.data() + at, "fmt ", 4) == 0 && chunk_size >= 16) {
            format = u16(payload);
            channels = u16(payload + 2);
            sample_rate = u32(payload + 4);
            bits = u16(payload + 14);
        } else if (std::memcmp(bytes.data() + at, "data", 4) == 0) {
            data_at = payload;
            data_size = chunk_size;
        }
        at = payload + chunk_size + (chunk_size & 1u);
    }
    if (format != 1 || (channels != 1 && channels != 2) || sample_rate == 0 ||
        (bits != 8 && bits != 16) || data_size == 0 || data_at + data_size > bytes.size()) return {};
    packed.resize(static_cast<int64_t>(data_size));
    std::memcpy(packed.ptrw(), bytes.data() + data_at, data_size);
    auto wav = godot::Ref<godot::AudioStreamWAV>();
    wav.instantiate();
    wav->set_data(packed);
    wav->set_format(bits == 8 ? godot::AudioStreamWAV::FORMAT_8_BITS : godot::AudioStreamWAV::FORMAT_16_BITS);
    wav->set_mix_rate(static_cast<int32_t>(sample_rate));
    wav->set_stereo(channels == 2);
    if (loop) wav->set_loop_mode(godot::AudioStreamWAV::LOOP_FORWARD);
    return wav;
}

void attach_cell_metadata(godot::Node3D* node, const keening::tes3::CellRecord& cell,
                          const keening::tes3::WorldData& world) {
    node->set_meta("kagrenac_cell", std_to_gd(cell.editor_id));
    node->set_meta("kagrenac_interior", cell.is_interior);
    node->set_meta("kagrenac_grid_x", cell.grid_x);
    node->set_meta("kagrenac_grid_y", cell.grid_y);
    node->set_meta("tes3_region", std_to_gd(cell.region));
    node->set_meta("tes3_cell_flags", static_cast<int64_t>(cell.flags));
    node->set_meta("tes3_illegal_to_sleep", cell.illegal_to_sleep);
    node->set_meta("tes3_behave_like_exterior", cell.behave_like_exterior);
    node->set_meta("tes3_reference_count", static_cast<int64_t>(cell.reference_count));
    node->set_meta("tes3_has_reference_count", cell.has_reference_count);
    node->set_meta("tes3_nam9", static_cast<int64_t>(cell.nam9));
    node->set_meta("tes3_map_color", static_cast<int64_t>(cell.map_color));
    node->set_meta("tes3_has_map_color", cell.has_map_color);
    node->set_meta("tes3_has_water", cell.has_water || cell.has_water_height);
    node->set_meta("tes3_cell_water_flag", cell.has_water);
    node->set_meta("tes3_water_height", cell.water_height);
    node->set_meta("tes3_has_water_height", cell.has_water_height);
    node->set_meta("tes3_ambient_color", static_cast<int64_t>(cell.ambient_color));
    node->set_meta("tes3_sunlight_color", static_cast<int64_t>(cell.sunlight_color));
    node->set_meta("tes3_fog_color", static_cast<int64_t>(cell.fog_color));
    node->set_meta("tes3_fog_density", cell.fog_density);
    node->set_meta("tes3_has_ambient", cell.has_ambient);
    godot::PackedStringArray dialogue_ids;
    for (const auto& dialogue_id : cell.dialogue_list)
        dialogue_ids.push_back(std_to_gd(dialogue_id));
    node->set_meta("tes3_dialogue_ids", dialogue_ids);

    for (const auto& region : world.regions) {
        if (lower_copy(region.editor_id) != lower_copy(cell.region)) continue;
        node->set_meta("tes3_region_name", std_to_gd(region.display_name));
        node->set_meta("tes3_region_temperature", region.climate_temperature);
        node->set_meta("tes3_region_humidity", region.climate_humidity);
        node->set_meta("tes3_region_cloudiness", region.climate_cloudiness);
        godot::PackedByteArray chances;
        for (const auto chance : region.weather_chances) chances.push_back(chance);
        node->set_meta("tes3_weather_chances", chances);
        godot::PackedStringArray region_sounds;
        for (const auto& sound_id : region.sounds) region_sounds.push_back(std_to_gd(sound_id));
        node->set_meta("tes3_region_sounds", region_sounds);
        godot::PackedStringArray weather_ids;
        for (const auto& weather_id : region.weather_list) weather_ids.push_back(std_to_gd(weather_id));
        node->set_meta("tes3_weather_ids", weather_ids);
        break;
    }
}

godot::PackedVector3Array collision_faces_for(const godot::Ref<godot::Mesh>& mesh) {
    if (!mesh.is_valid()) return {};
    if (mesh->has_meta("kagrenac_collision")) {
        godot::PackedVector3Array faces = mesh->get_meta("kagrenac_collision");
        if (!faces.is_empty()) return faces;
    }
    return {};
}

godot::Ref<godot::Shader> land_blend_shader(godot::Ref<godot::Shader>& shader) {
    if (shader.is_valid()) return shader;
    if (auto* loader = godot::ResourceLoader::get_singleton()) {
        godot::Ref<godot::Shader> project_shader = loader->load(
            "res://shaders/terrain_blend.gdshader");
        if (project_shader.is_valid()) {
            shader = project_shader;
            return shader;
        }
        godot::UtilityFunctions::push_warning(
            "GodowindRuntime: could not load res://shaders/terrain_blend.gdshader; using built-in terrain shader");
    }
    shader.instantiate();
    shader->set_code(
        "shader_type spatial;\n"
        "render_mode unshaded, cull_back, depth_draw_opaque;\n"
        "uniform sampler2DArray land_textures : source_color, repeat_enable, filter_linear_mipmap;\n"
        "varying vec4 v_weights;\n"
        "varying flat vec4 v_layers;\n"
        "varying vec3 v_baked;\n"
        "void vertex() {\n"
        "    v_weights = CUSTOM0;\n"
        "    v_layers = CUSTOM1;\n"
        "    v_baked = COLOR.rgb;\n"
        "}\n"
        "void fragment() {\n"
        "    vec3 col = texture(land_textures, vec3(UV, v_layers.r)).rgb * v_weights.r;\n"
        "    col += texture(land_textures, vec3(UV, v_layers.g)).rgb * v_weights.g;\n"
        "    col += texture(land_textures, vec3(UV, v_layers.b)).rgb * v_weights.b;\n"
        "    col += texture(land_textures, vec3(UV, v_layers.a)).rgb * v_weights.a;\n"
        "    vec3 light = clamp(v_baked * 1.45, vec3(0.42), vec3(1.0));\n"
        "    ALBEDO = col * light;\n"
        "}\n");
    return shader;
}

godot::Ref<godot::Image> image_texture_from_bytes(const std::vector<uint8_t>& bytes, const std::string& hint) {
    if (bytes.empty()) return {};
    godot::Ref<godot::Image> image;
    if (sunder::is_dds(bytes)) {
        int width = 0;
        int height = 0;
        int channels = 0;
        std::vector<uint8_t> rgba;
        if (!sunder::decode_dds(bytes, width, height, channels, rgba) || rgba.empty()) return {};
        godot::PackedByteArray packed;
        packed.resize(static_cast<int64_t>(rgba.size()));
        std::memcpy(packed.ptrw(), rgba.data(), rgba.size());
        image = godot::Image::create_from_data(width, height, false, godot::Image::FORMAT_RGBA8, packed);
    } else {
        godot::PackedByteArray packed;
        packed.resize(static_cast<int64_t>(bytes.size()));
        std::memcpy(packed.ptrw(), bytes.data(), bytes.size());
        image.instantiate();
        const std::string hint_low = lower_copy(hint);
        godot::Error result = godot::ERR_FILE_UNRECOGNIZED;
        if (hint_low.ends_with(".png")) result = image->load_png_from_buffer(packed);
        else if (hint_low.ends_with(".jpg") || hint_low.ends_with(".jpeg")) result = image->load_jpg_from_buffer(packed);
        else if (hint_low.ends_with(".bmp")) result = image->load_bmp_from_buffer(packed);
        else result = image->load_tga_from_buffer(packed);
        if (result != godot::OK && image->load_png_from_buffer(packed) != godot::OK) return {};
    }
    if (!image.is_valid() || image->is_empty()) return {};
    if (image->get_format() != godot::Image::FORMAT_RGBA8)
        image->convert(godot::Image::FORMAT_RGBA8);
    return image;
}

} // namespace

GodowindRuntime::GodowindRuntime() = default;

GodowindRuntime::~GodowindRuntime() {
    finish_cell_asset_prefetch();
    m_loaded_roots.clear();
    m_terrain_roots.clear();
    m_bsas.clear();
}

void GodowindRuntime::_bind_methods() {
    using godot::ClassDB;
    using godot::D_METHOD;
    using godot::PropertyInfo;
    using godot::Variant;
    using godot::String;

    ADD_SIGNAL(godot::MethodInfo("load_progress",
        PropertyInfo(Variant::STRING, "phase"),
        PropertyInfo(Variant::STRING, "item"),
        PropertyInfo(Variant::INT, "current"),
        PropertyInfo(Variant::INT, "total")));

    ClassDB::bind_method(D_METHOD("set_data_files", "path"), &GodowindRuntime::set_data_files);
    ClassDB::bind_method(D_METHOD("get_data_files"), &GodowindRuntime::get_data_files);
    ClassDB::bind_method(D_METHOD("configure_nif_schema_path", "path"), &GodowindRuntime::configure_nif_schema_path);
    ClassDB::bind_method(D_METHOD("read_morrowind_ini"), &GodowindRuntime::read_morrowind_ini);
    ClassDB::bind_method(D_METHOD("set_game_id", "game_id"), &GodowindRuntime::set_game_id);
    ClassDB::bind_method(D_METHOD("get_game_id"), &GodowindRuntime::get_game_id);
    ClassDB::bind_method(D_METHOD("scan_plugins"), &GodowindRuntime::scan_plugins);
    ClassDB::bind_method(D_METHOD("inspect_plugin_headers"), &GodowindRuntime::inspect_plugin_headers);
    ClassDB::bind_method(D_METHOD("inspect_save", "path"), &GodowindRuntime::inspect_save);
    ClassDB::bind_method(D_METHOD("get_character_creation_catalog"), &GodowindRuntime::get_character_creation_catalog);
    ClassDB::bind_method(D_METHOD("load_plugin", "plugin_filename"), &GodowindRuntime::load_plugin);
    ClassDB::bind_method(D_METHOD("load_game", "selected_plugins"), &GodowindRuntime::load_game,
                         DEFVAL(godot::PackedStringArray()));
    ClassDB::bind_method(D_METHOD("append_save_overlay", "save_path"), &GodowindRuntime::append_save_overlay);
    ClassDB::bind_method(D_METHOD("bake_keening_world_cache", "output_path"),
                         &GodowindRuntime::bake_keening_world_cache, DEFVAL(String()));
    ClassDB::bind_method(D_METHOD("load_terrain_data", "selected_plugins"), &GodowindRuntime::load_terrain_data,
                         DEFVAL(godot::PackedStringArray()));
    ClassDB::bind_method(D_METHOD("open_bsa", "bsa_filename"), &GodowindRuntime::open_bsa, DEFVAL(String()));
    ClassDB::bind_method(D_METHOD("mount_all_bsas"), &GodowindRuntime::mount_all_bsas);
    ClassDB::bind_method(D_METHOD("open_media_archive", "archive_path"), &GodowindRuntime::open_media_archive);
    ClassDB::bind_method(D_METHOD("list_media_archive_entries"), &GodowindRuntime::list_media_archive_entries);
    ClassDB::bind_method(D_METHOD("read_media_archive_entry", "entry_path"), &GodowindRuntime::read_media_archive_entry);
    ClassDB::bind_method(D_METHOD("decode_dds_bytes", "bytes"), &GodowindRuntime::decode_dds_bytes);
    ClassDB::bind_method(D_METHOD("load_item_icon", "item_id"), &GodowindRuntime::load_item_icon);
    ClassDB::bind_method(D_METHOD("load_asset_image", "asset_path"), &GodowindRuntime::load_asset_image);
    ClassDB::bind_method(D_METHOD("convert_video_to_ogv", "input_path", "output_path"), &GodowindRuntime::convert_video_to_ogv);
    ClassDB::bind_method(D_METHOD("set_debug_mode", "enabled"), &GodowindRuntime::set_debug_mode);
    ClassDB::bind_method(D_METHOD("get_debug_mode"), &GodowindRuntime::get_debug_mode);
    ClassDB::bind_method(D_METHOD("get_gmst_float", "setting_id", "fallback"), &GodowindRuntime::get_gmst_float);
    ClassDB::bind_method(D_METHOD("play_background_music", "asset_path"), &GodowindRuntime::play_background_music);
    ClassDB::bind_method(D_METHOD("stop_background_music"), &GodowindRuntime::stop_background_music);
    ClassDB::bind_method(D_METHOD("play_sound_effect", "sound_id", "position"), &GodowindRuntime::play_sound_effect);
    ClassDB::bind_method(D_METHOD("play_footstep", "position"), &GodowindRuntime::play_footstep);

    ClassDB::bind_method(D_METHOD("list_interior_cells"), &GodowindRuntime::list_interior_cells);
    ClassDB::bind_method(D_METHOD("list_exterior_cells"), &GodowindRuntime::list_exterior_cells);
    ClassDB::bind_method(D_METHOD("get_exterior_map_data"), &GodowindRuntime::get_exterior_map_data);
    ClassDB::bind_method(D_METHOD("load_cell", "cell_id"), &GodowindRuntime::load_cell);
    ClassDB::bind_method(D_METHOD("load_cell_into", "cell_id", "parent"), &GodowindRuntime::load_cell_into);
    ClassDB::bind_method(D_METHOD("start_cell_asset_prefetch", "cell_id", "include_transition_destinations"),
                         &GodowindRuntime::start_cell_asset_prefetch,
                         DEFVAL(true));
    ClassDB::bind_method(D_METHOD("is_cell_asset_prefetch_running"), &GodowindRuntime::is_cell_asset_prefetch_running);
    ClassDB::bind_method(D_METHOD("get_cell_asset_prefetch_status"), &GodowindRuntime::get_cell_asset_prefetch_status);
    ClassDB::bind_method(D_METHOD("finish_cell_asset_prefetch"), &GodowindRuntime::finish_cell_asset_prefetch);
    ClassDB::bind_method(D_METHOD("load_terrain", "grid_x", "grid_y", "parent"), &GodowindRuntime::load_terrain, DEFVAL(godot::Variant()));
    ClassDB::bind_method(D_METHOD("load_terrain_region", "grid_x", "grid_y", "radius", "parent"),
                         &GodowindRuntime::load_terrain_region, DEFVAL(1), DEFVAL(godot::Variant()));
    ClassDB::bind_method(D_METHOD("unload_terrain"), &GodowindRuntime::unload_terrain);
    ClassDB::bind_method(D_METHOD("resolve_model", "object_id"), &GodowindRuntime::resolve_model);
    ClassDB::bind_method(D_METHOD("unload_cells", "keep"), &GodowindRuntime::unload_cells, DEFVAL(Variant()));
    ClassDB::bind_method(D_METHOD("list_intro_videos"), &GodowindRuntime::list_intro_videos);
    ClassDB::bind_method(D_METHOD("find_video_path", "filename"), &GodowindRuntime::find_video_path);
    ClassDB::bind_method(D_METHOD("menu_video_path"), &GodowindRuntime::menu_video_path);
    ClassDB::bind_method(D_METHOD("load_menu_background"), &GodowindRuntime::load_menu_background);
    ClassDB::bind_method(D_METHOD("user_world_map_path"), &GodowindRuntime::user_world_map_path);
    ClassDB::bind_method(D_METHOD("world_map_source_url"), &GodowindRuntime::world_map_source_url);
    ClassDB::bind_method(D_METHOD("list_splash_images"), &GodowindRuntime::list_splash_images);
    ClassDB::bind_method(D_METHOD("load_splash_image", "path"), &GodowindRuntime::load_splash_image);
    ClassDB::bind_method(D_METHOD("convert_bik_to_ogv", "bik_path"), &GodowindRuntime::convert_bik_to_ogv);

    ClassDB::bind_method(D_METHOD("is_ready"), &GodowindRuntime::is_ready);
    ClassDB::bind_method(D_METHOD("get_last_error"), &GodowindRuntime::get_last_error);
    ClassDB::bind_method(D_METHOD("get_status"), &GodowindRuntime::get_status);
    ClassDB::bind_method(D_METHOD("get_cell_count"), &GodowindRuntime::get_cell_count);
    ClassDB::bind_method(D_METHOD("get_static_count"), &GodowindRuntime::get_static_count);
    ClassDB::bind_method(D_METHOD("get_land_count"), &GodowindRuntime::get_land_count);
    ClassDB::bind_method(D_METHOD("get_ltex_count"), &GodowindRuntime::get_ltex_count);

    ClassDB::add_property(
        "GodowindRuntime",
        PropertyInfo(Variant::STRING, "data_files"),
        "set_data_files",
        "get_data_files");
    ClassDB::add_property(
        "GodowindRuntime",
        PropertyInfo(Variant::STRING, "game_id"),
        "set_game_id",
        "get_game_id");
}

void GodowindRuntime::set_data_files(const godot::String& path) {
    finish_cell_asset_prefetch();
    m_media_archive.reset();
    m_data_files = gd_to_std(path);
    while (!m_data_files.empty() && (m_data_files.back() == '/' || m_data_files.back() == '\\'))
        m_data_files.pop_back();
    fs::path selected(m_data_files);
    std::error_code ec;
    if (fs::is_regular_file(selected, ec)) {
        const std::string extension = lower_copy(selected.extension().string());
        if (extension == ".esm" || extension == ".esp" || extension == ".omwaddon") {
            selected = selected.parent_path();
            m_data_files = selected.string();
        }
        ec.clear();
    }
    if (fs::is_directory(selected / "Data Files", ec))
        m_data_files = (selected / "Data Files").string();
    m_last_error.clear();
    godot::UtilityFunctions::print("GodowindRuntime: Data Files = ", std_to_gd(m_data_files));
}

godot::String GodowindRuntime::get_data_files() const {
    return std_to_gd(m_data_files);
}

bool GodowindRuntime::configure_nif_schema_path(const godot::String& path) {
    std::string error;
    if (!sunder::nif::configure_default_nif_xml_path(gd_to_std(path), error)) {
        m_last_error = "Cannot configure nif.xml: " + error;
        return false;
    }
    m_last_error.clear();
    return true;
}

godot::Dictionary GodowindRuntime::read_morrowind_ini() const {
    godot::Dictionary result;
    const fs::path path = fs::path(m_data_files).parent_path() / "Morrowind.ini";
    result["path"] = std_to_gd(path.string());
    result["available"] = false;
    result["sections"] = godot::Dictionary();
    result["comments"] = godot::PackedStringArray();
    result["error"] = godot::String();

    keening::tes3::MorrowindIni ini;
    if (m_data_files.empty() || !ini.load(path.string())) {
        result["error"] = std_to_gd("Morrowind.ini could not be read: " + path.string());
        return result;
    }

    godot::Dictionary sections;
    for (const auto& [section_name, entries] : ini.sections()) {
        godot::Dictionary values;
        for (const auto& [key, value] : entries) {
            values[std_to_gd(key)] = std_to_gd(value);
        }
        sections[std_to_gd(section_name)] = values;
    }
    godot::PackedStringArray comments;
    for (const auto& comment : ini.comments()) comments.push_back(std_to_gd(comment));
    result["available"] = true;
    result["sections"] = sections;
    result["comments"] = comments;
    return result;
}

void GodowindRuntime::set_game_id(const godot::String& game_id) {
    std::string id = lower_copy(gd_to_std(game_id));
    if (id == "morrowind") id = "tes3";
    else if (id == "oblivion") id = "tes4";
    else if (id == "fallout3" || id == "fallout 3") id = "fo3";
    else if (id == "falloutnv" || id == "newvegas" || id == "new vegas") id = "fnv";
    m_game_id = id.empty() ? "tes3" : id;
}

godot::String GodowindRuntime::get_game_id() const {
    return std_to_gd(m_game_id);
}

godot::PackedStringArray GodowindRuntime::scan_plugins() const {
    godot::PackedStringArray out;
    if (m_data_files.empty() || !fs::is_directory(m_data_files))
        return out;

    struct Entry {
        std::string name;
        int rank = 100;
    };
    std::vector<Entry> entries;
    std::error_code ec;
    for (auto it = fs::directory_iterator(m_data_files, ec); it != fs::directory_iterator(); ++it) {
        if (!it->is_regular_file(ec)) continue;
        std::string name = it->path().filename().string();
        std::string low = lower_copy(name);
        if (!(low.ends_with(".esm") || low.ends_with(".esp") || low.ends_with(".omwaddon")))
            continue;
        entries.push_back({name, plugin_rank(low)});
    }
    std::sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b) {
        if (a.rank != b.rank) return a.rank < b.rank;
        return lower_copy(a.name) < lower_copy(b.name);
    });
    for (const auto& e : entries)
        out.push_back(std_to_gd(e.name));
    return out;
}

godot::Array GodowindRuntime::inspect_plugin_headers() const {
    godot::Array headers;
    const godot::PackedStringArray plugins = scan_plugins();
    for (int index = 0; index < plugins.size(); ++index) {
        const godot::String plugin = plugins[index];
        const fs::path plugin_path = fs::path(m_data_files) / gd_to_std(plugin);
        keening::ESMReader reader;
        godot::Dictionary header;
        header["plugin_name"] = plugin;
        header["readable"] = false;
        if (reader.load_header_only(plugin_path.string())) {
            header = godowind::hedr_to_dict(reader.get_hedr(), reader.is_master(),
                                            gd_to_std(plugin), plugin_path.string());
            header["readable"] = true;
        } else {
            header["error"] = std_to_gd(reader.last_error());
        }
        headers.push_back(header);
    }
    return headers;
}

godot::Dictionary GodowindRuntime::inspect_save(const godot::String& path) const {
    keening::SaveGameDescriptor save;
    std::string error;
    const bool readable = keening::SaveGameReader{}.probe(gd_to_std(path), save, error);
    godot::Dictionary info;
    info["readable"] = readable;
    info["metadata_parsed"] = save.metadata_parsed;
    info["path"] = std_to_gd(save.path.empty() ? gd_to_std(path) : save.path);
    info["file_size"] = static_cast<int64_t>(save.file_size);
    info["format"] = save.format == keening::SaveGameFormat::Tes3Ess ? "Morrowind ESS"
        : save.format == keening::SaveGameFormat::OpenMwSave ? "OpenMW save"
        : save.format == keening::SaveGameFormat::Godowind ? "Godowind save" : "Unknown save";
    info["game"] = std_to_gd(keening::game_id_to_string(save.game));
    info["character_name"] = std_to_gd(save.character_name);
    info["class_name"] = std_to_gd(save.class_name);
    info["level"] = save.level;
    info["current_cell"] = std_to_gd(save.current_cell);
    info["year"] = save.year;
    info["month"] = save.month;
    info["day"] = save.day;
    info["game_hour"] = save.game_hour;
    info["time_played_seconds"] = save.time_played_seconds;
    info["current_health"] = save.current_health;
    info["maximum_health"] = save.maximum_health;
    info["current_fatigue"] = save.current_fatigue;
    info["maximum_fatigue"] = save.maximum_fatigue;
    info["current_magicka"] = save.current_magicka;
    info["maximum_magicka"] = save.maximum_magicka;
    godot::PackedFloat32Array attributes;
    for (float value : save.attributes) attributes.push_back(value);
    info["attributes"] = attributes;
    godot::PackedFloat32Array maximum_attributes;
    for (float value : save.maximum_attributes) maximum_attributes.push_back(value);
    info["maximum_attributes"] = maximum_attributes;
    info["position"] = godot::Vector3(save.position_x, save.position_y, save.position_z);
    info["rotation"] = godot::Vector3(save.rotation_x, save.rotation_y, save.rotation_z);
    info["grid_x"] = save.grid_x;
    info["grid_y"] = save.grid_y;
    info["is_interior"] = save.is_interior;
    info["has_player_transform"] = save.has_player_transform;
    info["description"] = std_to_gd(save.description);
    godot::PackedStringArray dependencies;
    for (const std::string& plugin : save.required_plugins)
        dependencies.push_back(std_to_gd(plugin));
    info["required_plugins"] = dependencies;
    godot::PackedByteArray screenshot;
    screenshot.resize(static_cast<int64_t>(save.screenshot.size()));
    for (std::size_t i = 0; i < save.screenshot.size(); ++i)
        screenshot.set(static_cast<int64_t>(i), save.screenshot[i]);
    info["screenshot_jpeg"] = screenshot;
    info["error"] = std_to_gd(error);
    return info;
}

godot::Dictionary GodowindRuntime::get_character_creation_catalog() const {
    godot::Dictionary catalog;
    godot::Array races;
    for (const auto& race : m_world.races) {
        if ((race.flags & 0x1u) == 0) continue;
        godot::Dictionary item;
        item["id"] = std_to_gd(race.editor_id);
        item["name"] = std_to_gd(race.display_name.empty() ? race.editor_id : race.display_name);
        constexpr const char* attribute_names[] = {"Strength", "Intelligence", "Willpower", "Agility",
            "Speed", "Endurance", "Personality", "Luck"};
        godot::Dictionary male_attributes;
        godot::Dictionary female_attributes;
        for (std::size_t i = 0; i < 8; ++i) {
            male_attributes[attribute_names[i]] = race.gender_attributes.male[i];
            female_attributes[attribute_names[i]] = race.gender_attributes.female[i];
        }
        item["male_attributes"] = male_attributes;
        item["female_attributes"] = female_attributes;
        constexpr const char* skill_names[] = {"Block", "Armorer", "Medium Armor", "Heavy Armor",
            "Blunt Weapon", "Long Blade", "Axe", "Spear", "Athletics", "Enchant", "Destruction",
            "Alteration", "Illusion", "Conjuration", "Mysticism", "Restoration", "Alchemy",
            "Unarmored", "Security", "Sneak", "Acrobatics", "Light Armor", "Short Blade",
            "Marksman", "Mercantile", "Speechcraft", "Hand-to-hand"};
        godot::Dictionary skill_bonuses;
        for (const auto& [skill_id, value] : race.skill_bonuses)
            if (skill_id < 27) skill_bonuses[skill_names[skill_id]] = value;
        item["skills"] = skill_bonuses;
        races.push_back(item);
    }
    godot::Array classes;
    for (const auto& character_class : m_world.classes) {
        if ((character_class.flags & 0x1u) == 0) continue;
        godot::Dictionary item;
        item["id"] = std_to_gd(character_class.editor_id);
        item["name"] = std_to_gd(character_class.display_name.empty()
            ? character_class.editor_id : character_class.display_name);
        godot::PackedInt32Array major_skills;
        for (uint32_t skill : character_class.major_skill_ids) major_skills.push_back(static_cast<int32_t>(skill));
        godot::PackedInt32Array minor_skills;
        for (uint32_t skill : character_class.minor_skill_ids) minor_skills.push_back(static_cast<int32_t>(skill));
        item["major_skills"] = major_skills;
        item["minor_skills"] = minor_skills;
        classes.push_back(item);
    }
    godot::Array birthsigns;
    for (const auto& birthsign : m_world.birthsigns) {
        godot::Dictionary item;
        item["id"] = std_to_gd(birthsign.editor_id);
        item["name"] = std_to_gd(birthsign.display_name.empty()
            ? birthsign.editor_id : birthsign.display_name);
        godot::PackedStringArray powers;
        for (const auto& power : birthsign.powers) powers.push_back(std_to_gd(power));
        godot::PackedStringArray spells;
        for (const auto& spell : birthsign.spells) spells.push_back(std_to_gd(spell));
        item["powers"] = powers;
        item["spells"] = spells;
        birthsigns.push_back(item);
    }
    catalog["races"] = races;
    catalog["classes"] = classes;
    catalog["birthsigns"] = birthsigns;
    return catalog;
}

bool GodowindRuntime::load_plugin(const godot::String& plugin_filename) {
    m_last_error.clear();
    if (m_data_files.empty()) {
        m_last_error = "Data Files path not set";
        godot::UtilityFunctions::push_error(std_to_gd(m_last_error));
        return false;
    }
    std::string name = gd_to_std(plugin_filename);
    fs::path path = fs::path(m_data_files) / name;
    if (!fs::is_regular_file(path)) {
        m_last_error = "Plugin not found: " + path.string();
        godot::UtilityFunctions::push_error(std_to_gd(m_last_error));
        return false;
    }

    keening::ESMReader reader;
    if (!reader.load(path.string())) {
        m_last_error = reader.last_error();
        godot::UtilityFunctions::push_error("Keening load failed: ", std_to_gd(m_last_error));
        return false;
    }

    keening::tes3::RecordParser parser;
    finish_cell_asset_prefetch();
    m_prefetched_asset_bytes.clear();
    m_nif_mesh_cache.clear();
    m_sound_stream_cache.clear();
    m_footstep_sound_cursor = 0;
    m_land_texture_cache.clear();
    m_item_icon_cache.clear();
    m_world = keening::tes3::WorldData{};
    m_model_index = {};
    m_world_loaded = false;
    if (!parser.parse_layer(reader, m_world)) {
        m_last_error = "RecordParser::parse_layer failed";
        godot::UtilityFunctions::push_error(std_to_gd(m_last_error));
        return false;
    }

    bind_land_textures(m_world, 0, 0);
    m_plugin_path = path.string();
    m_model_index.rebuild(m_world);
    m_world_loaded = true;
    godot::UtilityFunctions::print(
        "GodowindRuntime: loaded ", plugin_filename,
        " cells=", static_cast<int64_t>(m_world.cells.size()),
        " statics=", static_cast<int64_t>(m_world.statics.size()));
    return true;
}

bool GodowindRuntime::prepare_load_order(const godot::PackedStringArray& selected_plugins) {
    m_plugin_load_order.clear();
    if (m_data_files.empty() || !fs::is_directory(m_data_files)) {
        m_last_error = "Data Files path is not set or does not exist";
        return false;
    }

    auto plugins = scan_plugins();
    if (plugins.is_empty()) {
        m_last_error = "No ESM/ESP/OMWAddon plugins found under Data Files";
        return false;
    }

    std::vector<std::string> requested;
    std::set<std::string> requested_keys;
    auto take_named = [&](const char* wanted_name) {
        for (int i = 0; i < plugins.size(); ++i) {
            const std::string name = gd_to_std(plugins[i]);
            if (lower_copy(name) != wanted_name) continue;
            if (requested_keys.insert(wanted_name).second) requested.push_back(name);
            return true;
        }
        return false;
    };
    if (selected_plugins.is_empty()) {
        const char* master = m_game_id == "tes4" ? "oblivion.esm"
            : m_game_id == "fo3" ? "fallout3.esm"
            : m_game_id == "fnv" ? "falloutnv.esm" : "morrowind.esm";
        if (!take_named(master)) {
            m_last_error = std::string(master) + " was not found; select the game's master plugin.";
            return false;
        }
        if (m_game_id == "tes3") {
            take_named("tribunal.esm");
            take_named("bloodmoon.esm");
        }
    } else {
        for (int i = 0; i < selected_plugins.size(); ++i) {
            const std::string wanted = lower_copy(gd_to_std(selected_plugins[i]));
            bool found = false;
            for (int j = 0; j < plugins.size(); ++j) {
                const std::string name = gd_to_std(plugins[j]);
                if (lower_copy(name) != wanted) continue;
                if (requested_keys.insert(wanted).second) requested.push_back(name);
                found = true;
                break;
            }
            if (!found) {
                m_last_error = "Selected plugin is not in Data Files: " + wanted;
                return false;
            }
        }
        if (requested.empty()) {
            m_last_error = "Select Morrowind.esm or another plugin before starting.";
            return false;
        }
    }

    // First establish the user's configured order, then recursively move each
    // plugin's masters in front of it. This mirrors TES3's dependency rule and
    // prevents an INI entry from accidentally loading a child before its master.
    std::vector<std::string> configured;
    const fs::path ini = fs::path(m_data_files).parent_path() / "Morrowind.ini";
    keening::tes3::MorrowindIni ini_reader;
    if (m_game_id == "tes3" && ini_reader.load(ini.string())) {
        std::vector<std::pair<int, std::string>> entries;
        if (const auto it = ini_reader.sections().find("Game Files"); it != ini_reader.sections().end()) {
            for (const auto& [key, value] : it->second) {
                if (lower_copy(key).rfind("gamefile", 0) != 0) continue;
                if (const auto idx = parse_int_nothrow(key.substr(8))) {
                    entries.emplace_back(*idx, value);
                }
            }
        }
        std::sort(entries.begin(), entries.end());
        for (const auto& [idx, value] : entries) {
            (void)idx;
            if (!requested_keys.count(lower_copy(value))) continue;
            for (int i = 0; i < plugins.size(); ++i) {
                if (lower_copy(gd_to_std(plugins[i])) == lower_copy(value)) {
                    configured.push_back(gd_to_std(plugins[i]));
                    break;
                }
            }
        }
    }
    for (const auto& name : requested) {
        if (std::none_of(configured.begin(), configured.end(), [&](const auto& x) { return lower_copy(x) == lower_copy(name); }))
            configured.push_back(name);
    }

    std::vector<std::string> ordered;
    std::set<std::string> emitted;
    std::set<std::string> visiting;
    std::function<void(const std::string&)> append_with_masters = [&](const std::string& name) {
        const std::string key = lower_copy(name);
        if (emitted.count(key)) return;
        if (visiting.count(key)) return; // malformed circular dependency; keep deterministic order.
        visiting.insert(key);
        const fs::path path = fs::path(m_data_files) / name;
        keening::PluginDocument doc;
        if (doc.load(path.string())) {
            for (const auto& master : doc.header().masters) {
                const std::string master_name = fs::path(master.name).filename().string();
                for (int i = 0; i < plugins.size(); ++i) {
                    const std::string available = gd_to_std(plugins[i]);
                    if (lower_copy(available) == lower_copy(master_name)) {
                        append_with_masters(available);
                        break;
                    }
                }
            }
        }
        visiting.erase(key);
        if (emitted.insert(key).second) ordered.push_back(name);
    };
    for (const auto& name : configured) append_with_masters(name);

    // These official TES3 files have a fixed game-defined relative order.
    // Keep them at the head of every resolved load order, even if the saved
    // INI or launcher selection lists them differently.
    static constexpr const char* k_morrowind_base_order[] = {
        "morrowind.esm", "tribunal.esm", "bloodmoon.esm"
    };
    std::vector<std::string> normalized_order;
    std::set<std::string> pinned;
    if (m_game_id == "tes3") {
        for (const char* fixed_name : k_morrowind_base_order) {
            for (const auto& name : ordered) {
                if (lower_copy(name) == fixed_name) {
                    normalized_order.push_back(name);
                    pinned.insert(fixed_name);
                    break;
                }
            }
        }
    }
    for (const auto& name : ordered) {
        if (!pinned.count(lower_copy(name))) normalized_order.push_back(name);
    }
    m_plugin_load_order = std::move(normalized_order);
    return !m_plugin_load_order.empty();
}

bool GodowindRuntime::load_game(const godot::PackedStringArray& selected_plugins) {
    m_last_error.clear();
    m_world_loaded = false;
    finish_cell_asset_prefetch();

    m_bsas.clear();
    m_bsa_path.clear();
    m_land_texture_cache.clear();
    m_item_icon_cache.clear();
    m_nif_mesh_cache.clear();
    m_sound_stream_cache.clear();
    m_footstep_sound_cursor = 0;
    m_prefetched_asset_bytes.clear();
    m_world = keening::tes3::WorldData{};
    m_tes4_world = keening::tes4::WorldData{};
    m_model_index = {};
    if (m_game_id != "tes3") {
        if (m_game_id != "tes4" && m_game_id != "fo3" && m_game_id != "fnv") {
            m_last_error = "Unknown game id '" + m_game_id + "'.";
            return false;
        }
        if (!prepare_load_order(selected_plugins)) return false;
        // Runtime cell construction consumes world metadata, placed references,
        // and the base records needed to resolve those references to assets.
        // Keep dialogue, quest, script, navigation, and unrelated game-system
        // records out of this first world pass; Keening's general reader still
        // exposes them to audits and later gameplay loaders.
        static const std::set<std::string> runtime_record_types = {
            "WRLD", "CELL", "LAND", "TXST", "REGN",
            "STAT", "CONT", "DOOR", "ACTI", "LIGH",
            "WEAP", "AMMO", "ARMO", "CLOT", "BOOK", "ALCH", "INGR", "MISC",
            "NPC_", "CREA", "LTEX", "REFR", "ACHR", "ACRE"
        };
        keening::tes4::RecordParser tes4_parser;
        int loaded = 0;
        bool semantic_ok = true;
        for (const auto& name : m_plugin_load_order) {
            const fs::path path = fs::path(m_data_files) / name;
            keening::ESMReader reader;
            const auto game = m_game_id == "tes4" ? keening::GameId::Tes4
                : m_game_id == "fo3" ? keening::GameId::Fo3 : keening::GameId::Fnv;
            if (!reader.load_types(path.string(), runtime_record_types, game)) {
                m_last_error = "Failed to load plugin " + name + ": " + reader.last_error();
                return false;
            }
            semantic_ok = tes4_parser.parse_layer(reader, m_tes4_world) && semantic_ok;
            ++loaded;
        }
        keening::tes4::RecordParser::build_indexes(m_tes4_world);
        mount_all_bsas();
        m_world_loaded = loaded > 0 && !m_tes4_world.cells.empty();
        if (!m_world_loaded) {
            m_last_error = "Selected TES4-family plugins did not provide parsed CELL records.";
            return false;
        }
        if (!semantic_ok)
            godot::UtilityFunctions::push_warning("Godowind: some non-startup TES4-family records had unsupported or malformed semantic fields; parsed cells remain available for test loading.");
        godot::UtilityFunctions::print("GodowindRuntime: loaded TES4-family plugins=", loaded,
            " cells=", static_cast<int64_t>(m_tes4_world.cells.size()),
            " statics=", static_cast<int64_t>(m_tes4_world.statics.size()),
            " doors=", static_cast<int64_t>(m_tes4_world.doors.size()),
            " archives=", static_cast<int64_t>(m_bsas.size()));
        m_last_error.clear();
        return true;
    }
    BakedWorldCache baked_cache;
    if (load_baked_world_cache(m_game_id, selected_plugins, baked_cache)) {
        m_world = std::move(baked_cache.world);
        m_plugin_load_order = std::move(baked_cache.plugin_load_order);
        // Resolve archive order from the source headers when those plugins are
        // still installed; otherwise retain the manifest order for BSA lookup.
        const auto baked_order = m_plugin_load_order;
        godot::PackedStringArray archive_plugins;
        for (const auto& name : baked_order) archive_plugins.push_back(std_to_gd(name));
        if (!archive_plugins.is_empty() && prepare_load_order(archive_plugins)) {
            mount_all_bsas();
        } else {
            m_plugin_load_order = baked_order;
        }
        keening::tes3::RecordParser::build_indexes(m_world);
        m_model_index.rebuild(m_world);
        if (m_bsas.empty()) mount_all_bsas();
        m_world_loaded = true;
        m_last_error.clear();
        godot::UtilityFunctions::print("GodowindRuntime: loaded merged .km world cache");
        return true;
    }
    if (!prepare_load_order(selected_plugins)) return false;
    keening::tes3::RecordParser parser;
    int loaded = 0;
    int plugin_index = 0;
    for (const auto& name : m_plugin_load_order) {
        report_load_progress(this, "Plugin", name,
                             ++plugin_index, static_cast<int>(m_plugin_load_order.size()));
        const fs::path path = fs::path(m_data_files) / name;
        keening::ESMReader reader;
        if (!reader.load(path.string())) {
            m_last_error = "Failed to load plugin " + name + ": " + reader.last_error();
            return false;
        }
        const size_t first_land = m_world.lands.size();
        const size_t first_ltex = m_world.ltex.size();
        if (!parser.parse_layer(reader, m_world)) {
            m_last_error = "Failed to parse plugin: " + name;
            return false;
        }
        bind_land_textures(m_world, first_land, first_ltex);
        m_plugin_path = path.string();
        ++loaded;
    }

    keening::tes3::RecordParser::build_indexes(m_world);
    mount_all_bsas();
    m_model_index.rebuild(m_world);
    m_world_loaded = loaded > 0;
    godot::UtilityFunctions::print("GodowindRuntime: load order loaded plugins=", loaded,
        " cells=", static_cast<int64_t>(m_world.cells.size()),
        " statics=", static_cast<int64_t>(m_world.statics.size()),
        " bsas=", static_cast<int64_t>(m_bsas.size()));
    return m_world_loaded;
}

bool GodowindRuntime::append_save_overlay(const godot::String& save_path) {
    if (!m_world_loaded) {
        m_last_error = "Load the selected plugin order before applying an ESS save layer.";
        return false;
    }
    keening::ESMReader reader;
    const std::string path = gd_to_std(save_path);
    if (!reader.load(path, keening::GameId::Tes3) || reader.format() != keening::EsmFormat::TES3) {
        m_last_error = "Could not append Morrowind ESS data: " + reader.last_error();
        return false;
    }
    keening::tes3::RecordParser parser;
    if (!parser.parse_layer(reader, m_world)) {
        m_last_error = "Could not parse records in Morrowind ESS save.";
        return false;
    }
    keening::tes3::RecordParser::build_indexes(m_world);
    m_model_index.rebuild(m_world);
    m_last_error.clear();
    return true;
}

godot::String GodowindRuntime::bake_keening_world_cache(const godot::String& output_path) {
    m_last_error.clear();
    if (m_game_id != "tes3") {
        m_last_error = "Keening world-cache baking is currently supported for TES3 only.";
        return {};
    }
    if (!m_world_loaded || m_world.raw_records.empty()) {
        m_last_error = "Load a TES3 plugin load order before baking its Keening cache.";
        return {};
    }

    const godot::String output = save_baked_world_cache(
        m_world, m_plugin_load_order, m_game_id, output_path, m_last_error);
    return output;
}

bool GodowindRuntime::load_terrain_data(const godot::PackedStringArray& selected_plugins) {
    m_last_error.clear();
    m_world_loaded = false;
    finish_cell_asset_prefetch();
    unload_terrain();

    if (m_game_id == "tes4" || m_game_id == "fo3" || m_game_id == "fnv") {
        if (!load_game(selected_plugins)) return false;
        if (m_tes4_world.lands.empty()) {
            m_last_error = "No TES4-family LAND records were found in the selected load order.";
            return false;
        }
        m_last_error.clear();
        return true;
    }
    if (m_game_id != "tes3") {
        m_last_error = "Unknown game id '" + m_game_id + "'. Use tes3, tes4, fo3, or fnv.";
        return false;
    }
    if (!prepare_load_order(selected_plugins)) return false;

    m_bsas.clear();
    m_bsa_path.clear();
    m_land_texture_cache.clear();
    m_item_icon_cache.clear();
    m_nif_mesh_cache.clear();
    m_sound_stream_cache.clear();
    m_footstep_sound_cursor = 0;
    m_prefetched_asset_bytes.clear();
    m_world = keening::tes3::WorldData{};
    m_model_index = {};
    keening::tes3::RecordParser parser;
    int loaded = 0;
    int plugin_index = 0;
    for (const auto& name : m_plugin_load_order) {
        report_load_progress(this, "Plugin", name,
                             ++plugin_index, static_cast<int>(m_plugin_load_order.size()));
        const fs::path path = fs::path(m_data_files) / name;
        keening::ESMReader reader;
        if (!reader.load(path.string())) {
            m_last_error = "Failed to load plugin " + name + ": " + reader.last_error();
            return false;
        }
        const size_t first_land = m_world.lands.size();
        const size_t first_ltex = m_world.ltex.size();
        if (!parser.parse_layer(reader, m_world)) {
            m_last_error = "Failed to interpret TES3 records in " + name;
            return false;
        }
        bind_land_textures(m_world, first_land, first_ltex);
        m_plugin_path = path.string();
        ++loaded;
    }

    keening::tes3::RecordParser::build_indexes(m_world);
    mount_all_bsas();
    m_model_index.rebuild(m_world);
    m_world_loaded = loaded > 0 && !m_world.lands.empty();
    if (!m_world_loaded) {
        m_last_error = "Selected plugins did not contain LAND records";
        return false;
    }
    godot::UtilityFunctions::print(
        "GodowindRuntime: terrain plugins=", loaded,
        " lands=", static_cast<int64_t>(m_world.lands.size()),
        " ltex=", static_cast<int64_t>(m_world.ltex.size()),
        " bsas=", static_cast<int64_t>(m_bsas.size()));
    return true;
}

bool GodowindRuntime::open_bsa(const godot::String& bsa_filename) {
    m_last_error.clear();
    if (m_data_files.empty()) {
        m_last_error = "Data Files path not set";
        return false;
    }
    std::string name = gd_to_std(bsa_filename);
    if (name.empty()) name = "Morrowind.bsa";
    const fs::path path = fs::path(m_data_files) / name;
    if (!fs::is_regular_file(path)) {
        m_last_error = "BSA not found under Data Files: " + path.string();
        return false;
    }
    auto archive = sunder::stream_bsa(path.string());
    if (!archive || !archive->is_open()) {
        m_last_error = archive ? archive->last_error() : "stream_bsa failed";
        return false;
    }
    m_bsa_path = path.string();
    m_bsas.push_back(std::move(archive));
    godot::UtilityFunctions::print("GodowindRuntime: mounted BSA ", std_to_gd(path.string()),
        " files=", static_cast<int64_t>(m_bsas.back()->file_count()));
    return true;
}

bool GodowindRuntime::open_media_archive(const godot::String& archive_path) {
    m_last_error.clear();
    const std::string path = gd_to_std(archive_path);
    if (path.empty() || !fs::is_regular_file(path)) {
        m_media_archive.reset();
        m_last_error = "BSA archive path is empty or does not exist";
        return false;
    }
    m_media_archive = sunder::stream_bsa(path);
    if (!m_media_archive || !m_media_archive->is_open()) {
        m_media_archive.reset();
        m_last_error = "Sunder could not open the BSA archive: " + path;
        return false;
    }
    return true;
}

godot::PackedStringArray GodowindRuntime::list_media_archive_entries() const {
    godot::PackedStringArray entries;
    if (!m_media_archive || !m_media_archive->is_open()) return entries;
    for (const auto& name : m_media_archive->list_files())
        entries.push_back(std_to_gd(name));
    return entries;
}

godot::PackedByteArray GodowindRuntime::read_media_archive_entry(const godot::String& entry_path) {
    godot::PackedByteArray output;
    m_last_error.clear();
    if (!m_media_archive || !m_media_archive->is_open()) {
        m_last_error = "No media BSA archive is open";
        return output;
    }
    auto stream = m_media_archive->open_entry(gd_to_std(entry_path));
    if (!stream || !stream->good()) {
        m_last_error = "Could not read BSA entry: " + gd_to_std(entry_path);
        return output;
    }
    const auto bytes = stream->read_all();
    if (bytes.empty()) {
        m_last_error = "BSA entry is empty or unreadable: " + gd_to_std(entry_path);
        return output;
    }
    output.resize(static_cast<int64_t>(bytes.size()));
    std::memcpy(output.ptrw(), bytes.data(), bytes.size());
    return output;
}

godot::Ref<godot::Image> GodowindRuntime::decode_dds_bytes(const godot::PackedByteArray& packed) {
    m_last_error.clear();
    if (packed.is_empty()) {
        m_last_error = "DDS image data is empty";
        return {};
    }
    std::vector<uint8_t> bytes(static_cast<size_t>(packed.size()));
    std::memcpy(bytes.data(), packed.ptr(), bytes.size());
    int width = 0, height = 0, channels = 0;
    std::vector<uint8_t> pixels;
    if (!sunder::decode_dds(bytes, width, height, channels, pixels) || width <= 0 || height <= 0 ||
        (channels != 3 && channels != 4)) {
        m_last_error = "Sunder could not decode this DDS format";
        return {};
    }
    godot::PackedByteArray data;
    data.resize(static_cast<int64_t>(pixels.size()));
    std::memcpy(data.ptrw(), pixels.data(), pixels.size());
    const godot::Image::Format format = channels == 4
        ? godot::Image::FORMAT_RGBA8 : godot::Image::FORMAT_RGB8;
    return godot::Image::create_from_data(width, height, false, format, data);
}

godot::Ref<godot::Image> GodowindRuntime::load_item_icon(const godot::String& item_id_value) {
    const std::string wanted = lower_copy(gd_to_std(item_id_value));
    std::string icon_path;
    const auto find_icon = [&](const auto& records) {
        for (auto it = records.rbegin(); it != records.rend(); ++it) {
            if (lower_copy(it->editor_id) != wanted) continue;
            if constexpr (requires { it->icon_path; }) icon_path = it->icon_path;
            if (!icon_path.empty()) return true;
        }
        return false;
    };
    if (!find_icon(m_world.weapons) && !find_icon(m_world.armors)
        && !find_icon(m_world.clothings) && !find_icon(m_world.books)
        && !find_icon(m_world.alchemies) && !find_icon(m_world.ingredients)
        && !find_icon(m_world.misc_items) && !find_icon(m_world.keys)
        && !find_icon(m_world.apparatuses) && !find_icon(m_world.repair_items)
        && !find_icon(m_world.lockpicks) && !find_icon(m_world.probes)) return {};
    const std::string cache_key = wraithguard::normalize_asset_path(icon_path);
    if (const auto cached = m_item_icon_cache.find(cache_key); cached != m_item_icon_cache.end())
        return cached->second;
    auto stream = open_asset_stream(icon_path);
    if (!stream || !stream->good()) return {};
    const auto bytes = stream->read_all();
    int width = 0, height = 0, channels = 0;
    std::vector<uint8_t> pixels;
    const bool decoded = sunder::is_tga(bytes)
        ? sunder::decode_tga(bytes, width, height, channels, pixels)
        : sunder::decode_dds(bytes, width, height, channels, pixels);
    if (!decoded || width <= 0 || height <= 0 || (channels != 3 && channels != 4)) return {};
    godot::PackedByteArray packed;
    packed.resize(static_cast<int64_t>(pixels.size()));
    std::memcpy(packed.ptrw(), pixels.data(), pixels.size());
    const auto format = channels == 4 ? godot::Image::FORMAT_RGBA8 : godot::Image::FORMAT_RGB8;
    auto image = godot::Image::create_from_data(width, height, false, format, packed);
    if (image.is_valid()) m_item_icon_cache.emplace(cache_key, image);
    return image;
}

godot::Ref<godot::Image> GodowindRuntime::load_asset_image(const godot::String& asset_path_value) {
    const std::string path = gd_to_std(asset_path_value);
    auto stream = open_asset_stream(path);
    if (!stream || !stream->good()) return {};
    return image_texture_from_bytes(stream->read_all(), path);
}

bool GodowindRuntime::convert_video_to_ogv(
    const godot::String& input_path, const godot::String& output_path) {
    m_last_error.clear();
    const fs::path input(gd_to_std(input_path));
    const fs::path output(gd_to_std(output_path));
    std::error_code ec;
    if (!fs::is_regular_file(input, ec)) {
        m_last_error = "Video source does not exist: " + input.string();
        return false;
    }
    if (fs::exists(output, ec)) {
        m_last_error = "Refusing to overwrite video output: " + output.string();
        return false;
    }
    fs::create_directories(output.parent_path(), ec);
    if (ec) {
        m_last_error = "Could not create video output folder: " + output.parent_path().string();
        return false;
    }
    sunder::BikConverter converter;
    if (!converter.is_available()) {
        m_last_error = "Sunder could not find FFmpeg or an embedded video backend";
        return false;
    }
    if (!converter.convert_to_ogv(input.string(), output.string()) || !fs::is_regular_file(output, ec)) {
        fs::remove(output, ec);
        m_last_error = "Sunder failed to convert video to OGV: " + input.filename().string();
        return false;
    }
    return true;
}

bool GodowindRuntime::mount_all_bsas() {
    if (m_data_files.empty() || !fs::is_directory(m_data_files)) return false;
    m_bsas.clear();
    m_bsa_path.clear();

    std::map<std::string, fs::path> available;
    std::error_code ec;
    for (auto it = fs::directory_iterator(m_data_files, ec); it != fs::directory_iterator(); ++it) {
        if (!it->is_regular_file(ec)) continue;
        if (lower_copy(it->path().extension().string()) == ".bsa")
            available[lower_copy(it->path().filename().string())] = it->path();
    }

    std::set<std::string> mounted;
    auto mount = [&](const fs::path& path) {
        const std::string key = lower_copy(path.filename().string());
        if (mounted.count(key)) return;
        auto archive = sunder::stream_bsa(path.string());
        if (!archive || !archive->open(path.string())) return;
        m_bsas.push_back(std::move(archive));
        mounted.insert(key);
        if (m_bsa_path.empty()) m_bsa_path = path.string();
    };

    // TES3 pairs plugins and BSAs. Later games use a game-wide archive set
    // (for example Fallout - Meshes.bsa), so mount all available archives in
    // stable filename order and let Sunder resolve the requested asset path.
    if (m_game_id != "tes3") {
        for (const auto& [key, path] : available) {
            (void)key;
            mount(path);
        }
        return !m_bsas.empty();
    }

    // Mount selected TES3 plugins and their masters only; unrelated archives
    // would waste memory and startup time.
    for (const auto& plugin : m_plugin_load_order) {
        const std::string stem = lower_copy(fs::path(plugin).stem().string() + ".bsa");
        auto it = available.find(stem);
        if (it != available.end()) mount(it->second);
    }
    return !m_bsas.empty();
}

void GodowindRuntime::set_debug_mode(bool enabled) {
    m_debug_mode = enabled;
    const bool visible = enabled;
    std::function<void(godot::Node*)> update_markers = [&](godot::Node* node) {
        if (!node) return;
        if (node->has_meta("kagrenac_marker")) {
            if (auto* visual = godot::Object::cast_to<godot::VisualInstance3D>(node))
                visual->set_visible(visible);
        }
        if (node->has_meta("kagrenac_debug_collision")) {
            if (auto* shape = godot::Object::cast_to<godot::CollisionShape3D>(node))
                shape->set_visible(visible);
        }
        for (int i = 0; i < node->get_child_count(); ++i) update_markers(node->get_child(i));
    };
    for (auto* root : m_loaded_roots) update_markers(root);
    for (auto* root : m_terrain_roots) update_markers(root);
}

bool GodowindRuntime::get_debug_mode() const { return m_debug_mode; }

float GodowindRuntime::get_gmst_float(const godot::String& setting_id, float fallback) const {
    const std::string key = lower_copy(gd_to_std(setting_id));
    for (auto it = m_world.gmst.rbegin(); it != m_world.gmst.rend(); ++it) {
        if (lower_copy(it->editor_id) != key) continue;
        if (it->type == keening::tes3::GMSTRecord::Float) return it->float_value;
        if (it->type == keening::tes3::GMSTRecord::Integer) return static_cast<float>(it->int_value);
    }
    return fallback;
}

bool GodowindRuntime::play_background_music(const godot::String& asset_path) {
    auto stream = open_asset_stream(gd_to_std(asset_path));
    if (!stream || !stream->good()) {
        m_last_error = "Music asset not found: " + gd_to_std(asset_path);
        godot::UtilityFunctions::push_warning(std_to_gd("GodowindRuntime: " + m_last_error));
        return false;
    }
    const auto bytes = stream->read_all();
    godot::Ref<godot::AudioStream> audio = decode_audio_stream(bytes, gd_to_std(asset_path), true);
    if (!audio.is_valid()) {
        m_last_error = "Unsupported music format: " + gd_to_std(asset_path);
        godot::UtilityFunctions::push_warning(std_to_gd("GodowindRuntime: " + m_last_error));
        return false;
    }
    if (!m_music_player) {
        m_music_player = memnew(godot::AudioStreamPlayer);
        m_music_player->set_name("BackgroundMusic");
        add_child(m_music_player);
    }
    m_music_player->stop();
    m_music_player->set_stream(audio);
    m_music_player->play();
    m_last_error.clear();
    return true;
}

void GodowindRuntime::stop_background_music() {
    if (m_music_player) m_music_player->stop();
}

bool GodowindRuntime::play_sound_effect(const godot::String& sound_id_value,
                                        const godot::Vector3& position) {
    m_last_error.clear();
    const std::string sound_id = lower_copy(gd_to_std(sound_id_value));
    const auto fail = [&](const std::string& reason) {
        m_last_error = reason;
        godot::UtilityFunctions::push_warning(std_to_gd("GodowindRuntime: " + reason));
        return false;
    };
    const auto* selected = wraithguard::tes3::find_sound(m_world, sound_id);
    if (!selected)
        return fail("Sound record not found in loaded plugins: " + gd_to_std(sound_id_value));
    if (selected->sound_path.empty())
        return fail("Sound record has no asset path: " + selected->editor_id);

    const std::string cache_key = wraithguard::normalize_asset_path(selected->sound_path);
    godot::Ref<godot::AudioStream> audio;
    const auto cached = m_sound_stream_cache.find(cache_key);
    if (cached != m_sound_stream_cache.end()) {
        audio = cached->second;
    } else {
        auto stream = open_asset_stream(selected->sound_path);
        if (!stream || !stream->good())
            return fail("Sound asset not found: " + selected->sound_path +
                        " (record " + selected->editor_id + ")");
        audio = decode_audio_stream(stream->read_all(), selected->sound_path, false);
        if (!audio.is_valid())
            return fail("Unsupported or invalid sound asset: " + selected->sound_path +
                        " (record " + selected->editor_id + ")");
        m_sound_stream_cache.emplace(cache_key, audio);
    }

    auto* player = memnew(godot::AudioStreamPlayer3D);
    player->set_name(std_to_gd("Sound_" + sanitize_node_name(sound_id)));
    player->set_stream(audio);
    if (selected->max_distance > 0)
        player->set_max_distance(wraithguard::to_godot(static_cast<float>(selected->max_distance)));
    if (selected->min_distance > 0)
        player->set_unit_size(std::max(0.1f, wraithguard::to_godot(static_cast<float>(selected->min_distance))));
    if (selected->volume < 1.0f)
        player->set_volume_db(20.0f * std::log10(std::max(selected->volume, 0.0001f)));
    add_child(player);
    player->set_global_position(position);
    player->connect("finished", godot::Callable(player, "queue_free"));
    player->play();
    m_last_error.clear();
    return true;
}

bool GodowindRuntime::play_footstep(const godot::Vector3& position) {
    // TES3's SOUN table contains several unrelated foot sounds (swimming,
    // landing, animals, and material-specific sets). Selecting by substring
    // played those randomly. Until actor equipment/material context is
    // available, use only Morrowind's explicit bare-foot left/right pair.
    constexpr std::array<const char*, 2> kBareFootsteps = {
        "footbareleft", "footbareright"
    };
    const std::size_t preferred_index = m_footstep_sound_cursor++ % kBareFootsteps.size();
    const auto* sound = wraithguard::tes3::find_sound(m_world, kBareFootsteps[preferred_index]);
    if (!sound || sound->sound_path.empty()) {
        const auto* alternate = wraithguard::tes3::find_sound(
            m_world, kBareFootsteps[(preferred_index + 1) % kBareFootsteps.size()]);
        if (!alternate || alternate->sound_path.empty()) {
            godot::UtilityFunctions::push_warning(
                "GodowindRuntime: TES3 bare-footstep sound records are unavailable");
            return false;
        }
        sound = alternate;
    }
    return play_sound_effect(std_to_gd(sound->editor_id), position);
}

godot::PackedStringArray GodowindRuntime::list_interior_cells() const {
    godot::PackedStringArray out;
    for (const auto& c : m_world.cells) {
        if (c.is_interior)
            out.push_back(std_to_gd(c.editor_id));
    }
    return out;
}

godot::PackedStringArray GodowindRuntime::list_exterior_cells() const {
    godot::PackedStringArray out;
    for (const auto& c : m_world.cells) {
        if (c.is_exterior())
            out.push_back(std_to_gd(c.grid_key()));
    }
    return out;
}

godot::Array GodowindRuntime::get_exterior_map_data() const {
    godot::Array out;
    for (const auto& cell : m_world.cells) {
        if (!cell.is_exterior()) continue;
        godot::Dictionary item;
        item["grid_x"] = cell.grid_x;
        item["grid_y"] = cell.grid_y;
        item["name"] = std_to_gd(cell.editor_id);
        item["map_color"] = static_cast<int64_t>(cell.map_color);
        item["has_map_color"] = cell.has_map_color;
        godot::Array pois;
        for (const auto& ref : cell.references) {
            if (!ref.has_destination && !ref.has_destination_grid) continue;
            godot::Dictionary poi;
            poi["position"] = wraithguard::tes3_point_to_godot(ref.position);
            poi["name"] = std_to_gd(ref.destination_cell.empty() ? ref.object_id : ref.destination_cell);
            poi["kind"] = "door";
            pois.push_back(poi);
        }
        item["pois"] = pois;
        out.push_back(item);
    }
    return out;
}

const keening::tes3::CellRecord* GodowindRuntime::find_cell(const std::string& id) const {
    if (m_model_index.indexes_records()) return m_model_index.find_cell(id);
    return wraithguard::tes3::find_cell(m_world, id);
}

const keening::tes3::LightRecord* GodowindRuntime::find_light(const std::string& id) const {
    if (m_model_index.indexes_records()) return m_model_index.find_light(id);
    return wraithguard::tes3::find_light(m_world, id);
}

const keening::tes3::LandRecord* GodowindRuntime::find_land(int grid_x, int grid_y) const {
    const auto key = std::to_string(grid_x) + "_" + std::to_string(grid_y);
    auto it = m_world.lands_by_grid.find(key);
    return it == m_world.lands_by_grid.end() ? nullptr : it->second;
}

godot::String GodowindRuntime::resolve_model(const godot::String& object_id) const {
    return std_to_gd(resolve_modl(gd_to_std(object_id)));
}


std::string GodowindRuntime::resolve_modl(const std::string& object_id) const {
    return m_model_index.model_path(object_id);
}


std::string GodowindRuntime::find_loose_asset(const std::string& asset_path) const {
    std::string key = asset_path;
    std::replace(key.begin(), key.end(), '\\', '/');
    while (key.rfind("./", 0) == 0) key.erase(0, 2);
    while (!key.empty() && key.front() == '/') key.erase(key.begin());
    const std::string wanted = lower_copy(key);

    std::error_code ec;
    const godot::String baked_root = "res://data_files/" + std_to_gd(m_game_id);
    const fs::path baked_root_path = fs::path(gd_to_std(
        godot::ProjectSettings::get_singleton()->globalize_path(baked_root)));
    const fs::path runtime_root = fs::path(gd_to_std(godot::OS::get_singleton()->get_user_data_dir()))
        / "data_files" / m_game_id;
    const fs::path baked_candidate = baked_root_path / fs::path(key);
    if (fs::is_regular_file(baked_candidate, ec)) return baked_candidate.string();
    ec.clear();
    const fs::path runtime_candidate = runtime_root / fs::path(key);
    if (fs::is_regular_file(runtime_candidate, ec)) return runtime_candidate.string();
    const auto candidate = fs::path(m_data_files) / fs::path(key);
    if (fs::is_regular_file(candidate, ec)) return candidate.string();

    // One case-insensitive index for the whole Data Files tree. Building it on
    // every missed texture made cell loads look frozen.
    struct LooseIndex {
        std::string root;
        std::map<std::string, std::string> by_rel;
    };
    static LooseIndex index;
    static std::mutex index_mutex;
    const std::lock_guard<std::mutex> index_lock(index_mutex);
    const std::string index_key = baked_root_path.string() + "|" + runtime_root.string() + "|" + m_data_files;
    if (index.root != index_key) {
        index = {};
        index.root = index_key;
        for (const auto& search_root : {baked_root_path.string(), runtime_root.string(), m_data_files}) {
            ec.clear();
            for (fs::recursive_directory_iterator it(search_root, fs::directory_options::skip_permission_denied, ec), end;
                 it != end && !ec; it.increment(ec)) {
                if (!it->is_regular_file(ec)) continue;
                const std::string rel = lower_copy(it->path().lexically_relative(search_root).generic_string());
                index.by_rel.emplace(rel, it->path().string());
            }
        }
    }
    if (const auto it = index.by_rel.find(wanted); it != index.by_rel.end()) return it->second;
    return {};
}

sunder::ByteStreamPtr GodowindRuntime::open_asset_stream(const std::string& asset_path) const {
    const std::vector<std::string> keys = wraithguard::asset_lookup_keys(asset_path);

    // Project/runtime baked loose assets override source assets. Source loose
    // files then override archives; archive priority follows plugin order.
    // Land textures often use .dds while LTEX still names a .tga.
    {
        struct ResourceAssetIndex {
            std::string root;
            std::map<std::string, godot::String> files;
        };
        static ResourceAssetIndex index;
        static std::mutex index_mutex;
        const godot::String resource_root = "res://data_files/" + std_to_gd(m_game_id);
        const std::string root_path = gd_to_std(resource_root);
        const std::lock_guard<std::mutex> lock(index_mutex);
        if (index.root != root_path) {
            index = {};
            index.root = root_path;
            std::function<void(const godot::String&, const std::string&)> scan_directory;
            scan_directory = [&](const godot::String& directory, const std::string& relative) {
                godot::Ref<godot::DirAccess> access = godot::DirAccess::open(directory);
                if (!access.is_valid()) return;
                for (const godot::String& filename : access->get_files()) {
                    if (filename.ends_with(".import")) continue;
                    std::string rel = relative.empty() ? gd_to_std(filename) : relative + "/" + gd_to_std(filename);
                    std::replace(rel.begin(), rel.end(), '\\', '/');
                    index.files.emplace(lower_copy(rel), directory.path_join(filename));
                }
                for (const godot::String& child : access->get_directories()) {
                    const std::string child_rel = relative.empty()
                        ? gd_to_std(child) : relative + "/" + gd_to_std(child);
                    scan_directory(directory.path_join(child), child_rel);
                }
            };
            scan_directory(resource_root, std::string{});
        }
        for (const auto& candidate : keys) {
            std::string key = candidate;
            std::replace(key.begin(), key.end(), '\\', '/');
            const auto found = index.files.find(lower_copy(key));
            if (found == index.files.end()) continue;
            godot::Ref<godot::FileAccess> file = godot::FileAccess::open(
                found->second, godot::FileAccess::ModeFlags::READ);
            if (!file.is_valid()) continue;
            const godot::PackedByteArray bytes = file->get_buffer(file->get_length());
            std::vector<std::uint8_t> payload(static_cast<std::size_t>(bytes.size()));
            if (!payload.empty()) std::memcpy(payload.data(), bytes.ptr(), payload.size());
            return sunder::stream_bytes(std::move(payload));
        }
    }
    for (const auto& candidate : keys) {
        if (const std::string loose = find_loose_asset(candidate); !loose.empty()) {
            auto stream = sunder::stream_file(loose);
            if (stream && stream->good()) return stream;
        }
    }

    for (auto it = m_bsas.rbegin(); it != m_bsas.rend(); ++it) {
        if (!*it || !(*it)->is_open()) continue;
        for (const auto& candidate : keys) {
            if ((*it)->has_file(candidate)) {
                auto stream = (*it)->open_entry(candidate);
                if (stream && stream->good()) return stream;
            }
        }
    }

    return {};
}

bool GodowindRuntime::start_cell_asset_prefetch(
    const godot::String& cell_id, bool include_transition_destinations) {
    m_last_error.clear();
    if (!m_world_loaded) {
        m_last_error = "No plugin loaded";
        return false;
    }
    if (m_cell_prefetch_running.load()) {
        m_last_error = "Cell asset prefetch is already running";
        return false;
    }
    finish_cell_asset_prefetch();

    const std::string id = gd_to_std(cell_id);
    const auto* cell = find_cell(id);
    if (!cell) {
        m_last_error = "Cell not found: " + id;
        return false;
    }

    std::vector<const keening::tes3::CellRecord*> cells_to_prefetch{cell};
    std::set<std::pair<int, int>> exterior_grids;
    if (cell->is_interior && include_transition_destinations) {
        for (const auto& reference : cell->references) {
            if (!wraithguard::tes3::has_transition(reference)) continue;
            if (reference.has_destination_grid) {
                exterior_grids.emplace(reference.destination_grid_x, reference.destination_grid_y);
            } else if (!reference.destination_cell.empty()) {
                if (const auto* destination = find_cell(reference.destination_cell);
                    destination && destination->is_exterior())
                    exterior_grids.emplace(destination->grid_x, destination->grid_y);
            } else if (reference.has_destination) {
                exterior_grids.insert(wraithguard::tes3::exterior_grid(reference.destination_position));
            }
        }
    } else if (!cell->is_interior) {
        exterior_grids.emplace(cell->grid_x, cell->grid_y);
    }
    // A door's destination neighborhood is the world shown immediately after
    // leaving an interior. Warm those static meshes during the intro as well.
    for (const auto& [center_x, center_y] : exterior_grids) {
        for (int grid_y = center_y - 1; grid_y <= center_y + 1; ++grid_y) {
            for (int grid_x = center_x - 1; grid_x <= center_x + 1; ++grid_x) {
                const std::string grid_key = std::to_string(grid_x) + "_" + std::to_string(grid_y);
                if (const auto* exterior = find_cell(grid_key); exterior && exterior->is_exterior())
                    cells_to_prefetch.push_back(exterior);
            }
        }
    }
    std::set<std::string> unique_paths;
    const auto add_uncached_mesh = [&](const std::string& path) {
        if (path.empty()) return;
        const auto key = wraithguard::normalize_asset_path(path);
        if (!key.empty() && !m_nif_mesh_cache.contains(key)) unique_paths.insert(path);
    };
    const auto add_uncached_land_texture = [&](const std::string& path) {
        if (path.empty()) return;
        if (!m_land_texture_cache.contains(lower_copy(path))) unique_paths.insert(path);
    };
    for (const auto* source_cell : cells_to_prefetch) {
        const auto portable_cell = wraithguard::tes3::resolve_cell_content(
            m_world, m_model_index, *source_cell);
        for (const auto& reference : portable_cell.references) {
            add_uncached_mesh(reference.model_path);
            for (const auto& body_part : reference.actor_body_parts)
                add_uncached_mesh(body_part.model_path);
        }
        if (source_cell->is_exterior()) {
            if (const auto* land = find_land(source_cell->grid_x, source_cell->grid_y)) {
                for (const uint16_t texture_index : land->texture_indices) {
                    if (texture_index == 0) {
                        add_uncached_land_texture("textures/_land_default.dds");
                    } else if (static_cast<size_t>(texture_index - 1) < m_world.ltex.size()) {
                        add_uncached_land_texture(m_world.ltex[texture_index - 1].texture_path);
                    }
                }
            }
        }
    }
    add_uncached_mesh(std::string(wraithguard::tes3::kMissingMeshFallbackPath));
    std::vector<std::string> paths(unique_paths.begin(), unique_paths.end());
    {
        const std::lock_guard<std::mutex> lock(m_cell_prefetch_mutex);
        m_prefetched_asset_bytes.clear();
        m_cell_prefetch_item.clear();
        m_cell_prefetch_error.clear();
    }
    m_cell_prefetch_current.store(0);
    m_cell_prefetch_total.store(static_cast<int>(paths.size()));
    m_cell_prefetch_running.store(true);
    m_cell_prefetch_thread = std::thread([this, paths = std::move(paths)]() mutable {
        try {
            constexpr size_t max_prefetch_bytes = 128u * 1024u * 1024u;
            size_t prefetched_bytes = 0;
            std::set<std::string> unique(paths.begin(), paths.end());
            for (size_t index = 0; index < paths.size(); ++index) {
                const auto& path = paths[index];
                {
                    const std::lock_guard<std::mutex> lock(m_cell_prefetch_mutex);
                    m_cell_prefetch_item = path;
                }
                auto stream = open_asset_stream(path);
                if (stream && stream->good()) {
                    auto bytes = stream->read_all();
                    if (!bytes.empty()) {
                        if (lower_copy(path).ends_with(".nif")) {
                            sunder::NIFConverter converter;
                            sunder::NIFInfo info;
                            if (converter.parse(bytes, info)) {
                                for (const auto& [texture_key, texture_value] : info.texture_lookup) {
                                    const std::string texture_path = wraithguard::normalize_asset_path(
                                        texture_value.empty() ? texture_key : texture_value);
                                    if (!texture_path.empty() && unique.insert(texture_path).second)
                                        paths.push_back(texture_path);
                                }
                            }
                        }
                        if (bytes.size() <= max_prefetch_bytes - prefetched_bytes) {
                            prefetched_bytes += bytes.size();
                            const std::lock_guard<std::mutex> lock(m_cell_prefetch_mutex);
                            m_prefetched_asset_bytes.emplace(wraithguard::normalize_asset_path(path), std::move(bytes));
                        }
                    }
                }
                m_cell_prefetch_current.fetch_add(1);
                m_cell_prefetch_total.store(static_cast<int>(paths.size()));
            }
        } catch (const std::exception& error) {
            const std::lock_guard<std::mutex> lock(m_cell_prefetch_mutex);
            m_cell_prefetch_error = error.what();
        } catch (...) {
            const std::lock_guard<std::mutex> lock(m_cell_prefetch_mutex);
            m_cell_prefetch_error = "Unknown worker error while reading cell assets";
        }
        m_cell_prefetch_running.store(false);
    });
    return true;
}

bool GodowindRuntime::is_cell_asset_prefetch_running() const {
    return m_cell_prefetch_running.load();
}

godot::Dictionary GodowindRuntime::get_cell_asset_prefetch_status() const {
    godot::Dictionary status;
    status["running"] = m_cell_prefetch_running.load();
    status["current"] = m_cell_prefetch_current.load();
    status["total"] = m_cell_prefetch_total.load();
    {
        const std::lock_guard<std::mutex> lock(m_cell_prefetch_mutex);
        status["item"] = std_to_gd(m_cell_prefetch_item);
        status["error"] = std_to_gd(m_cell_prefetch_error);
    }
    return status;
}

void GodowindRuntime::finish_cell_asset_prefetch() {
    if (m_cell_prefetch_thread.joinable()) m_cell_prefetch_thread.join();
    m_cell_prefetch_running.store(false);
}

std::vector<uint8_t> GodowindRuntime::take_prefetched_asset_bytes(const std::string& asset_path) {
    const std::lock_guard<std::mutex> lock(m_cell_prefetch_mutex);
    for (const auto& candidate : wraithguard::asset_lookup_keys(asset_path)) {
        const auto it = m_prefetched_asset_bytes.find(wraithguard::normalize_asset_path(candidate));
        if (it == m_prefetched_asset_bytes.end()) continue;
        auto bytes = std::move(it->second);
        m_prefetched_asset_bytes.erase(it);
        return bytes;
    }
    return {};
}

godot::Node3D* GodowindRuntime::load_tes4_cell_into(
    const godot::String& cell_id, godot::Node3D* parent) {
    const std::string requested = gd_to_std(cell_id);
    auto found = m_tes4_world.cells_by_editor_id.find(requested);
    if (found == m_tes4_world.cells_by_editor_id.end()) {
        found = std::find_if(m_tes4_world.cells_by_editor_id.begin(), m_tes4_world.cells_by_editor_id.end(),
            [&](const auto& entry) { return lower_copy(entry.first) == lower_copy(requested); });
    }
    if (found == m_tes4_world.cells_by_editor_id.end() || found->second == nullptr) {
        m_last_error = "TES4-family CELL not found: " + requested;
        return nullptr;
    }
    return load_tes4_cell_record_into(*found->second, parent);
}

godot::Node3D* GodowindRuntime::load_tes4_cell_record_into(
    const keening::tes4::CellRecord& cell, godot::Node3D* parent, bool register_for_unload) {
    auto* cell_root = memnew(godot::Node3D);
    cell_root->set_name(std_to_gd("Cell_" + sanitize_node_name(cell.editor_id)));
    cell_root->set_meta("kagrenac_cell", std_to_gd(cell.editor_id));
    cell_root->set_meta("kagrenac_interior", cell.is_interior);
    cell_root->set_meta("tes4_form_id", static_cast<int64_t>(cell.form_id));
    if (parent != nullptr) parent->add_child(cell_root);

    godot::Ref<wraithguard::AssetBuilder> builder;
    builder.instantiate();
    std::unordered_map<keening::tes4::FormID, std::string> models;
    std::unordered_map<keening::tes4::FormID, std::string> names;
    std::set<keening::tes4::FormID> door_ids;
    std::set<keening::tes4::FormID> light_ids;
    for (const auto& record : m_tes4_world.statics) { models[record.form_id] = record.model_path; names[record.form_id] = record.display_name.empty() ? record.editor_id : record.display_name; }
    for (const auto& record : m_tes4_world.containers) { models[record.form_id] = record.model_path; names[record.form_id] = record.display_name.empty() ? record.editor_id : record.display_name; }
    for (const auto& record : m_tes4_world.doors) { models[record.form_id] = record.model_path; names[record.form_id] = record.display_name.empty() ? record.editor_id : record.display_name; door_ids.insert(record.form_id); }
    for (const auto& record : m_tes4_world.activators) { models[record.form_id] = record.model_path; names[record.form_id] = record.display_name.empty() ? record.editor_id : record.display_name; }
    for (const auto& record : m_tes4_world.lights) { models[record.form_id] = record.model_path; names[record.form_id] = record.display_name.empty() ? record.editor_id : record.display_name; light_ids.insert(record.form_id); }
    for (const auto& record : m_tes4_world.weapons) { models[record.form_id] = record.model_path; names[record.form_id] = record.display_name.empty() ? record.editor_id : record.display_name; }
    for (const auto& record : m_tes4_world.armors) { models[record.form_id] = record.model_path; names[record.form_id] = record.display_name.empty() ? record.editor_id : record.display_name; }
    for (const auto& record : m_tes4_world.clothings) { models[record.form_id] = record.model_path; names[record.form_id] = record.display_name.empty() ? record.editor_id : record.display_name; }

    godot::Vector3 player_start(0.0f, 1.8f, 0.0f);
    float player_yaw = 0.0f;
    bool has_player_start = false;
    int placed = 0;
    int rendered = 0;
    int colliders = 0;
    for (const auto& ref : cell.references) {
        const auto name_it = names.find(ref.base_form_id);
        const auto model_it = models.find(ref.base_form_id);
        const std::string object_name = name_it == names.end() ? ref.object_id : name_it->second;
        const std::string model_path = model_it == models.end() ? std::string{} : model_it->second;
        const auto model_key = lower_copy(model_path);
        const bool marker = model_key.find("marker") != std::string::npos;
        const bool door = door_ids.count(ref.base_form_id) != 0;
        const bool light = light_ids.count(ref.base_form_id) != 0;
        const godot::Vector3 position(ref.position.x / 70.0f, ref.position.z / 70.0f,
                                      -ref.position.y / 70.0f);
        const godot::Vector3 euler(ref.rotation.x, ref.rotation.z, -ref.rotation.y);
        const float object_scale = ref.scale > 0.0f ? ref.scale : 1.0f;
        godot::Basis basis = godot::Basis::from_euler(euler).scaled(godot::Vector3(object_scale, object_scale, object_scale));
        const godot::Transform3D transform(basis, position);

        if (!has_player_start && cell.editor_id == (m_game_id == "tes4" ? "ImperialDungeon01" : "Vault101Demo")
            && object_name == "XMarkerHeading") {
            player_start = position + godot::Vector3(0.0f, 1.8f, 0.0f);
            player_yaw = -ref.rotation.z;
            has_player_start = true;
        }
        if (marker && !m_debug_mode) continue;

        auto* object_root = memnew(godot::Node3D);
        object_root->set_name(std_to_gd("Ref_" + sanitize_node_name(ref.object_id)));
        object_root->set_transform(transform);
        object_root->set_meta("tes4_ref_form_id", static_cast<int64_t>(ref.ref_form_id));
        object_root->set_meta("tes4_base_form_id", static_cast<int64_t>(ref.base_form_id));

        godot::Ref<godot::ArrayMesh> mesh;
        if (!model_path.empty() && builder.is_valid()) {
            const auto cache_key = wraithguard::normalize_asset_path(model_path);
            if (const auto cached = m_nif_mesh_cache.find(cache_key); cached != m_nif_mesh_cache.end()) {
                mesh = cached->second;
            } else {
                auto stream = open_asset_stream(model_path);
                if (stream && stream->good()) {
                    const auto bytes = stream->read_all();
                    godot::PackedByteArray packed;
                    packed.resize(static_cast<int64_t>(bytes.size()));
                    if (!bytes.empty()) std::memcpy(packed.ptrw(), bytes.data(), bytes.size());
                    mesh = builder->build_nif_bytes_with_textures(packed, std_to_gd(model_path),
                        [&](const std::string& texture_path) {
                            auto texture_stream = open_asset_stream(texture_path);
                            return texture_stream && texture_stream->good()
                                ? texture_stream->read_all() : std::vector<uint8_t>{};
                        });
                    if (mesh.is_valid()) m_nif_mesh_cache.emplace(cache_key, mesh);
                }
            }
        }

        if (mesh.is_valid() && mesh->get_surface_count() > 0) {
            auto* visual = memnew(godot::MeshInstance3D);
            visual->set_name("Visual");
            visual->set_mesh(mesh);
            visual->set_meta("nif_decoded", true);
            visual->set_meta("modl", std_to_gd(model_path));
            object_root->add_child(visual);
            ++rendered;
        } else if (!model_path.empty()) {
            object_root->set_meta("nif_decode_error", "Asset missing, unreadable, or unsupported: " + std_to_gd(model_path));
        }

        if (light) {
            for (const auto& record : m_tes4_world.lights) {
                if (record.form_id != ref.base_form_id) continue;
                auto* point = memnew(godot::OmniLight3D);
                point->set_name("PointLight");
                point->set_color(godot::Color(record.color.r, record.color.g, record.color.b, 1.0f));
                point->set_param(godot::Light3D::PARAM_RANGE, std::max(record.radius / 70.0f, 0.1f));
                object_root->add_child(point);
                break;
            }
        }

        const godot::PackedVector3Array faces = mesh.is_valid() ? collision_faces_for(mesh) : godot::PackedVector3Array{};
        const bool has_havok_link = mesh.is_valid() && mesh->has_meta("kagrenac_has_collision_object");
        const godot::AABB nif_bounds = mesh.is_valid() ? mesh->get_aabb() : godot::AABB{};
        const godot::Vector3 nif_bounds_size = nif_bounds.size;
        const float nif_bounds_largest = std::max({nif_bounds_size.x, nif_bounds_size.y, nif_bounds_size.z});
        const bool has_proxy_bounds = has_havok_link && nif_bounds_size.x > 0.01f
            && nif_bounds_size.y > 0.01f && nif_bounds_size.z > 0.01f
            && std::isfinite(nif_bounds_largest) && nif_bounds_largest <= 100.0f;
        const bool solid = !marker && (door || !faces.is_empty() || has_proxy_bounds);
        if (solid) {
            auto* body = memnew(godot::StaticBody3D);
            body->set_name("CollisionAndInteraction");
            body->set_collision_layer(3);
            body->set_collision_mask(0);
            body->set_meta("kagrenac_debug_collision", true);
            auto* collision = memnew(godot::CollisionShape3D);
            collision->set_meta("kagrenac_debug_collision", true);
            collision->set_visible(m_debug_mode);
            if (!faces.is_empty()) {
                godot::Ref<godot::ConcavePolygonShape3D> shape;
                shape.instantiate();
                shape->set_faces(faces);
                collision->set_shape(shape);
            } else if (has_proxy_bounds) {
                // Preserve physical blocking when the NIF identifies an
                // attached Havok body but this reader cannot yet decode its
                // shape block. This AABB is deliberately a proxy; the
                // portable collision model will replace it with exact shapes.
                godot::Ref<godot::BoxShape3D> shape;
                shape.instantiate();
                shape->set_size(nif_bounds_size);
                collision->set_position(nif_bounds.position + nif_bounds_size * 0.5f);
                collision->set_shape(shape);
            } else {
                godot::Ref<godot::BoxShape3D> shape;
                shape.instantiate();
                shape->set_size(godot::Vector3(0.8f, 1.8f, 0.15f));
                collision->set_position(godot::Vector3(0.0f, 0.9f, 0.0f));
                collision->set_shape(shape);
            }
            body->add_child(collision);
            if (door) {
                godot::Dictionary detail;
                detail["kind"] = "door";
                detail["name"] = std_to_gd(object_name);
                detail["id"] = std_to_gd(ref.object_id);
                detail["lock_id"] = std_to_gd(std::to_string(ref.ref_form_id));
                detail["locked"] = ref.lock_level > 0;
                detail["lock_level"] = ref.lock_level;
                detail["key_id"] = static_cast<int64_t>(ref.lock_key_id);
                body->set_meta("kagrenac_inspection", detail);
                body->set_meta("kagrenac_door_mesh", object_root->get_node_or_null("Visual"));
                body->set_meta("kagrenac_closed_yaw", euler.y);
                body->set_meta("kagrenac_open", false);
                body->set_meta("kagrenac_door_busy", false);
            }
            object_root->add_child(body);
            object_root->set_meta("kagrenac_collision", true);
            ++colliders;
        }
        if (marker) {
            object_root->set_meta("kagrenac_marker", true);
            object_root->set_visible(m_debug_mode);
        }
        cell_root->add_child(object_root);
        ++placed;
    }
    cell_root->set_meta("kagrenac_player_start_position", player_start);
    cell_root->set_meta("kagrenac_player_start_yaw", player_yaw);
    if (register_for_unload && std::find(m_loaded_roots.begin(), m_loaded_roots.end(), cell_root) == m_loaded_roots.end())
        m_loaded_roots.push_back(cell_root);
    godot::UtilityFunctions::print("GodowindRuntime: built TES4 test cell ", std_to_gd(cell.editor_id),
        " placed=", placed, " rendered=", rendered, " colliders=", colliders,
        " start_marker=", has_player_start);
    m_last_error.clear();
    return cell_root;
}

godot::Node3D* GodowindRuntime::load_cell(const godot::String& cell_id) {
    return load_cell_into(cell_id, this);
}

godot::Node3D* GodowindRuntime::load_cell_into(const godot::String& cell_id, godot::Node3D* parent) {
    m_last_error.clear();
    if (!m_world_loaded) {
        m_last_error = "No plugin loaded";
        godot::UtilityFunctions::push_error(std_to_gd(m_last_error));
        return nullptr;
    }

    // Editor-baked CELL scenes are the preferred representation when present.
    // A missing or invalid scene falls through to the source ESM/BSA pipeline.
    godot::String baked_name = cell_id.to_lower();
    baked_name = baked_name.replace("/", "_").replace("\\", "_").replace(" ", "_").replace(":", "_");
    const godot::String project_scene = "res://data_files/" + std_to_gd(m_game_id)
        + "/cells/" + baked_name + ".tscn";
    const godot::String runtime_scene = "user://data_files/" + std_to_gd(m_game_id)
        + "/cells/" + baked_name + ".tscn";
    godot::Ref<godot::Resource> baked_resource;
    godot::String baked_path;
    for (const auto& candidate : {project_scene, runtime_scene}) {
        if (!godot::ResourceLoader::get_singleton()->exists(candidate)) continue;
        baked_resource = godot::ResourceLoader::get_singleton()->load(candidate);
        if (baked_resource.is_valid()) {
            baked_path = candidate;
            break;
        }
    }
    godot::Ref<godot::PackedScene> baked_scene = baked_resource;
    if (baked_scene.is_valid()) {
        godot::Node* instance = baked_scene->instantiate();
        auto* baked_root = godot::Object::cast_to<godot::Node3D>(instance);
        if (baked_root != nullptr) {
            if (parent != nullptr) parent->add_child(baked_root);
            m_last_error.clear();
            return baked_root;
        }
        if (instance != nullptr) instance->queue_free();
        godot::UtilityFunctions::push_warning("GodowindRuntime: baked CELL scene root is not Node3D; using source records: " + baked_path);
    }

    if (m_game_id != "tes3")
        return load_tes4_cell_into(cell_id, parent);

    std::string id = gd_to_std(cell_id);
    const keening::tes3::CellRecord* cell = find_cell(id);
    if (!cell) {
        m_last_error = "Cell not found: " + id;
        godot::UtilityFunctions::push_error(std_to_gd(m_last_error));
        return nullptr;
    }

    if (m_bsas.empty()) {
        // Best-effort auto mount. This still only opens source archives; it never extracts them.
        mount_all_bsas();
    }

    auto* root = memnew(godot::Node3D);
    root->set_name(std_to_gd("Cell_" + sanitize_node_name(cell->editor_id.empty() ? id : cell->editor_id)));
    attach_cell_metadata(root, *cell, m_world);

    int placed = 0;
    int with_modl = 0;
    int streamed = 0;
    godot::PackedStringArray missing_assets;
    std::set<std::string> missing_asset_diagnostics;
    const auto add_missing_asset = [&](const std::string& diagnostic) {
        if (missing_asset_diagnostics.insert(diagnostic).second)
            missing_assets.push_back(std_to_gd(diagnostic));
    };
    godot::Vector3 center(0, 0, 0);
    int center_count = 0;
    godot::Ref<wraithguard::AssetBuilder> builder;
    builder.instantiate();
    std::vector<godot::AudioStreamPlayer3D*> pending_emitters;
    const auto portable_cell = wraithguard::tes3::resolve_cell_content(m_world, m_model_index, *cell);
    std::unordered_map<std::string, std::string> failed_meshes;
    const auto load_mesh = [&](const std::string& path, const std::string& object_id)
        -> godot::Ref<godot::ArrayMesh> {
        const auto key = wraithguard::normalize_asset_path(path);
        if (const auto cached = m_nif_mesh_cache.find(key); cached != m_nif_mesh_cache.end())
            return cached->second;
        if (!builder.is_valid() || failed_meshes.contains(key)) return {};

        auto bytes = take_prefetched_asset_bytes(path);
        if (bytes.empty()) {
            auto stream = open_asset_stream(path);
            if (stream && stream->good()) bytes = stream->read_all();
        }
        std::string failure = "Asset missing or unreadable";
        if (!bytes.empty()) {
            godot::PackedByteArray gd_bytes;
            gd_bytes.resize(static_cast<int64_t>(bytes.size()));
            std::memcpy(gd_bytes.ptrw(), bytes.data(), bytes.size());
            auto mesh = builder->build_nif_bytes_with_textures(gd_bytes, std_to_gd(path),
                [&](const std::string& texture_path) {
                    auto prefetched = take_prefetched_asset_bytes(texture_path);
                    if (!prefetched.empty()) return prefetched;
                    auto stream = open_asset_stream(texture_path);
                    if (stream && stream->good()) return stream->read_all();
                    add_missing_asset("Texture " + texture_path + " (mesh " + path +
                                      ", object " + object_id + ")");
                    return std::vector<uint8_t>{};
                });
            if (mesh.is_valid() && (mesh->get_surface_count() > 0 || mesh->has_meta("kagrenac_collision"))) {
                m_nif_mesh_cache.emplace(key, mesh);
                return mesh;
            }
            failure = gd_to_std(builder->last_error());
            if (failure.empty()) failure = "No visible surfaces or usable collision geometry";
        }
        failed_meshes.emplace(key, std::move(failure));
        return {};
    };
    struct Inspection {
        std::string name;
        std::string script;
        std::string kind;
        std::string icon_path;
        std::string book_text;
        float weight = 0.0f;
        float value = 0.0f;
        bool has_item_stats = false;
        std::string sound_open;
        std::string sound_close;
        std::vector<std::pair<std::string, int32_t>> inventory;
    };
    std::unordered_map<std::string, Inspection> inspections;
    const auto record_inspections = [&](const auto& records, const char* kind) {
        for (const auto& record : records) {
            auto& target = inspections[lower_copy(record.editor_id)];
            target = {};
            target.kind = kind;
            if constexpr (requires { record.display_name; }) {
                if (!record.display_name.empty()) target.name = record.display_name;
            }
            if constexpr (requires { record.script_id; }) target.script = record.script_id;
            if constexpr (requires { record.icon_path; }) target.icon_path = record.icon_path;
            if constexpr (requires { record.inventory; }) {
                for (const auto& [item_id, count] : record.inventory)
                    target.inventory.emplace_back(item_id, count);
            }
            if constexpr (requires { record.weight; record.value; }) {
                target.weight = record.weight;
                target.value = record.value;
                target.has_item_stats = true;
            }
            if constexpr (requires { record.sound_open; record.sound_close; }) {
                target.sound_open = record.sound_open;
                target.sound_close = record.sound_close;
            }
        }
    };
    for (const auto& record : m_world.statics) {
        auto& target = inspections[lower_copy(record.editor_id)];
        target = {};
        if (!record.script_id.empty()) {
            target.kind = "static";
            target.script = record.script_id;
        }
    }
    record_inspections(m_world.weapons, "item");
    record_inspections(m_world.armors, "item");
    record_inspections(m_world.clothings, "item");
    record_inspections(m_world.books, "item");
    for (const auto& book : m_world.books)
        inspections[lower_copy(book.editor_id)].book_text = book.text;
    record_inspections(m_world.alchemies, "item");
    record_inspections(m_world.ingredients, "item");
    record_inspections(m_world.misc_items, "item");
    record_inspections(m_world.keys, "item");
    record_inspections(m_world.apparatuses, "item");
    record_inspections(m_world.repair_items, "item");
    record_inspections(m_world.lockpicks, "item");
    record_inspections(m_world.probes, "item");
    record_inspections(m_world.lights, "light");
    record_inspections(m_world.containers, "container");
    record_inspections(m_world.npcs, "actor");
    record_inspections(m_world.creatures, "creature");
    record_inspections(m_world.activators, "activator");
    record_inspections(m_world.doors, "door");
    for (const auto& raw : m_world.raw_records) {
        static const std::set<std::string> named_objects = {
            "DOOR", "LIGH", "WEAP", "ARMO", "CLOT", "BOOK", "ALCH", "INGR", "MISC",
            "KEYM", "APPA", "REPA", "LOCK", "PROB", "CONT", "NPC_", "CREA", "ACTI"
        };
        if (!named_objects.contains(raw.type)) continue;
        const auto entry = inspections.find(lower_copy(raw.get_string("NAME")));
        const auto label = raw.get_string("FNAM");
        if (entry != inspections.end() && !label.empty()) entry->second.name = label;
    }

    int reference_index = 0;
    for (const auto& resolved_reference : portable_cell.references) {
        const auto& ref = *resolved_reference.reference;
        ++reference_index;
        std::string progress_item = ref.object_id;
        if (!resolved_reference.model_path.empty())
            progress_item += " — " + resolved_reference.model_path;
        report_load_progress(this, "CELL " + (cell->editor_id.empty() ? id : cell->editor_id),
                             progress_item, reference_index,
                             static_cast<int>(portable_cell.references.size()));
        auto* mi = memnew(godot::MeshInstance3D);
        std::string n = sanitize_node_name(ref.object_id.empty() ? "ref" : ref.object_id);
        mi->set_name(std_to_gd(n));

        const auto& placement = resolved_reference.object_placement;
        godot::Vector3 origin = wraithguard::tes3_point_to_godot(placement.translation);
        center += origin;
        ++center_count;
        godot::Basis basis = wraithguard::tes3_rotation_to_godot(placement.rotation);
        const float actor_scale = resolved_reference.model_scale;
        const float world_scale = placement.scale * actor_scale;
        basis = basis.scaled(godot::Vector3(world_scale, world_scale, world_scale));
        godot::Transform3D xf(basis, origin);
        mi->set_transform(xf);

        const auto marker_purpose = resolved_reference.marker_purpose;
        const bool marker = resolved_reference.editor_marker;

        mi->set_meta("object_id", std_to_gd(ref.object_id));
        mi->set_meta("tes3_refr_index", static_cast<int64_t>(ref.refr_index));
        mi->set_meta("tes3_master_index", ref.master_index);
        mi->set_meta("tes3_ref_flags", static_cast<int64_t>(ref.flags));
        mi->set_meta("tes3_blocked", ref.blocked);
        mi->set_meta("tes3_nam9", static_cast<int64_t>(ref.nam9));
        mi->set_meta("tes3_owner", std_to_gd(ref.owner));
        mi->set_meta("tes3_owner_rank", ref.owner_rank);

        mi->set_meta("tes3_sound_id", std_to_gd(ref.sound_id));
        mi->set_meta("tes3_destination_cell", std_to_gd(ref.destination_cell));
        mi->set_meta("tes3_destination_position", wraithguard::tes3_point_to_godot(ref.destination_position));
        mi->set_meta("tes3_has_destination", ref.has_destination);
        godot::Dictionary reference_data;
        reference_data["refr_index"] = static_cast<int64_t>(ref.refr_index);
        reference_data["master_index"] = ref.master_index;
        reference_data["blocked"] = ref.blocked;
        reference_data["nam9"] = static_cast<int64_t>(ref.nam9);
        reference_data["enchantment_charge_float"] = ref.enchantment_charge_float;
        reference_data["soul_id"] = std_to_gd(ref.soul_id);
        reference_data["object_id"] = std_to_gd(ref.object_id);
        reference_data["is_editor_marker"] = marker;
        reference_data["marker_purpose"] = static_cast<int64_t>(marker_purpose);
        reference_data["position"] = origin;
        reference_data["rotation"] = xf.basis.get_euler();
        reference_data["scale"] = placement.scale;
        reference_data["flags"] = static_cast<int64_t>(ref.flags);
        reference_data["owner"] = std_to_gd(ref.owner);
        reference_data["owner_rank"] = ref.owner_rank;
        reference_data["uses_remaining"] = ref.uses_remaining;
        reference_data["has_uses_remaining"] = ref.has_uses_remaining;
        reference_data["lock_level_fl_tv"] = ref.lock_level_fl_tv;
        reference_data["has_lock_level_fl_tv"] = ref.has_lock_level_fl_tv;
        reference_data["global_variable"] = std_to_gd(ref.global_variable);
        reference_data["script_id"] = std_to_gd(ref.script_id);
        reference_data["sound_id"] = std_to_gd(ref.sound_id);
        godot::Array inventory;
        for (const auto& [item_id, count] : ref.inventory) {
            godot::Dictionary item;
            item["id"] = std_to_gd(item_id);
            item["count"] = count;
            inventory.push_back(item);
        }
        reference_data["inventory"] = inventory;
        reference_data["destination_cell"] = std_to_gd(ref.destination_cell);
        reference_data["destination_position"] = wraithguard::tes3_point_to_godot(ref.destination_position);
        reference_data["destination_rotation"] = wraithguard::tes3_rotation_to_godot(ref.destination_rotation).get_euler();
        reference_data["has_destination"] = ref.has_destination;
        reference_data["destination_grid_x"] = ref.destination_grid_x;
        reference_data["destination_grid_y"] = ref.destination_grid_y;
        reference_data["has_destination_grid"] = ref.has_destination_grid;
        reference_data["lock_id"] = std_to_gd(ref.lock_id);
        reference_data["lock_level"] = ref.lock_level;
        reference_data["trap_id"] = std_to_gd(ref.trap_id);
        reference_data["key_id"] = std_to_gd(ref.key_id);
        reference_data["health"] = ref.health;
        reference_data["enchantment_id"] = std_to_gd(ref.enchantment_id);
        reference_data["enchantment_charge"] = ref.enchantment_charge;
        reference_data["owner_faction"] = std_to_gd(ref.owner_faction);
        reference_data["owner_disposition"] = ref.owner_disposition;
        mi->set_meta("tes3_reference_data", reference_data);
        std::string modl = resolved_reference.model_path;
        if (marker) {
            switch (marker_purpose) {
                case keening::tes3::EditorMarkerPurpose::Door: modl = "meshes/marker_arrow.nif"; break;
                case keening::tes3::EditorMarkerPurpose::Sound: modl.clear(); break;
                case keening::tes3::EditorMarkerPurpose::North: modl = "meshes/marker_north.nif"; break;
                case keening::tes3::EditorMarkerPurpose::Prison: modl = "meshes/marker_prison.nif"; break;
                case keening::tes3::EditorMarkerPurpose::Divine: modl = "meshes/marker_divine.nif"; break;
                case keening::tes3::EditorMarkerPurpose::Temple: modl = "meshes/marker_temple.nif"; break;
                case keening::tes3::EditorMarkerPurpose::Travel: modl = "meshes/marker_travel.nif"; break;
                case keening::tes3::EditorMarkerPurpose::Generic:
                case keening::tes3::EditorMarkerPurpose::X:
                case keening::tes3::EditorMarkerPurpose::Coc: modl = "meshes/editormarker.nif"; break;
                case keening::tes3::EditorMarkerPurpose::None: break;
            }
        }
        const bool point_light_marker = wraithguard::normalize_asset_path(modl) == "meshes/marker_light.nif";
        if (point_light_marker) modl.clear();
        const std::string object_key = lower_copy(ref.object_id);
        auto inspection = inspections.find(object_key);
        if (inspection == inspections.end()) {
            const auto suffix = object_key.rfind('_');
            if (suffix != std::string::npos && suffix + 1 < object_key.size()
                && object_key.find_first_not_of("0123456789", suffix + 1) == std::string::npos)
                inspection = inspections.find(object_key.substr(0, suffix));
        }
        const Inspection* info = inspection == inspections.end() ? nullptr : &inspection->second;
        const bool sound_emitter_placeholder = info && info->kind == "activator"
            && wraithguard::normalize_asset_path(modl) == "meshes/editormarker.nif";
        const bool collision_marker = object_key.find("collision") != std::string::npos
            && wraithguard::normalize_asset_path(modl).find("editormarker_box_01.nif") != std::string::npos;
        if (sound_emitter_placeholder) {
            mi->set_meta("kagrenac_editor_placeholder", true);
            mi->set_visible(false);
            modl.clear();
        }
        if (collision_marker) {
            mi->set_meta("kagrenac_editor_placeholder", true);
            mi->set_visible(false);
        }
        const std::string effective_script = !ref.script_id.empty()
            ? ref.script_id : info ? info->script : std::string{};
        mi->set_meta("tes3_script_id", std_to_gd(effective_script));
        const bool actor = info && (info->kind == "actor" || info->kind == "creature");
        const bool small_map_excluded = actor || (info && info->kind == "item");
        if (small_map_excluded || marker) mi->set_layer_mask(1u << 19);
        if (actor) {
            mi->set_meta("kagrenac_actor_kind", std_to_gd(info->kind));
            mi->set_meta("kagrenac_actor_name", std_to_gd(info->name));
            mi->set_meta("kagrenac_model_scale", actor_scale);
        }
        if (marker) {
            mi->set_meta("kagrenac_marker", true);
            static constexpr const char* marker_names[] = {
                "none", "generic", "door", "x", "coc", "sound", "north",
                "prison", "divine", "temple", "travel"
            };
            mi->set_meta("kagrenac_marker_purpose",
                marker_names[static_cast<size_t>(marker_purpose)]);
            mi->set_cast_shadows_setting(godot::GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
            mi->set_visible(m_debug_mode);
            if (marker_purpose == keening::tes3::EditorMarkerPurpose::Sound) {
                auto* dot = make_debug_marker(n + "_SoundMarker", xf,
                    godot::Color(1.0f, 0.16f, 0.12f), "sound", m_debug_mode, {});
                dot->set_scale(dot->get_scale() * 0.5f);
                dot->set_layer_mask(1u << 19);
                root->add_child(dot);
            }
        }

        godot::Ref<godot::ArrayMesh> mesh;
        bool actor_body_loaded = false;
        if (!modl.empty()) {
            mi->set_meta("modl", std_to_gd(modl));
            ++with_modl;
            if (actor || (info && info->kind == "activator")) {
                auto alternate = wraithguard::normalize_asset_path(modl);
                const auto separator = alternate.find_last_of('/');
                alternate.insert(separator == std::string::npos ? 0 : separator + 1, 1, 'x');
                if (alternate.ends_with(".nif")) {
                    auto keyframes = alternate.substr(0, alternate.size() - 4) + ".kf";
                    if (open_asset_stream(keyframes)) mesh = load_mesh(alternate, ref.object_id);
                    if (mesh.is_valid() && mesh->get_surface_count() > 0)
                        mi->set_meta("kagrenac_resolved_model", std_to_gd(alternate));
                    else mesh.unref();
                }
            }
            if (!mesh.is_valid()) mesh = load_mesh(modl, ref.object_id);
        }
        if (actor && info->kind == "actor" && modl.empty()) {
            godot::PackedStringArray loaded_parts;
            for (const auto& body_part : resolved_reference.actor_body_parts) {
                auto part_mesh = load_mesh(body_part.model_path, ref.object_id + ":" + body_part.record_id);
                if (!part_mesh.is_valid() || part_mesh->get_surface_count() == 0) {
                    add_missing_asset("NPC body part " + body_part.record_id + " (" + body_part.model_path + ")");
                    continue;
                }
                auto* part_instance = memnew(godot::MeshInstance3D);
                part_instance->set_name(std_to_gd("BodyPart_" + sanitize_node_name(body_part.record_id)));
                part_instance->set_mesh(part_mesh);
                part_instance->set_meta("tes3_body_part_id", std_to_gd(body_part.record_id));
                part_instance->set_meta("modl", std_to_gd(body_part.model_path));
                part_instance->set_meta("nif_decoded", true);
                part_instance->set_meta("asset_streamed_in_memory", true);
                mi->add_child(part_instance);
                loaded_parts.push_back(std_to_gd(body_part.record_id));
                actor_body_loaded = true;
                ++streamed;
            }
            if (actor_body_loaded) {
                mi->set_meta("kagrenac_body_parts", loaded_parts);
                mi->set_meta("nif_decoded", true);
                mi->set_meta("asset_streamed_in_memory", true);
            }
        }
        if (mesh.is_valid()) {
            if (mesh->get_surface_count() > 0) mi->set_mesh(mesh);
            if (mesh->has_meta("kagrenac_collision"))
                mi->set_meta("kagrenac_collision", mesh->get_meta("kagrenac_collision"));
            mi->set_meta("nif_decoded", true);
            mi->set_meta("asset_streamed_in_memory", true);
            ++streamed;
            if (marker_purpose == keening::tes3::EditorMarkerPurpose::Sound) {
                godot::Ref<godot::StandardMaterial3D> sound_marker_material;
                sound_marker_material.instantiate();
                sound_marker_material->set_shading_mode(godot::BaseMaterial3D::SHADING_MODE_UNSHADED);
                sound_marker_material->set_albedo(godot::Color(1.0f, 0.12f, 0.1f));
                for (int surface = 0; surface < mesh->get_surface_count(); ++surface)
                    mi->set_surface_override_material(surface, sound_marker_material);
                mi->set_scale(mi->get_scale() * 0.08f);
            }
        } else if (!modl.empty()) {
            const auto failure = failed_meshes.find(wraithguard::normalize_asset_path(modl));
            const std::string diagnostic = modl + ": " + (failure == failed_meshes.end()
                ? "Model loader unavailable" : failure->second);
            mi->set_meta("nif_decode_error", std_to_gd(diagnostic));
            const bool sound_emitter_ref = resolved_reference.sound != nullptr;
            if (!sound_emitter_ref) {
                mi->set_meta("kagrenac_missing_mesh", true);
                add_missing_asset("Mesh " + ref.object_id + " (" + diagnostic + ")");
            }
            if (!marker && !sound_emitter_ref) {
                const std::string fallback_path(wraithguard::tes3::kMissingMeshFallbackPath);
                const auto fallback = load_mesh(fallback_path, ref.object_id);
                if (fallback.is_valid() && fallback->get_surface_count() > 0) {
                    mi->set_mesh(fallback);
                    mi->set_meta("kagrenac_fallback_mesh", std_to_gd(fallback_path));
                    mi->set_meta("kagrenac_marker", true);
                    mi->set_cast_shadows_setting(godot::GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
                    mi->set_visible(m_debug_mode);
                }
            }
        }
        if (modl.empty() && !actor_body_loaded && !marker && !point_light_marker && !sound_emitter_placeholder && !resolved_reference.light &&
            (!info || (info->kind != "activator" && info->kind != "door"))) {
            add_missing_asset("Mesh " + ref.object_id + (actor
                ? " (no standalone actor model)" : " (no matching model path)"));
            if (actor) mi->set_meta("kagrenac_missing_mesh", true);
        } else if (mesh.is_valid() && mesh->get_surface_count() == 0 && actor) {
            add_missing_asset("Mesh " + ref.object_id + " (actor NIF contains collision only: " + modl + ")");
        }
        mi->set_meta("tes3_inventory_count", static_cast<int64_t>(ref.inventory.size()));

        const bool teleports = resolved_reference.has_transition;
        const bool door = info && info->kind == "door";
        const bool activator = info && info->kind == "activator";
        const bool selectable = !marker && !sound_emitter_placeholder && (teleports || door || activator || !effective_script.empty()
            || (info && !info->kind.empty() && (mesh.is_valid() || actor_body_loaded || info->kind == "item")));
        const bool has_nif_collision = mi->has_meta("kagrenac_collision");
        const bool solid = !marker && !sound_emitter_placeholder
            && (teleports || door || collision_marker || has_nif_collision || (actor && actor_body_loaded));
        godot::CollisionObject3D* hit_target = nullptr;
        if (solid) {
            godot::PackedVector3Array faces;
            if (mi->has_meta("kagrenac_collision")) faces = mi->get_meta("kagrenac_collision");
            if (faces.is_empty() && mesh.is_valid() && has_nif_collision) faces = collision_faces_for(mesh);
            if (!faces.is_empty() || door || teleports || collision_marker || (actor && actor_body_loaded)) {
                auto* body = memnew(godot::StaticBody3D);
                // Layer 1 remains the physical world for the player. Layer 2 is
                // reserved for aim targets so scenery cannot steal the UI ray.
                body->set_collision_layer(3);
                body->set_collision_mask(0);
                body->set_name(std_to_gd(n + "_Collision"));
                body->set_transform(xf);
                auto* shape_node = memnew(godot::CollisionShape3D);
                shape_node->set_meta("kagrenac_debug_collision", true);
                shape_node->set_visible(m_debug_mode);
                if (actor && actor_body_loaded && faces.is_empty()) {
                    godot::Ref<godot::CapsuleShape3D> shape;
                    shape.instantiate();
                    shape->set_radius(0.32f);
                    shape->set_height(1.7f);
                    shape_node->set_position(godot::Vector3(0, 0.85f, 0));
                    shape_node->set_shape(shape);
                } else if (faces.is_empty() && collision_marker && mesh.is_valid()
                    && mesh->get_aabb().size.length_squared() > 0.0001f) {
                    godot::Ref<godot::BoxShape3D> shape;
                    shape.instantiate();
                    const auto bounds = mesh->get_aabb();
                    shape->set_size(bounds.size);
                    shape_node->set_position(bounds.position + bounds.size * 0.5f);
                    shape_node->set_shape(shape);
                } else if (faces.is_empty()) {
                    godot::Ref<godot::BoxShape3D> shape;
                    shape.instantiate();
                    shape->set_size(godot::Vector3(0.8f, 1.8f, 0.12f));
                    shape_node->set_position(godot::Vector3(0, 0.9f, 0));
                    shape_node->set_shape(shape);
                } else {
                    godot::Ref<godot::ConcavePolygonShape3D> shape;
                    shape.instantiate();
                    shape->set_faces(faces);
                    shape->set_backface_collision_enabled(true);
                    shape_node->set_shape(shape);
                }
                body->add_child(shape_node);
                hit_target = body;
                if (teleports) {
                    bool dest_interior = !ref.destination_cell.empty();
                    int dest_grid_x = ref.destination_grid_x;
                    int dest_grid_y = ref.destination_grid_y;
                    if (!ref.destination_cell.empty()) {
                        if (const auto* dest = find_cell(ref.destination_cell)) {
                            dest_interior = dest->is_interior;
                            if (!dest->is_interior) {
                                dest_grid_x = dest->grid_x;
                                dest_grid_y = dest->grid_y;
                            }
                        }
                    } else {
                        dest_interior = false;
                        if (!ref.has_destination_grid) {
                            const auto [grid_x, grid_y] = wraithguard::tes3::exterior_grid(ref.destination_position);
                            dest_grid_x = grid_x;
                            dest_grid_y = grid_y;
                        }
                    }
                    body->add_to_group("kagrenac_door");
                    body->set_meta("kagrenac_dest_cell", std_to_gd(ref.destination_cell));
                    body->set_meta("kagrenac_dest_pos", wraithguard::tes3_point_to_godot(ref.destination_position));
                    body->set_meta("kagrenac_dest_yaw",
                        wraithguard::tes3_rotation_to_godot(ref.destination_rotation).get_euler().y);
                    body->set_meta("kagrenac_dest_interior", dest_interior);
                    body->set_meta("kagrenac_dest_grid_x", dest_grid_x);
                    body->set_meta("kagrenac_dest_grid_y", dest_grid_y);
                    body->set_meta("kagrenac_source_cell", std_to_gd(cell->editor_id));
                    body->set_meta("kagrenac_door_object_id", std_to_gd(ref.object_id));
                }
                if (door) {
                    body->set_meta("kagrenac_door_mesh", godot::Variant(static_cast<godot::Object*>(mi)));
                    body->set_meta("kagrenac_closed_yaw", body->get_rotation().y);
                }
                root->add_child(body);
            }
        }

        if (selectable && !hit_target) {
            auto* area = memnew(godot::Area3D);
            area->set_name(std_to_gd(n + "_Target"));
            area->set_transform(xf);
            area->set_collision_layer(2);
            area->set_collision_mask(0);
            area->set_monitoring(false);
            auto* shape_node = memnew(godot::CollisionShape3D);
            shape_node->set_meta("kagrenac_debug_collision", true);
            shape_node->set_visible(m_debug_mode);
            godot::Ref<godot::BoxShape3D> shape;
            shape.instantiate();
            const auto bounds = mi->get_aabb();
            const auto size = bounds.size;
            const bool has_bounds = !size.is_zero_approx();
            if (has_bounds) {
                shape->set_size(godot::Vector3(std::max(0.12f, size.x), std::max(0.12f, size.y),
                                               std::max(0.12f, size.z)));
                shape_node->set_position(bounds.get_center());
            } else {
                shape->set_size(godot::Vector3(0.6f, 0.6f, 0.6f));
                shape_node->set_position(godot::Vector3(0.0f, 0.3f, 0.0f));
            }
            shape_node->set_shape(shape);
            area->add_child(shape_node);
            root->add_child(area);
            hit_target = area;
        }
        if (selectable && hit_target) {
            godot::Dictionary target;
            std::string label = info ? info->name : std::string{};
            if (label.empty() && (door || teleports)) label = ref.destination_cell.empty()
                ? "Door" : ref.destination_cell;
            target["name"] = std_to_gd(label);
            if (label.empty() && (!effective_script.empty() || (info && info->kind == "item")))
                target["name"] = std_to_gd(ref.object_id);
            target["kind"] = door || teleports ? "door" : info ? info->kind.c_str() : "";
            target["id"] = std_to_gd(ref.object_id);
            target["script"] = std_to_gd(effective_script);
            target["icon_path"] = info ? std_to_gd(info->icon_path) : godot::String();
            if (info && !info->book_text.empty()) target["book_text"] = std_to_gd(info->book_text);
            const std::string owner = !ref.owner.empty() ? ref.owner : ref.owner_faction;
            target["owner"] = std_to_gd(owner);
            target["owned_by_other"] = !owner.empty() && lower_copy(owner) != "player";
            if (info && info->has_item_stats) {
                target["weight"] = info->weight;
                target["value"] = info->value;
            }
            if (info) {
                target["sound_open"] = std_to_gd(info->sound_open);
                target["sound_close"] = std_to_gd(info->sound_close);
            }
            const auto& content_inventory = !ref.inventory.empty() ? ref.inventory
                : info ? info->inventory : ref.inventory;
            godot::Array target_inventory;
            for (const auto& [item_id, count] : content_inventory) {
                godot::Dictionary item;
                item["id"] = std_to_gd(item_id);
                item["count"] = count;
                if (const auto item_info = inspections.find(lower_copy(item_id)); item_info != inspections.end()) {
                    item["name"] = std_to_gd(item_info->second.name.empty() ? item_id : item_info->second.name);
                    item["icon_path"] = std_to_gd(item_info->second.icon_path);
                    if (item_info->second.has_item_stats) {
                        item["weight"] = item_info->second.weight;
                        item["value"] = item_info->second.value;
                    }
                }
                target_inventory.push_back(item);
            }
            target["inventory"] = target_inventory;
            const bool inventory_bearing = info && info->kind == "container";
            target["has_inventory"] = !target_inventory.is_empty() || inventory_bearing;
            target["locked"] = ref.lock_level > 0;
            target["lock_level"] = ref.lock_level;
            target["source_plugin"] = std_to_gd(ref.source_plugin);
            target["script_origin"] = ref.script_id.empty() ? "Base object" : "Reference";
            target["lock_id"] = std_to_gd(ref.source_plugin + ":" + std::to_string(ref.refr_index)
                + ":" + (cell->is_interior ? cell->editor_id : cell->grid_key()));
            hit_target->set_meta("kagrenac_inspection", target);
        }

        const auto* light_record = resolved_reference.light;
        if (light_record && light_record->radius > 0.0f) {
            constexpr uint32_t animated_light_flags = 0x08u | 0x40u | 0x80u | 0x100u;
            auto* node = memnew(godot::OmniLight3D);
            node->set_name(std_to_gd(n + "_Light"));
            node->set_transform(xf);
            node->set_param(godot::Light3D::PARAM_RANGE,
                wraithguard::to_godot(light_record->radius));
            node->set_color(godot::Color(light_record->color.r, light_record->color.g,
                                          light_record->color.b, 1.0f));
            node->set_param(godot::Light3D::PARAM_ENERGY, 1.0f);
            node->set_shadow(false);
            node->set_negative((light_record->flags & 0x04u) != 0);
            node->set_visible((light_record->flags & 0x20u) == 0);
            node->set_meta("tes3_light_id", std_to_gd(light_record->editor_id));
            node->set_meta("tes3_light_time", light_record->time);
            node->set_meta("tes3_light_flags", static_cast<int64_t>(light_record->flags));
            node->set_meta("tes3_light_fire", (light_record->flags & 0x10u) != 0);
            node->set_meta("tes3_light_base_energy", 1.0f);
            node->set_meta("tes3_light_flicker", (light_record->flags & (0x08u | 0x40u)) != 0);
            node->set_meta("tes3_light_negative", (light_record->flags & 0x04u) != 0);
            node->set_meta("tes3_light_off_by_default", (light_record->flags & 0x20u) != 0);
            if ((light_record->flags & animated_light_flags) != 0)
                node->add_to_group("kagrenac_animated_light");
            root->add_child(node);
            root->add_child(make_debug_marker(n + "_LightMarker", xf,
                godot::Color(1.0, 0.85, 0.2), "light", m_debug_mode, {}));
        }

        const auto* sound_record = resolved_reference.sound;
        if (sound_record) {
            if (!marker) {
                auto* sound_marker = make_debug_marker(n + "_SoundMarker", xf,
                    godot::Color(1.0f, 0.16f, 0.12f), "sound", m_debug_mode,
                    {});
                sound_marker->set_scale(sound_marker->get_scale() * 0.5f);
                sound_marker->set_layer_mask(1u << 19);
                root->add_child(sound_marker);
            }
            const std::string& sound_id = sound_record->editor_id;
            auto stream = open_asset_stream(sound_record->sound_path);
            if (stream && stream->good()) {
                const auto bytes = stream->read_all();
                const bool loop_sound = resolved_reference.light != nullptr && ref.sound_id.empty();
                godot::Ref<godot::AudioStream> audio = decode_audio_stream(bytes, sound_record->sound_path, loop_sound);
                if (audio.is_valid()) {
                    auto* emitter = memnew(godot::AudioStreamPlayer3D);
                    emitter->set_name(std_to_gd(n + "_SoundEmitter"));
                    emitter->set_stream(audio);
                    emitter->set_transform(xf);
                    if (sound_record->max_distance > 0)
                        emitter->set_max_distance(wraithguard::to_godot(static_cast<float>(sound_record->max_distance)));
                    if (sound_record->min_distance > 0)
                        emitter->set_unit_size(std::max(0.1f, wraithguard::to_godot(static_cast<float>(sound_record->min_distance))));
                    if (sound_record->volume < 1.0f)
                        emitter->set_volume_db(20.0f * std::log10(std::max(sound_record->volume, 0.0001f)));
                    emitter->set_meta("tes3_sound_id", std_to_gd(sound_id));
                    emitter->set_meta("tes3_sound_path", std_to_gd(sound_record->sound_path));
                    emitter->set_meta("tes3_sound_loop", loop_sound);
                    root->add_child(emitter);
                    if (loop_sound) pending_emitters.push_back(emitter);
                } else {
                    add_missing_asset("Unsupported audio " + sound_record->sound_path +
                                      " (sound " + sound_id + ", object " + ref.object_id + ")");
                }
            } else {
                add_missing_asset("Audio " + sound_record->sound_path +
                                  " (sound " + sound_id + ", object " + ref.object_id + ")");
            }
        } else if (!ref.sound_id.empty() || (light_record && !light_record->sound_id.empty())) {
            const std::string& unresolved_sound = !ref.sound_id.empty()
                ? ref.sound_id : light_record->sound_id;
            add_missing_asset("Sound record " + unresolved_sound + " (object " + ref.object_id + ")");
        }

        root->add_child(mi);
        ++placed;
    }

    if (center_count > 0) center /= static_cast<float>(center_count);
    root->set_meta("kagrenac_center", center);
    root->set_meta("kagrenac_reference_count", placed);
    root->set_meta("kagrenac_missing_assets", missing_assets);
    for (const auto& diagnostic : missing_asset_diagnostics)
        godot::UtilityFunctions::push_warning("GodowindRuntime: cell '", cell_id,
            "' has an unresolved asset: ", std_to_gd(diagnostic));
    if (!parent) parent = this;
    parent->add_child(root);
    for (auto* emitter : pending_emitters) {
        if (emitter && emitter->is_inside_tree()) emitter->play();
    }
    m_loaded_roots.push_back(root);
    godot::UtilityFunctions::print(
        "GodowindRuntime: cell '", cell_id, "' refs=", placed,
        " modl=", with_modl, " bsa_hit=", streamed,
        " missing_meshes=", missing_assets.size());
    return root;
}

godot::Node3D* GodowindRuntime::load_terrain(int grid_x, int grid_y, godot::Node3D* parent) {
    if (!m_world_loaded) { m_last_error = "No plugin loaded"; return nullptr; }
    if (m_game_id == "tes4" || m_game_id == "fo3" || m_game_id == "fnv")
        return load_tes4_terrain(grid_x, grid_y, parent);
    const auto* land = find_land(grid_x, grid_y);
    if (!land) {
        const std::string cell_id = std::to_string(grid_x) + "_" + std::to_string(grid_y);
        if (find_cell(cell_id)) {
            auto* root = memnew(godot::Node3D);
            root->set_name(std_to_gd("Terrain_" + cell_id));
            root->set_meta("kagrenac_grid_x", grid_x);
            root->set_meta("kagrenac_grid_y", grid_y);
            if (const auto* cell = find_cell(cell_id)) attach_cell_metadata(root, *cell, m_world);
            if (!parent) parent = this;
            if (godot::Node3D* cell_root = load_cell_into(std_to_gd(cell_id), root)) {
                if (!m_loaded_roots.empty() && m_loaded_roots.back() == cell_root)
                    m_loaded_roots.pop_back();
                parent->add_child(root);
                m_terrain_roots.push_back(root);
                return root;
            }
            root->queue_free();
        }
        m_last_error = "LAND/CELL not found: " + cell_id;
        return nullptr;
    }

    std::vector<float> heights = land->heightmap;
    if (heights.empty() && !land->heights.empty()) {
        if (!sunder::terrain::TerrainProcessor::decompress_vhgt(land->heights, land->height_offset, heights, 8.0f)) {
            m_last_error = "Failed to decode VHGT for LAND " + land->grid_key(); return nullptr;
        }
    }
    // LAND records without VHGT are valid in practice (notably ocean-floor
    // and partially authored cells). Keep the cell renderable instead of
    // dropping it; the canonical Morrowind terrain fallback is a flat floor.
    if (heights.empty() && !land->has_heights) heights.assign(65u * 65u, -512.0f);
    if (heights.size() != 65u * 65u) { m_last_error = "LAND has invalid 65x65 heightmap: " + land->grid_key(); return nullptr; }

    auto* root = memnew(godot::Node3D);
    root->set_name(std_to_gd("Terrain_" + land->grid_key()));
    root->set_meta("kagrenac_grid_x", grid_x);
    root->set_meta("kagrenac_grid_y", grid_y);
    if (const auto* cell = find_cell(std::to_string(grid_x) + "_" + std::to_string(grid_y));
        cell) {
        attach_cell_metadata(root, *cell, m_world);
    }
    const auto* exterior_cell = find_cell(std::to_string(grid_x) + "_" + std::to_string(grid_y));
    const bool terrain_below_water = exterior_cell &&
        (exterior_cell->has_water || exterior_cell->has_water_height) &&
        std::any_of(heights.begin(), heights.end(), [&](float height) {
            return height < exterior_cell->water_height;
        });
    if (terrain_below_water) {
        godot::Ref<godot::PlaneMesh> water_mesh;
        water_mesh.instantiate();
        water_mesh->set_size(godot::Vector2(wraithguard::godot_cell_size, wraithguard::godot_cell_size));
        godot::Ref<godot::StandardMaterial3D> water_material;
        water_material.instantiate();
        water_material->set_albedo(godot::Color(0.12, 0.28, 0.34, 0.72));
        water_material->set_transparency(godot::BaseMaterial3D::TRANSPARENCY_ALPHA);
        water_material->set_roughness(0.22f);
        water_mesh->set_material(water_material);
        auto* water = memnew(godot::MeshInstance3D);
        water->set_name("CELL_Water");
        water->set_mesh(water_mesh);
        water->set_position(godot::Vector3(
            (grid_x + 0.5f) * wraithguard::godot_cell_size,
            wraithguard::to_godot(exterior_cell->water_height),
            -(grid_y + 0.5f) * wraithguard::godot_cell_size));
        water->set_meta("tes3_water_height", exterior_cell->water_height);
        root->add_child(water);
    }

    const bool have_vnml = land->has_normals && land->normals.size() >= 65u * 65u * 3u;
    const bool have_color = land->has_colors && land->colors.size() >= 65u * 65u * 3u;
    godot::PackedVector3Array vertices;
    godot::PackedVector3Array normals;
    godot::PackedVector2Array uvs;
    godot::PackedColorArray colors;
    vertices.resize(65 * 65);
    normals.resize(65 * 65);
    uvs.resize(65 * 65);
    if (have_color) colors.resize(65 * 65);
    for (int z = 0; z < 65; ++z) for (int x = 0; x < 65; ++x) {
        const int i = z * 65 + x;
        // Morrowind is Z-up and Y-north. Godot is Y-up, and north becomes -Z,
        // which reverses triangle winding unless the indices are flipped below.
        const float wx = (grid_x * wraithguard::tes3_cell_size + x * wraithguard::tes3_land_step) * wraithguard::tes3_to_godot;
        const float wz = -(grid_y * wraithguard::tes3_cell_size + z * wraithguard::tes3_land_step) * wraithguard::tes3_to_godot;
        vertices.set(i, godot::Vector3(wx, heights[static_cast<size_t>(i)] * wraithguard::tes3_to_godot, wz));
        // One LTEX square covers a 4x4 quad. Integer edges repeat as the next tile's 0.
        uvs.set(i, godot::Vector2(static_cast<float>(x) / 4.0f, static_cast<float>(z) / 4.0f));
        godot::Vector3 normal(0.0f, 1.0f, 0.0f);
        if (have_vnml) {
            const size_t n = static_cast<size_t>(i) * 3u;
            const float nx = static_cast<float>(land->normals[n]) / 127.0f;
            const float ny = static_cast<float>(land->normals[n + 1]) / 127.0f;
            const float nz = static_cast<float>(land->normals[n + 2]) / 127.0f;
            // VNML is Morrowind X east, Y north, Z up. North is -Z here, and the
            // triangle winding below faces +Y, so the up component stays positive.
            normal = godot::Vector3(nx, nz, -ny);
            if (normal.length_squared() < 0.0001f) normal = godot::Vector3(0.0f, 1.0f, 0.0f);
            else normal = normal.normalized();
        }
        normals.set(i, normal);
        if (have_color) {
            const size_t c = static_cast<size_t>(i) * 3u;
            colors.set(i, godot::Color(
                static_cast<float>(land->colors[c]) / 255.0f,
                static_cast<float>(land->colors[c + 1]) / 255.0f,
                static_cast<float>(land->colors[c + 2]) / 255.0f));
        }
    }
    if (!have_vnml) {
        for (int z = 0; z < 65; ++z) for (int x = 0; x < 65; ++x) {
            const int i = z * 65 + x;
            const int xl = std::max(0, x - 1);
            const int xr = std::min(64, x + 1);
            const int zd = std::max(0, z - 1);
            const int zu = std::min(64, z + 1);
            const float dyx = (heights[static_cast<size_t>(z * 65 + xr)] - heights[static_cast<size_t>(z * 65 + xl)]) * 0.5f;
            const float dyz = (heights[static_cast<size_t>(zu * 65 + x)] - heights[static_cast<size_t>(zd * 65 + x)]) * 0.5f;
            godot::Vector3 normal(-dyx, wraithguard::tes3_land_step, dyz);
            if (normal.length_squared() < 0.0001f) normal = godot::Vector3(0.0f, 1.0f, 0.0f);
            else normal = normal.normalized();
            normals.set(i, normal);
        }
    }
    // A vertex is a corner of up to four quads. Each quad has one LTEX, so the
    // vertex weight is how many of those quads use that texture. The shader
    // interpolates those weights, which is the blend across a texture edge.
    auto tex_at = [&](int quad_x, int quad_z) -> int {
        int cell_x = grid_x;
        int cell_z = grid_y;
        if (quad_x < 0) { quad_x += 64; --cell_x; }
        else if (quad_x >= 64) { quad_x -= 64; ++cell_x; }
        if (quad_z < 0) { quad_z += 64; --cell_z; }
        else if (quad_z >= 64) { quad_z -= 64; ++cell_z; }
        const keening::tes3::LandRecord* sample = (cell_x == grid_x && cell_z == grid_y)
            ? land : find_land(cell_x, cell_z);
        if (!sample) return -1;
        if (sample->texture_indices.size() != 16u * 16u) return 0;
        const int tx = quad_x / 4;
        const int ty = quad_z / 4;
        const size_t ti = ((ty / 4) * 4 + tx / 4) * 16 + (ty % 4) * 4 + tx % 4;
        return static_cast<int>(sample->texture_indices[ti]);
    };
    struct BlendSlot { int tex = -1; float weight = 0.0f; };
    std::vector<std::array<BlendSlot, 4>> blends(static_cast<size_t>(65 * 65));
    std::map<int, int> layer_of;
    auto note_layer = [&](int tex) {
        if (tex < 0) return;
        if (!layer_of.count(tex)) layer_of.emplace(tex, static_cast<int>(layer_of.size()));
    };
    for (int z = 0; z < 65; ++z) for (int x = 0; x < 65; ++x) {
        std::map<int, int> counts;
        auto add_quad = [&](int quad_x, int quad_z) {
            const int tex = tex_at(quad_x, quad_z);
            if (tex >= 0) ++counts[tex];
        };
        add_quad(x - 1, z - 1);
        add_quad(x, z - 1);
        add_quad(x - 1, z);
        add_quad(x, z);
        int total = 0;
        for (const auto& entry : counts) total += entry.second;
        auto& slots = blends[static_cast<size_t>(z * 65 + x)];
        int used = 0;
        if (total > 0) {
            for (const auto& entry : counts) {
                if (used >= 4) break;
                slots[static_cast<size_t>(used)].tex = entry.first;
                slots[static_cast<size_t>(used)].weight = static_cast<float>(entry.second) / static_cast<float>(total);
                note_layer(entry.first);
                ++used;
            }
        }
    }

    auto image_for = [&](int tex) -> godot::Ref<godot::Image> {
        std::string path;
        if (tex == 0) path = "textures/_land_default.dds";
        else if (tex > 0 && static_cast<size_t>(tex - 1) < m_world.ltex.size())
            path = m_world.ltex[static_cast<size_t>(tex - 1)].texture_path;
        if (path.empty()) return {};
        const std::string key = lower_copy(path);
        if (const auto it = m_land_texture_cache.find(key); it != m_land_texture_cache.end())
            return it->second;
        godot::Ref<godot::Image> image;
        auto bytes = take_prefetched_asset_bytes(path);
        if (bytes.empty()) {
            if (auto stream = open_asset_stream(path); stream && stream->good())
                bytes = stream->read_all();
        }
        if (!bytes.empty()) image = image_texture_from_bytes(bytes, path);
        if (image.is_valid()) m_land_texture_cache.emplace(key, image);
        return image;
    };

    constexpr int k_layer_size = 256;
    godot::TypedArray<godot::Image> layers;
    int missed = 0;
    godot::PackedStringArray terrain_diagnostics;
    std::vector<int> tex_by_layer(layer_of.size(), -1);
    for (const auto& entry : layer_of) tex_by_layer[static_cast<size_t>(entry.second)] = entry.first;
    for (int tex : tex_by_layer) {
        godot::Ref<godot::Image> image = image_for(tex);
        godot::Ref<godot::Image> layer;
        if (image.is_valid()) layer = image->duplicate();
        if (!layer.is_valid() || layer->is_empty()) {
            layer = godot::Image::create(k_layer_size, k_layer_size, false, godot::Image::FORMAT_RGBA8);
            layer->fill(godot::Color(0.42f, 0.38f, 0.30f));
            if (tex > 0) {
                ++missed;
                std::string diagnostic;
                if (static_cast<size_t>(tex - 1) < m_world.ltex.size()) {
                    const auto& ltex = m_world.ltex[static_cast<size_t>(tex - 1)];
                    diagnostic = "Terrain texture " + ltex.texture_path +
                        " (LTEX " + ltex.editor_id + ", cell " + std::to_string(grid_x) +
                        "_" + std::to_string(grid_y) + ")";
                } else {
                    diagnostic = "Unresolved plugin-local LTEX (cell " +
                        std::to_string(grid_x) + "_" + std::to_string(grid_y) + ")";
                }
                terrain_diagnostics.push_back(std_to_gd(diagnostic));
                godot::UtilityFunctions::push_warning("GodowindRuntime: missing ",
                                                      std_to_gd(diagnostic));
            }
        } else {
            if (layer->get_format() != godot::Image::FORMAT_RGBA8)
                layer->convert(godot::Image::FORMAT_RGBA8);
            if (layer->get_width() != k_layer_size || layer->get_height() != k_layer_size)
                layer->resize(k_layer_size, k_layer_size, godot::Image::INTERPOLATE_LANCZOS);
        }
        layer->generate_mipmaps();
        layers.push_back(layer);
    }
    if (layers.is_empty()) {
        godot::Ref<godot::Image> layer = godot::Image::create(k_layer_size, k_layer_size, false, godot::Image::FORMAT_RGBA8);
        layer->fill(godot::Color(0.42f, 0.38f, 0.30f));
        layer->generate_mipmaps();
        layers.push_back(layer);
    }
    godot::Ref<godot::Texture2DArray> array_tex;
    array_tex.instantiate();
    const godot::Error array_ok = array_tex->create_from_images(layers);

    if (!have_color) {
        colors.resize(65 * 65);
        colors.fill(godot::Color(1, 1, 1));
    }
    // Each quad gets its own four vertices. The four corners share one layer
    // assignment, so the texture index is not blended into a different layer.
    // UVs are local to that quad's 4x4 texture square.
    constexpr int k_quads = 64 * 64;
    godot::PackedVector3Array quad_vertices;
    godot::PackedVector3Array quad_normals;
    godot::PackedVector2Array quad_uvs;
    godot::PackedColorArray quad_colors;
    godot::PackedFloat32Array weights;
    godot::PackedFloat32Array layer_ids;
    godot::PackedInt32Array indices;
    quad_vertices.resize(k_quads * 4);
    quad_normals.resize(k_quads * 4);
    quad_uvs.resize(k_quads * 4);
    quad_colors.resize(k_quads * 4);
    weights.resize(k_quads * 16);
    layer_ids.resize(k_quads * 16);
    indices.resize(k_quads * 6);
    int vert = 0;
    int index_at = 0;
    for (int z = 0; z < 64; ++z) for (int x = 0; x < 64; ++x) {
        const int corners[4] = {
            z * 65 + x,
            z * 65 + x + 1,
            (z + 1) * 65 + x,
            (z + 1) * 65 + x + 1
        };
        struct TexWeight {
            int tex = -1;
            float rank = 0.0f;
            float corner[4] = {};
        };
        std::vector<TexWeight> used;
        for (int c = 0; c < 4; ++c) {
            for (const auto& slot : blends[static_cast<size_t>(corners[c])]) {
                if (slot.tex < 0 || slot.weight <= 0.0f) continue;
                auto it = std::find_if(used.begin(), used.end(), [&](const TexWeight& item) {
                    return item.tex == slot.tex;
                });
                if (it == used.end()) {
                    TexWeight item;
                    item.tex = slot.tex;
                    item.rank = slot.weight;
                    item.corner[c] = slot.weight;
                    used.push_back(item);
                } else {
                    it->rank += slot.weight;
                    it->corner[c] = slot.weight;
                }
            }
        }
        std::sort(used.begin(), used.end(), [](const TexWeight& a, const TexWeight& b) {
            return a.rank > b.rank;
        });
        if (used.size() > 4) used.resize(4);
        const int origin_x = (x / 4) * 4;
        const int origin_z = (z / 4) * 4;
        const int base = vert;
        for (int c = 0; c < 4; ++c) {
            const int src = corners[c];
            const int cx = x + ((c == 1 || c == 3) ? 1 : 0);
            const int cz = z + (c >= 2 ? 1 : 0);
            quad_vertices.set(vert, vertices[src]);
            quad_normals.set(vert, normals[src]);
            quad_colors.set(vert, colors[src]);
            quad_uvs.set(vert, godot::Vector2(
                static_cast<float>(cx - origin_x) / 4.0f,
                static_cast<float>(cz - origin_z) / 4.0f));
            float kept = 0.0f;
            for (const auto& item : used) kept += item.corner[c];
            const float scale = kept > 0.0001f ? 1.0f / kept : 0.0f;
            for (int s = 0; s < 4; ++s) {
                const float weight = (scale > 0.0f && s < static_cast<int>(used.size()))
                    ? used[static_cast<size_t>(s)].corner[c] * scale
                    : (s == 0 && scale == 0.0f ? 1.0f : 0.0f);
                weights.set(vert * 4 + s, weight);
                float layer = 0.0f;
                if (s < static_cast<int>(used.size())) {
                    const auto it = layer_of.find(used[static_cast<size_t>(s)].tex);
                    if (it != layer_of.end()) layer = static_cast<float>(it->second);
                }
                layer_ids.set(vert * 4 + s, layer);
            }
            ++vert;
        }
        indices.set(index_at++, base);
        indices.set(index_at++, base + 2);
        indices.set(index_at++, base + 1);
        indices.set(index_at++, base + 1);
        indices.set(index_at++, base + 2);
        indices.set(index_at++, base + 3);
    }

    godot::Ref<godot::ArrayMesh> mesh; mesh.instantiate();
    godot::Array arrays;
    arrays.resize(godot::Mesh::ARRAY_MAX);
    arrays[godot::Mesh::ARRAY_VERTEX] = quad_vertices;
    arrays[godot::Mesh::ARRAY_NORMAL] = quad_normals;
    arrays[godot::Mesh::ARRAY_TEX_UV] = quad_uvs;
    arrays[godot::Mesh::ARRAY_COLOR] = quad_colors;
    arrays[godot::Mesh::ARRAY_CUSTOM0] = weights;
    arrays[godot::Mesh::ARRAY_CUSTOM1] = layer_ids;
    arrays[godot::Mesh::ARRAY_INDEX] = indices;
    const uint64_t custom_flags =
        (static_cast<uint64_t>(godot::Mesh::ARRAY_CUSTOM_RGBA_FLOAT) << godot::Mesh::ARRAY_FORMAT_CUSTOM0_SHIFT) |
        (static_cast<uint64_t>(godot::Mesh::ARRAY_CUSTOM_RGBA_FLOAT) << godot::Mesh::ARRAY_FORMAT_CUSTOM1_SHIFT);
    mesh->add_surface_from_arrays(
        godot::Mesh::PRIMITIVE_TRIANGLES, arrays, {}, {},
        static_cast<godot::BitField<godot::Mesh::ArrayFormat>>(custom_flags));

    godot::Ref<godot::ShaderMaterial> material;
    material.instantiate();
    material->set_shader(land_blend_shader(m_land_shader));
    if (array_ok == godot::OK) material->set_shader_parameter("land_textures", array_tex);
    if (mesh->get_surface_count() > 0) mesh->surface_set_material(0, material);
    else m_last_error = "Godot rejected the terrain mesh arrays";
    godot::UtilityFunctions::print(
        "GodowindRuntime: terrain ", std_to_gd(land->grid_key()),
        " layers=", static_cast<int64_t>(layers.size()),
        " missed=", missed);

    auto* mi = memnew(godot::MeshInstance3D);
    mi->set_name("LAND"); mi->set_mesh(mesh);
    root->add_child(mi);
    root->set_meta("kagrenac_missing_assets", terrain_diagnostics);

    auto* body = memnew(godot::StaticBody3D);
    body->set_name("TerrainCollision");
    auto* shape_node = memnew(godot::CollisionShape3D);
    shape_node->set_meta("kagrenac_debug_collision", true);
    shape_node->set_visible(m_debug_mode);
    godot::Ref<godot::ConcavePolygonShape3D> shape; shape.instantiate();
    shape->set_faces(mesh->get_faces());
    shape_node->set_shape(shape); body->add_child(shape_node); root->add_child(body);

    if (!parent) parent = this;
    parent->add_child(root);
    const std::string cell_id = std::to_string(grid_x) + "_" + std::to_string(grid_y);
    if (find_cell(cell_id)) {
        if (godot::Node3D* cell_root = load_cell_into(std_to_gd(cell_id), root)) {
            if (!m_loaded_roots.empty() && m_loaded_roots.back() == cell_root)
                m_loaded_roots.pop_back();
        }
    }
    m_terrain_roots.push_back(root);
    return root;
}

godot::Node3D* GodowindRuntime::load_tes4_terrain(int grid_x, int grid_y, godot::Node3D* parent) {
    const std::string key = std::to_string(grid_x) + "_" + std::to_string(grid_y);
    const auto found = m_tes4_world.lands_by_grid.find(key);
    if (found == m_tes4_world.lands_by_grid.end() || found->second == nullptr) {
        m_last_error = "TES4 LAND not found: " + key;
        return nullptr;
    }
    const auto& land = *found->second;
    constexpr int kSide = keening::tes4::LAND_SIZE;
    constexpr int kCount = kSide * kSide;
    constexpr float kUnitScale = 1.0f / 70.0f; // matches TES4 placed-reference conversion
    constexpr float kCellUnits = 4096.0f;
    if (land.heightmap.size() != static_cast<size_t>(kCount)) {
        m_last_error = "TES4 LAND has invalid 33x33 heightmap: " + key;
        return nullptr;
    }

    godot::PackedVector3Array vertices;
    godot::PackedVector3Array normals;
    godot::PackedColorArray colors;
    godot::PackedInt32Array indices;
    vertices.resize(kCount);
    normals.resize(kCount);
    if (land.has_colors && land.colors.size() >= static_cast<size_t>(kCount * 3)) colors.resize(kCount);
    indices.resize((kSide - 1) * (kSide - 1) * 6);
    const float step = kCellUnits * kUnitScale / static_cast<float>(kSide - 1);
    for (int z = 0; z < kSide; ++z) {
        for (int x = 0; x < kSide; ++x) {
            const int i = z * kSide + x;
            vertices.set(i, godot::Vector3(x * step,
                land.heightmap[static_cast<size_t>(i)] * kUnitScale, -z * step));
            if (land.has_normals && land.normals.size() >= static_cast<size_t>(kCount * 3)) {
                const size_t n = static_cast<size_t>(i) * 3u;
                godot::Vector3 normal(
                    static_cast<float>(static_cast<int8_t>(land.normals[n])) / 127.0f,
                    static_cast<float>(static_cast<int8_t>(land.normals[n + 2])) / 127.0f,
                    -static_cast<float>(static_cast<int8_t>(land.normals[n + 1])) / 127.0f);
                normals.set(i, normal.length_squared() > 0.0001f ? normal.normalized() : godot::Vector3(0, 1, 0));
            } else {
                const int left = std::max(0, x - 1), right = std::min(kSide - 1, x + 1);
                const int near_z = std::max(0, z - 1), far_z = std::min(kSide - 1, z + 1);
                const float dx = (land.heightmap[static_cast<size_t>(z * kSide + right)]
                    - land.heightmap[static_cast<size_t>(z * kSide + left)])
                    / static_cast<float>(right - left);
                const float dz = (land.heightmap[static_cast<size_t>(far_z * kSide + x)]
                    - land.heightmap[static_cast<size_t>(near_z * kSide + x)])
                    / static_cast<float>(far_z - near_z);
                const godot::Vector3 normal(-dx * kUnitScale, step, dz * kUnitScale);
                normals.set(i, normal.normalized());
            }
            if (!colors.is_empty()) {
                const size_t c = static_cast<size_t>(i) * 3u;
                colors.set(i, godot::Color(land.colors[c] / 255.0f,
                    land.colors[c + 1] / 255.0f, land.colors[c + 2] / 255.0f));
            }
        }
    }
    int cursor = 0;
    for (int z = 0; z < kSide - 1; ++z) for (int x = 0; x < kSide - 1; ++x) {
        const int a = z * kSide + x, b = a + 1, c = a + kSide, d = c + 1;
        indices.set(cursor++, a); indices.set(cursor++, b); indices.set(cursor++, c);
        indices.set(cursor++, b); indices.set(cursor++, d); indices.set(cursor++, c);
    }
    godot::Array arrays;
    arrays.resize(godot::Mesh::ARRAY_MAX);
    arrays[godot::Mesh::ARRAY_VERTEX] = vertices;
    arrays[godot::Mesh::ARRAY_NORMAL] = normals;
    arrays[godot::Mesh::ARRAY_INDEX] = indices;
    if (!colors.is_empty()) arrays[godot::Mesh::ARRAY_COLOR] = colors;
    godot::Ref<godot::ArrayMesh> mesh;
    mesh.instantiate();
    mesh->add_surface_from_arrays(godot::Mesh::PRIMITIVE_TRIANGLES, arrays);
    if (!colors.is_empty()) {
        godot::Ref<godot::Shader> terrain_shader;
        terrain_shader.instantiate();
        terrain_shader->set_code("shader_type spatial;\nvoid fragment() { ALBEDO = COLOR.rgb; }\n");
        godot::Ref<godot::ShaderMaterial> terrain_material;
        terrain_material.instantiate();
        terrain_material->set_shader(terrain_shader);
        mesh->surface_set_material(0, terrain_material);
    }

    auto* root = memnew(godot::Node3D);
    root->set_name(std_to_gd("TES4_Terrain_" + key));
    root->set_position(godot::Vector3(grid_x * kCellUnits * kUnitScale, 0.0f,
                                      -grid_y * kCellUnits * kUnitScale));
    root->set_meta("kagrenac_grid_x", grid_x);
    root->set_meta("kagrenac_grid_y", grid_y);
    root->set_meta("tes4_worldspace_id", static_cast<int64_t>(land.worldspace_id));
    auto* instance = memnew(godot::MeshInstance3D);
    instance->set_name("Landscape");
    instance->set_mesh(mesh);
    root->add_child(instance);
    auto* body = memnew(godot::StaticBody3D);
    body->set_name("TerrainCollision");
    auto* shape = memnew(godot::CollisionShape3D);
    shape->set_shape(mesh->create_trimesh_shape());
    body->add_child(shape);
    root->add_child(body);
    const auto cell_it = m_tes4_world.cells_by_id.find(land.cell_id);
    if (cell_it != m_tes4_world.cells_by_id.end() && cell_it->second && !cell_it->second->is_interior) {
        if (auto* cell_root = load_tes4_cell_record_into(*cell_it->second, root, false)) {
            // TES4 reference positions are world coordinates. The terrain tile
            // root is translated to its grid, so cancel that translation on
            // the owning CELL node before parenting absolute reference poses.
            cell_root->set_position(-root->get_position());
        }
    }
    if (!parent) parent = this;
    parent->add_child(root);
    m_terrain_roots.push_back(root);
    m_last_error.clear();
    return root;
}

int GodowindRuntime::load_terrain_region(int grid_x, int grid_y, int radius, godot::Node3D* parent) {
    if (!m_world_loaded) {
        m_last_error = "No terrain data loaded";
        return 0;
    }
    if (radius < 0) radius = 0;
    if (radius > 8) radius = 8;
    if (!parent) parent = this;
    const auto inside_region = [&](int x, int y) {
        return std::abs(x - grid_x) <= radius && std::abs(y - grid_y) <= radius;
    };
    for (auto it = m_terrain_roots.begin(); it != m_terrain_roots.end();) {
        godot::Node3D* root = *it;
        const bool has_grid = root && root->has_meta("kagrenac_grid_x") && root->has_meta("kagrenac_grid_y");
        const int root_x = has_grid ? static_cast<int>(root->get_meta("kagrenac_grid_x")) : 0;
        const int root_y = has_grid ? static_cast<int>(root->get_meta("kagrenac_grid_y")) : 0;
        if (root && has_grid && inside_region(root_x, root_y) && root->get_parent() == parent) {
            ++it;
            continue;
        }
        if (root) {
            if (godot::Node* owner = root->get_parent()) owner->remove_child(root);
            root->queue_free();
        }
        it = m_terrain_roots.erase(it);
    }
    int loaded = 0;
    std::string saved_error;
    int tile_index = 0;
    const int tile_total = (radius * 2 + 1) * (radius * 2 + 1);
    for (int y = grid_y - radius; y <= grid_y + radius; ++y) {
        for (int x = grid_x - radius; x <= grid_x + radius; ++x) {
            report_load_progress(this, "Exterior CELL", std::to_string(x) + "_" + std::to_string(y),
                                 ++tile_index, tile_total);
            const bool already_loaded = std::any_of(m_terrain_roots.begin(), m_terrain_roots.end(),
                [&](const godot::Node3D* root) {
                    return root && static_cast<int>(root->get_meta("kagrenac_grid_x", 2147483647)) == x &&
                        static_cast<int>(root->get_meta("kagrenac_grid_y", 2147483647)) == y &&
                        root->get_parent() == parent;
                });
            if (already_loaded) {
                ++loaded;
                continue;
            }
            m_last_error.clear();
            if (load_terrain(x, y, parent)) ++loaded;
            else if (!m_last_error.empty()) saved_error = m_last_error;
        }
    }
    if (loaded == 0) {
        m_last_error = saved_error.empty()
            ? "No LAND records in range " + std::to_string(grid_x) + "_" + std::to_string(grid_y)
            : saved_error;
        return 0;
    }
    m_last_error.clear();
    return loaded;
}

void GodowindRuntime::unload_terrain() {
    for (auto* root : m_terrain_roots) {
        if (!root) continue;
        godot::Node* parent = root->get_parent();
        if (parent) parent->remove_child(root);
        root->queue_free();
    }
    m_terrain_roots.clear();
}

void GodowindRuntime::unload_cells(godot::Node3D* keep) {
    for (auto* root : m_loaded_roots) {
        if (!root || root == keep) continue;
        godot::Node* parent = root->get_parent();
        if (parent) parent->remove_child(root);
        root->queue_free();
    }
    m_loaded_roots.clear();
    if (keep) m_loaded_roots.push_back(keep);

    // Backward-compatible cleanup for callers that loaded cells directly under
    // the runtime before loaded-root tracking was introduced.
    std::vector<godot::Node*> legacy;
    for (int i = 0; i < get_child_count(); ++i) {
        godot::Node* c = get_child(i);
        if (c && c != keep && godot::String(c->get_name()).begins_with("Cell_")) legacy.push_back(c);
    }
    for (auto* c : legacy) { remove_child(c); c->queue_free(); }
}

bool GodowindRuntime::is_ready() const {
    return m_world_loaded && !m_data_files.empty();
}

godot::String GodowindRuntime::get_last_error() const {
    return std_to_gd(m_last_error);
}

godot::String GodowindRuntime::get_status() const {
    std::string s = "data_files=";
    s += m_data_files.empty() ? "(none)" : m_data_files;
    s += " plugin=";
    s += m_plugin_path.empty() ? "(none)" : fs::path(m_plugin_path).filename().string();
    s += " bsa_mounts=" + std::to_string(m_bsas.size());
    s += " game=" + m_game_id;
    s += " cells=" + std::to_string(m_world.cells.size());
    s += " statics=" + std::to_string(m_world.statics.size());
    s += " lands=" + std::to_string(m_world.lands.size());
    s += " ltex=" + std::to_string(m_world.ltex.size());
    return std_to_gd(s);
}

int GodowindRuntime::get_cell_count() const {
    return static_cast<int>(m_game_id == "tes3" ? m_world.cells.size() : m_tes4_world.cells.size());
}

int GodowindRuntime::get_static_count() const {
    return static_cast<int>(m_game_id == "tes3" ? m_world.statics.size() : m_tes4_world.statics.size());
}

int GodowindRuntime::get_land_count() const {
    return static_cast<int>(m_world.lands.size());
}

int GodowindRuntime::get_ltex_count() const {
    return static_cast<int>(m_world.ltex.size());
}

godot::PackedStringArray GodowindRuntime::list_intro_videos() const {
    godot::PackedStringArray out;
    const godot::String intro = find_video_path("mw_intro.bik");
    if (!intro.is_empty()) out.push_back(intro);
    return out;
}

godot::String GodowindRuntime::find_video_path(const godot::String& filename) const {
    if (m_data_files.empty()) return {};
    const fs::path data(m_data_files);
    const fs::path dirs[] = {
        data / "Video",
        data / "video",
        data.parent_path() / "Video",
        data.parent_path() / "video",
    };
    const std::string wanted = lower_copy(gd_to_std(filename));
    for (const fs::path& dir : dirs) {
        std::error_code ec;
        if (!fs::is_directory(dir, ec)) continue;
        for (fs::directory_iterator it(dir, ec), end; it != end && !ec; it.increment(ec)) {
            if (!it->is_regular_file(ec)) continue;
            if (lower_copy(it->path().filename().string()) == wanted)
                return std_to_gd(it->path().string());
        }
    }
    return {};
}

godot::String GodowindRuntime::menu_video_path() const {
    return find_video_path("mw_menu.bik");
}

godot::String GodowindRuntime::user_world_map_path() const {
    return godot::String("user://") + wraithguard::tes3::kPaperMapRelativePath;
}

godot::String GodowindRuntime::world_map_source_url() const {
    return wraithguard::tes3::kPaperMapSourceUrl;
}

godot::Ref<godot::Image> GodowindRuntime::load_menu_background() {
    m_last_error.clear();
    const char* names[] = {
        "menu_morrowind.dds",
        "menu_morrowind.tga",
        "textures\\menu_morrowind.dds",
        "textures\\menu_morrowind.tga",
    };
    for (const char* name : names) {
        auto stream = open_asset_stream(name);
        if (!stream || !stream->good()) continue;
        const std::vector<uint8_t> bytes = stream->read_all();
        godot::Ref<godot::Image> image = image_texture_from_bytes(bytes, name);
        if (image.is_valid() && !image->is_empty()) return image;
    }
    m_last_error = "menu_morrowind was not found in the Morrowind archives";
    return {};
}

godot::PackedStringArray GodowindRuntime::list_splash_images() const {
    godot::PackedStringArray out;
    if (m_data_files.empty()) return out;
    const fs::path data(m_data_files);
    const fs::path dirs[] = {
        data / "Splash",
        data / "splash",
        data.parent_path() / "Splash",
        data.parent_path() / "splash",
    };
    for (const fs::path& dir : dirs) {
        std::error_code ec;
        if (!fs::is_directory(dir, ec)) continue;
        for (fs::directory_iterator it(dir, ec), end; it != end && !ec; it.increment(ec)) {
            if (!it->is_regular_file(ec)) continue;
            const std::string ext = lower_copy(it->path().extension().string());
            if (ext != ".tga" && ext != ".bmp" && ext != ".dds" && ext != ".png") continue;
            out.append(std_to_gd(it->path().string()));
        }
        if (!out.is_empty()) break;
    }
    return out;
}

godot::Ref<godot::Image> GodowindRuntime::load_splash_image(const godot::String& path) {
    m_last_error.clear();
    const fs::path file(gd_to_std(path));
    std::ifstream input(file, std::ios::binary);
    if (!input) {
        m_last_error = "Splash image was not found";
        return {};
    }
    const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
    godot::Ref<godot::Image> image = image_texture_from_bytes(bytes, file.string());
    if (!image.is_valid() || image->is_empty()) {
        m_last_error = "Splash image could not be decoded";
        return {};
    }
    return image;
}

godot::String GodowindRuntime::convert_bik_to_ogv(const godot::String& bik_path) {
    m_last_error.clear();
    const fs::path input(gd_to_std(bik_path));
    std::error_code ec;
    if (!fs::is_regular_file(input, ec)) {
        m_last_error = "Video not found: " + input.string();
        return {};
    }
    static const std::set<std::string> supported_games = {"tes3", "tes4", "fo3", "fnv"};
    if (!supported_games.contains(m_game_id)) {
        m_last_error = "Unknown game id '" + m_game_id + "'; cannot place converted video cache.";
        return {};
    }
    const godot::String user_dir = godot::OS::get_singleton()->get_user_data_dir();
    const fs::path cache = fs::path(gd_to_std(user_dir)) / "data_files" / m_game_id / "Video";
    fs::create_directories(cache, ec);
    if (ec) {
        m_last_error = "Could not create converted video cache: " + cache.string() + ": " + ec.message();
        return {};
    }
    const fs::path output = cache / (input.stem().string() + ".ogv");
    const godot::String resource_path = godot::String("user://data_files/") + std_to_gd(m_game_id) +
        "/Video/" + std_to_gd(output.filename().string());
    const auto is_ogg_file = [](const fs::path& path) {
        std::ifstream stream(path, std::ios::binary);
        char signature[4]{};
        stream.read(signature, sizeof(signature));
        return stream.gcount() == static_cast<std::streamsize>(sizeof(signature)) &&
            std::string_view(signature, sizeof(signature)) == "OggS";
    };
    if (fs::is_regular_file(output, ec) && is_ogg_file(output)) {
        const auto in_time = fs::last_write_time(input, ec);
        const auto out_time = fs::last_write_time(output, ec);
        if (!ec && out_time >= in_time) return resource_path;
    }
    sunder::BikConverter converter;
    if (!converter.is_available()) {
        m_last_error = "FFmpeg video support is unavailable; the BIK video cannot play";
        return {};
    }
    if (!converter.convert_to_ogv(input.string(), output.string()) || !is_ogg_file(output)) {
        fs::remove(output, ec);
        m_last_error = "Could not create a playable Ogg/Theora stream from " +
            input.filename().string() + "; the Android FFmpeg build needs libtheora and libvorbis encoders";
        return {};
    }
    return resource_path;
}

} // namespace godowind
