#include <wraithguard/core/tes3_world_map.hpp>
#include <wraithguard/core/tes3_quest.hpp>
#include <wraithguard/core/tes3_script.hpp>
#include <wraithguard/core/tes4_actor.hpp>
#include <wraithguard/tes3_transform.hpp>
/**
 * @file runtime.cpp
 * @brief GodowindRuntime — stream Data Files into live Godot nodes.
 */

#include "godowind/runtime.hpp"
#include "godowind/kagrenac_bridge.hpp"
#include "godowind/runtime_cache.hpp"
#include <keening/core/esm_reader.hpp>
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
#include <charconv>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <cstring>
#include <exception>
#include <array>
#include <functional>
#include <iterator>
#include <limits>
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
    if (m_tes4_cell_load_thread.joinable()) m_tes4_cell_load_thread.join();
    m_tes4_cell_load_running.store(false);
    if (m_world_load_thread.joinable()) m_world_load_thread.join();
    m_world_load_running.store(false);
    finish_cell_asset_prefetch();
    stop_bik_stream();
    {
        const std::lock_guard<std::mutex> lock(m_bik_conversion_mutex);
        m_bik_conversion_stop = true;
    }
    m_bik_conversion_condition.notify_one();
    if (m_bik_conversion_thread.joinable()) m_bik_conversion_thread.join();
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
    ClassDB::bind_method(D_METHOD("get_tes3_new_game_start"), &GodowindRuntime::get_tes3_new_game_start);
    ClassDB::bind_method(D_METHOD("get_tes3_quest_catalog"), &GodowindRuntime::get_tes3_quest_catalog);
    ClassDB::bind_method(D_METHOD("get_tes3_faction_catalog"), &GodowindRuntime::get_tes3_faction_catalog);
    ClassDB::bind_method(D_METHOD("execute_tes3_script", "script_id", "event", "local_state",
        "journal_state", "menu_mode", "xbox", "global_state", "function_values"),
        &GodowindRuntime::execute_tes3_script,
        DEFVAL(godot::Dictionary()), DEFVAL(godot::Dictionary()), DEFVAL(false), DEFVAL(false),
        DEFVAL(godot::Dictionary()), DEFVAL(godot::Dictionary()));
    ClassDB::bind_method(D_METHOD("get_tes3_dialogue_responses", "topic_id", "speaker_context"),
        &GodowindRuntime::get_tes3_dialogue_responses, DEFVAL(godot::Dictionary()));
    ClassDB::bind_method(D_METHOD("get_tes3_dialogue_topics", "speaker_context", "known_topics"),
        &GodowindRuntime::get_tes3_dialogue_topics, DEFVAL(godot::PackedStringArray()));
    ClassDB::bind_method(D_METHOD("get_tes3_player_inventory"),
        &GodowindRuntime::get_tes3_player_inventory);
    ClassDB::bind_method(D_METHOD("get_tes3_equipment"),
        &GodowindRuntime::get_tes3_equipment);
    ClassDB::bind_method(D_METHOD("build_tes3_player_preview", "race_id", "female", "head_id", "hair_id"),
        &GodowindRuntime::build_tes3_player_preview, DEFVAL(godot::String()),
        DEFVAL(godot::String()));
    ClassDB::bind_method(D_METHOD("build_tes3_item_preview", "item_id"),
        &GodowindRuntime::build_tes3_item_preview);
    ClassDB::bind_method(D_METHOD("get_tes3_spell_icons", "spell_ids"),
        &GodowindRuntime::get_tes3_spell_icons);
    ClassDB::bind_method(D_METHOD("set_tes3_item_equipped", "item_id", "equipped"),
        &GodowindRuntime::set_tes3_item_equipped);
    ClassDB::bind_method(D_METHOD("get_tes3_container_inventory", "container_key"),
        &GodowindRuntime::get_tes3_container_inventory);
    ClassDB::bind_method(D_METHOD("take_tes3_world_item", "reference_key", "item_id"),
        &GodowindRuntime::take_tes3_world_item);
    ClassDB::bind_method(D_METHOD("transfer_tes3_container_item", "container_key", "item_id",
        "count", "take_from_container"), &GodowindRuntime::transfer_tes3_container_item);
    ClassDB::bind_method(D_METHOD("quick_loot_tes3_container", "container_key"),
        &GodowindRuntime::quick_loot_tes3_container);
    ClassDB::bind_method(D_METHOD("load_plugin", "plugin_filename"), &GodowindRuntime::load_plugin);
    ClassDB::bind_method(D_METHOD("load_game", "selected_plugins"), &GodowindRuntime::load_game,
                         DEFVAL(godot::PackedStringArray()));
    ClassDB::bind_method(D_METHOD("start_load_game_async", "selected_plugins"),
        &GodowindRuntime::start_load_game_async, DEFVAL(godot::PackedStringArray()));
    ClassDB::bind_method(D_METHOD("is_load_game_async_running"),
        &GodowindRuntime::is_load_game_async_running);
    ClassDB::bind_method(D_METHOD("get_load_game_async_status"),
        &GodowindRuntime::get_load_game_async_status);
    ClassDB::bind_method(D_METHOD("finish_load_game_async"),
        &GodowindRuntime::finish_load_game_async);
    ClassDB::bind_method(D_METHOD("load_game_for_cell", "selected_plugins", "cell_editor_id"),
                         &GodowindRuntime::load_game_for_cell);
    ClassDB::bind_method(D_METHOD("start_load_game_for_cell_async", "selected_plugins", "cell_editor_id"),
                         &GodowindRuntime::start_load_game_for_cell_async);
    ClassDB::bind_method(D_METHOD("is_load_game_for_cell_async_running"),
                         &GodowindRuntime::is_load_game_for_cell_async_running);
    ClassDB::bind_method(D_METHOD("get_load_game_for_cell_async_status"),
                         &GodowindRuntime::get_load_game_for_cell_async_status);
    ClassDB::bind_method(D_METHOD("finish_load_game_for_cell_async"),
                         &GodowindRuntime::finish_load_game_for_cell_async);
    ClassDB::bind_method(D_METHOD("append_save_overlay", "save_path"), &GodowindRuntime::append_save_overlay);
    ClassDB::bind_method(D_METHOD("read_godowind_save", "save_path"), &GodowindRuntime::read_godowind_save);
    ClassDB::bind_method(D_METHOD("write_godowind_save", "save_path", "snapshot_json"),
        &GodowindRuntime::write_godowind_save);
    ClassDB::bind_method(D_METHOD("bake_keening_world_cache", "output_path"),
                         &GodowindRuntime::bake_keening_world_cache, DEFVAL(String()));
    ClassDB::bind_method(D_METHOD("load_terrain_data", "selected_plugins"), &GodowindRuntime::load_terrain_data,
                         DEFVAL(godot::PackedStringArray()));
    ClassDB::bind_method(D_METHOD("get_tes4_cell_environment", "cell_form_id"),
        &GodowindRuntime::get_tes4_cell_environment);
    ClassDB::bind_method(D_METHOD("get_tes4_weather_data", "weather_form_id"),
        &GodowindRuntime::get_tes4_weather_data);
    ClassDB::bind_method(D_METHOD("open_bsa", "bsa_filename"), &GodowindRuntime::open_bsa, DEFVAL(String()));
    ClassDB::bind_method(D_METHOD("clear_bsa_archives"), &GodowindRuntime::clear_bsa_archives);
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
    ClassDB::bind_method(D_METHOD("play_tes3_dialogue_voice", "asset_path", "position"),
        &GodowindRuntime::play_tes3_dialogue_voice);
    ClassDB::bind_method(D_METHOD("_on_tes3_trigger_body_entered", "body", "object_id", "script_id"),
        &GodowindRuntime::on_tes3_trigger_body_entered);
    ADD_SIGNAL(godot::MethodInfo("tes3_area_triggered",
        godot::PropertyInfo(godot::Variant::OBJECT, "body", godot::PROPERTY_HINT_NODE_TYPE, "Node3D"),
        godot::PropertyInfo(godot::Variant::STRING, "object_id"),
        godot::PropertyInfo(godot::Variant::STRING, "script_id")));
    ClassDB::bind_method(D_METHOD("play_footstep", "position"), &GodowindRuntime::play_footstep);

    ClassDB::bind_method(D_METHOD("list_interior_cells"), &GodowindRuntime::list_interior_cells);
    ClassDB::bind_method(D_METHOD("list_exterior_cells"), &GodowindRuntime::list_exterior_cells);
    ClassDB::bind_method(D_METHOD("get_exterior_map_data"), &GodowindRuntime::get_exterior_map_data);
    ClassDB::bind_method(D_METHOD("load_cell", "cell_id"), &GodowindRuntime::load_cell);
    ClassDB::bind_method(D_METHOD("load_cell_into", "cell_id", "parent"), &GodowindRuntime::load_cell_into);
    ClassDB::bind_method(D_METHOD("start_cell_asset_prefetch", "cell_id", "include_transition_destinations"),
                         &GodowindRuntime::start_cell_asset_prefetch,
                         DEFVAL(true));
    ClassDB::bind_method(D_METHOD("start_cells_asset_prefetch", "cell_ids", "include_transition_destinations"),
                         &GodowindRuntime::start_cells_asset_prefetch,
                         DEFVAL(false));
    ClassDB::bind_method(D_METHOD("is_cell_asset_prefetch_running"), &GodowindRuntime::is_cell_asset_prefetch_running);
    ClassDB::bind_method(D_METHOD("get_cell_asset_prefetch_status"), &GodowindRuntime::get_cell_asset_prefetch_status);
    ClassDB::bind_method(D_METHOD("finish_cell_asset_prefetch"), &GodowindRuntime::finish_cell_asset_prefetch);
    ClassDB::bind_method(D_METHOD("load_terrain", "grid_x", "grid_y", "parent"), &GodowindRuntime::load_terrain, DEFVAL(godot::Variant()));
    ClassDB::bind_method(D_METHOD("load_terrain_region", "grid_x", "grid_y", "radius", "parent"),
                         &GodowindRuntime::load_terrain_region, DEFVAL(1), DEFVAL(godot::Variant()));
    ClassDB::bind_method(D_METHOD("list_terrain_worldspaces"), &GodowindRuntime::list_terrain_worldspaces);
    ClassDB::bind_method(D_METHOD("list_terrain_grids", "worldspace_id"), &GodowindRuntime::list_terrain_grids);
    ClassDB::bind_method(D_METHOD("get_terrain_worldspace_id", "grid_x", "grid_y"),
                         &GodowindRuntime::get_terrain_worldspace_id);
    ClassDB::bind_method(D_METHOD("prepare_terrain_region_world", "worldspace_id", "grid_x", "grid_y", "radius"),
                         &GodowindRuntime::prepare_terrain_region_world);
    ClassDB::bind_method(D_METHOD("load_terrain_world", "worldspace_id", "grid_x", "grid_y", "parent", "lod_step"),
                         &GodowindRuntime::load_terrain_world, DEFVAL(godot::Variant()), DEFVAL(1));
    ClassDB::bind_method(D_METHOD("load_terrain_region_world", "worldspace_id", "grid_x", "grid_y", "radius", "parent"),
                         &GodowindRuntime::load_terrain_region_world, DEFVAL(1), DEFVAL(godot::Variant()));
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
    ClassDB::bind_method(D_METHOD("start_bik_conversion", "bik_path"), &GodowindRuntime::start_bik_conversion);
    ClassDB::bind_method(D_METHOD("get_bik_conversion_status"), &GodowindRuntime::get_bik_conversion_status);
    ClassDB::bind_method(D_METHOD("start_bik_stream", "bik_path"), &GodowindRuntime::start_bik_stream);
    ClassDB::bind_method(D_METHOD("get_bik_stream_status"), &GodowindRuntime::get_bik_stream_status);
    ClassDB::bind_method(D_METHOD("pop_bik_video_frame"), &GodowindRuntime::pop_bik_video_frame);
    ClassDB::bind_method(D_METHOD("pop_bik_audio_frame"), &GodowindRuntime::pop_bik_audio_frame);
    ClassDB::bind_method(D_METHOD("stop_bik_stream"), &GodowindRuntime::stop_bik_stream);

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
    if (save.format == keening::SaveGameFormat::Godowind) {
        const godot::Dictionary portable = read_godowind_save(path);
        if (!static_cast<bool>(portable.get("readable", false)))
            error = gd_to_std(portable.get("error", godot::String("Could not read Godowind save")));
        for (const char* key : {"readable", "metadata_parsed", "format", "game",
                "required_plugins", "elapsed_game_seconds", "game_hour", "year", "month",
                "day", "weather_id", "current_cell", "player_position", "player_yaw",
                "is_interior", "grid_x", "grid_y", "door_open_states", "runtime_state_json",
                "has_player_transform", "time_played_seconds", "description", "character_name",
                "class_name", "level", "current_health", "maximum_health", "current_magicka",
                "current_fatigue"}) {
            const godot::String field(key);
            if (portable.has(field)) info[field] = portable[field];
        }
        info["position"] = portable.get("player_position", godot::Vector3());
        info["rotation"] = godot::Vector3(0.0, 0.0,
            -static_cast<double>(portable.get("player_yaw", 0.0)));
    }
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
        godot::PackedStringArray powers;
        for (const auto& power : race.powers) powers.push_back(std_to_gd(power));
        item["powers"] = powers;
        godot::Array heads;
        godot::Array hairs;
        const auto race_key = lower_copy(race.editor_id);
        const auto race_name_key = lower_copy(race.display_name);
        for (const auto& body_part : m_world.body_parts) {
            if (body_part.part_type != 0 || body_part.vampire != 0
                    || body_part.model_path.empty() || body_part.part > 1) continue;
            const auto body_race = lower_copy(body_part.race_name);
            const auto body_id = lower_copy(body_part.editor_id);
            if (!((!body_race.empty() && (body_race == race_key || body_race == race_name_key))
                    || (!race_key.empty() && body_id.find(race_key) != std::string::npos))) continue;
            const bool male = body_id.find("_m_") != std::string::npos;
            const bool female = body_id.find("_f_") != std::string::npos;
            if (!male && !female) continue;
            godot::Dictionary option;
            option["id"] = std_to_gd(body_part.editor_id);
            option["name"] = std_to_gd(body_part.editor_id);
            option["model_path"] = std_to_gd(body_part.model_path);
            option["female"] = female;
            if (body_part.part == 0) heads.push_back(option);
            else hairs.push_back(option);
        }
        item["head_options"] = heads;
        item["hair_options"] = hairs;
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
    godot::Array skills;
    for (const auto& skill : m_world.skills) {
        godot::Dictionary item;
        item["id"] = skill.index;
        item["name"] = std_to_gd(skill.editor_id);
        skills.push_back(item);
    }
    catalog["races"] = races;
    catalog["classes"] = classes;
    catalog["birthsigns"] = birthsigns;
    catalog["skills"] = skills;
    return catalog;
}

godot::Array GodowindRuntime::get_tes3_spell_icons(
        const godot::PackedStringArray& spell_ids) const {
    godot::Array result;
    std::set<std::string> emitted;
    for (int64_t index = 0; index < spell_ids.size(); ++index) {
        const auto wanted = lower_copy(gd_to_std(spell_ids[index]));
        if (wanted.empty() || !emitted.insert(wanted).second) continue;
        const auto spell = std::find_if(m_world.spells.begin(), m_world.spells.end(),
            [&](const auto& candidate) { return lower_copy(candidate.editor_id) == wanted; });
        if (spell == m_world.spells.end()) continue;
        godot::Dictionary icon;
        icon["id"] = std_to_gd(spell->editor_id);
        icon["name"] = std_to_gd(spell->display_name.empty()
            ? spell->editor_id : spell->display_name);
        for (const auto& effect : spell->effects) {
            const auto magic_effect = std::find_if(m_world.magic_effects.begin(),
                m_world.magic_effects.end(), [&](const auto& candidate) {
                    return candidate.index == effect.effect_id;
                });
            if (magic_effect != m_world.magic_effects.end()
                    && !magic_effect->icon_path.empty()) {
                icon["icon_path"] = std_to_gd(magic_effect->icon_path);
                break;
            }
        }
        result.push_back(icon);
    }
    return result;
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
    // An explicit list is authoritative. The launcher already presents
    // Morrowind.ini order for normal launches, while ESS loading supplies its
    // saved master list here so current INI state cannot silently reorder it.
    const std::vector<std::string> configured = requested;

    std::vector<std::string> ordered;
    std::set<std::string> emitted;
    std::set<std::string> visiting;
    const auto game = m_game_id == "tes4" ? keening::GameId::Tes4
        : m_game_id == "fo3" ? keening::GameId::Fo3
        : m_game_id == "fnv" ? keening::GameId::Fnv : keening::GameId::Tes3;
    std::function<void(const std::string&)> append_with_masters = [&](const std::string& name) {
        const std::string key = lower_copy(name);
        if (emitted.count(key)) return;
        if (visiting.count(key)) return; // malformed circular dependency; keep deterministic order.
        visiting.insert(key);
        const fs::path path = fs::path(m_data_files) / name;
        keening::ESMReader header_reader;
        if (header_reader.load_header_only(path.string(), game)) {
            for (const auto& master : header_reader.get_hedr().masters) {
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

bool GodowindRuntime::load_tes4_plugins(const godot::PackedStringArray& selected_plugins,
                                        const std::string& cell_editor_id) {
    if (m_game_id != "tes4" && m_game_id != "fo3" && m_game_id != "fnv") {
        m_last_error = "TES4-family plugin loading requires tes4, fo3, or fnv game id.";
        return false;
    }
    if (!prepare_load_order(selected_plugins)) return false;
    std::string error;
    bool semantic_ok = true;
    int loaded = 0;
    if (!load_tes4_plugins_prepared(cell_editor_id, error, semantic_ok, loaded)) {
        m_world_loaded = false;
        m_last_error = std::move(error);
        return false;
    }
    m_world_loaded = true;
    if (!semantic_ok)
        godot::UtilityFunctions::push_warning("Godowind: some non-startup TES4-family records had unsupported or malformed semantic fields; parsed cells remain available for test loading.");
    godot::UtilityFunctions::print("GodowindRuntime: loaded TES4-family plugins=", loaded,
        " cells=", static_cast<int64_t>(m_tes4_world.cells.size()),
        " statics=", static_cast<int64_t>(m_tes4_world.statics.size() + m_tes4_world.movable_statics.size()),
        " doors=", static_cast<int64_t>(m_tes4_world.doors.size()),
        " archives=", static_cast<int64_t>(m_bsas.size()));
    m_last_error.clear();
    return true;
}

bool GodowindRuntime::load_tes4_plugins_prepared(const std::string& cell_editor_id,
        std::string& error, bool& semantic_ok, int& loaded) {
    // Keep dialogue, quest, script, navigation, and unrelated game-system
    // records out of this world pass; Keening still exposes them to audits and
    // later gameplay loaders.
    static const std::set<std::string> runtime_record_types = {
        "WRLD", "CELL", "LAND", "TXST", "REGN", "WTHR", "CLMT", "WATR", "GRAS", "TREE",
        "STAT", "SCOL", "MSTT", "FURN", "CONT", "DOOR", "ACTI", "LIGH", "KEYM", "FLST",
        "WEAP", "AMMO", "ARMO", "ARMA", "CLOT", "BOOK", "ALCH", "INGR", "MISC",
        "NPC_", "CREA", "RACE", "HDPT", "HAIR", "EYES", "BPTD", "CLAS", "FACT", "PACK",
        "LTEX", "REFR", "ACHR", "ACRE"
    };
    keening::tes4::RecordParser tes4_parser;
    loaded = 0;
    semantic_ok = true;
    const auto game = m_game_id == "tes4" ? keening::GameId::Tes4
        : m_game_id == "fo3" ? keening::GameId::Fo3 : keening::GameId::Fnv;
    // The CELL-scoped reader returns global CELL metadata and references for
    // the requested CELL together. This keeps XTEL destination lookups intact
    // while avoiding a separate full-plugin CELL scan.
    for (const auto& name : m_plugin_load_order) {
        m_tes4_cell_load_current.store(loaded);
        {
            const std::lock_guard<std::mutex> lock(m_tes4_cell_load_mutex);
            m_tes4_cell_load_item = name;
        }
        const fs::path path = fs::path(m_data_files) / name;
        keening::ESMReader reader;
        const bool parsed = cell_editor_id.empty()
            ? reader.load_types(path.string(), runtime_record_types, game)
            : reader.load_types_for_cell_with_all_cells(
                path.string(), runtime_record_types, cell_editor_id, game);
        if (!parsed) {
            error = "Failed to load plugin " + name + ": " + reader.last_error();
            return false;
        }
        semantic_ok = tes4_parser.parse_layer(reader, m_tes4_world) && semantic_ok;
        ++loaded;
        m_tes4_cell_load_current.store(loaded);
    }
    {
        const std::lock_guard<std::mutex> lock(m_tes4_cell_load_mutex);
        m_tes4_cell_load_item = "Indexing records and mounting game assets";
    }
    keening::tes4::RecordParser::build_indexes(m_tes4_world);
    mount_game_bsas(cell_editor_id.empty());
    if (loaded <= 0 || m_tes4_world.cells.empty()) {
        error = "Selected TES4-family plugins did not provide parsed CELL records.";
        return false;
    }
    if (!cell_editor_id.empty() && !std::any_of(
            m_tes4_world.cells.begin(), m_tes4_world.cells.end(), [&](const auto& cell) {
                std::string id = cell.editor_id;
                std::transform(id.begin(), id.end(), id.begin(), [](unsigned char ch) {
                    return static_cast<char>(std::tolower(ch));
                });
                std::string wanted = cell_editor_id;
                std::transform(wanted.begin(), wanted.end(), wanted.begin(), [](unsigned char ch) {
                    return static_cast<char>(std::tolower(ch));
                });
                return id == wanted;
            })) {
        error = "CELL not found in selected TES4-family plugins: " + cell_editor_id;
        return false;
    }
    m_tes4_cell_load_current.store(loaded);
    return true;
}

godot::Dictionary GodowindRuntime::get_tes3_new_game_start() const {
    godot::Dictionary result;
    if (m_game_id != "tes3") {
        result["ok"] = false;
        result["error"] = "TES3 CharGen start resolution only applies to Morrowind.";
        return result;
    }
    const auto start = wraithguard::tes3::resolve_new_game_start(m_world.scripts);
    if (!start) {
        result["ok"] = false;
        result["error"] = "The loaded TES3 scripts contain no valid CharGen PositionCell command.";
        return result;
    }
    result["ok"] = true;
    result["script_id"] = std_to_gd(start->script_id);
    result["cell"] = std_to_gd(start->cell_id);
    result["position_game_units"] = godot::Vector3(
        static_cast<real_t>(start->transform[0]), static_cast<real_t>(start->transform[1]),
        static_cast<real_t>(start->transform[2]));
    result["heading_degrees"] = start->transform[3];
    return result;
}

godot::Array GodowindRuntime::get_tes3_quest_catalog() const {
    godot::Array result;
    if (m_game_id != "tes3" || !m_world_loaded) return result;

    for (const auto& quest : wraithguard::core::build_quest_definitions(m_world)) {
        godot::Dictionary quest_data;
        quest_data["family"] = "tes3";
        quest_data["id"] = std_to_gd(quest.id);
        quest_data["title"] = std_to_gd(quest.title);
        quest_data["description"] = std_to_gd(quest.description);
        quest_data["flags"] = static_cast<int64_t>(quest.flags);
        quest_data["priority"] = quest.priority;

        godot::Array stages;
        for (const auto& stage : quest.stages) {
            godot::Dictionary stage_data;
            stage_data["id"] = stage.id;
            godot::Array entries;
            for (const auto& entry : stage.entries) {
                godot::Dictionary entry_data;
                entry_data["id"] = std_to_gd(entry.id);
                entry_data["text"] = std_to_gd(entry.text);
                entry_data["flags"] = static_cast<int64_t>(entry.flags);
                entries.push_back(entry_data);
            }
            stage_data["entries"] = entries;
            stages.push_back(stage_data);
        }
        quest_data["stages"] = stages;
        quest_data["objectives"] = godot::Array();
        result.push_back(quest_data);
    }
    return result;
}

godot::Array GodowindRuntime::get_tes3_faction_catalog() const {
    godot::Array result;
    if (m_game_id != "tes3" || !m_world_loaded) return result;

    for (const auto& faction : m_world.factions) {
        godot::Dictionary faction_data;
        faction_data["id"] = std_to_gd(faction.editor_id);
        faction_data["name"] = std_to_gd(faction.display_name.empty()
            ? faction.editor_id : faction.display_name);
        faction_data["hidden"] = faction.hidden != 0;
        godot::PackedInt32Array favored_attributes;
        for (const auto value : faction.favored_attributes) favored_attributes.push_back(value);
        faction_data["favored_attributes"] = favored_attributes;
        godot::PackedInt32Array faction_skills;
        for (const auto value : faction.faction_skills) faction_skills.push_back(value);
        faction_data["faction_skills"] = faction_skills;

        godot::Array ranks;
        for (const auto& rank : faction.ranks) {
            godot::Dictionary rank_data;
            rank_data["name"] = std_to_gd(rank.name);
            godot::PackedInt32Array attribute_requirements;
            for (const auto value : rank.attribute_requirements)
                attribute_requirements.push_back(value);
            rank_data["attribute_requirements"] = attribute_requirements;
            rank_data["skill1_requirement"] = rank.skill1_requirement;
            rank_data["skill2_requirement"] = rank.skill2_requirement;
            rank_data["faction_reputation_requirement"] =
                rank.faction_reputation_requirement;
            ranks.push_back(rank_data);
        }
        faction_data["ranks"] = ranks;
        faction_data["rank_count"] = static_cast<int64_t>(ranks.size());

        godot::Dictionary reactions;
        for (const auto& [other_faction, value] : faction.faction_relations)
            reactions[std_to_gd(other_faction)] = value;
        faction_data["reactions"] = reactions;
        result.push_back(faction_data);
    }
    return result;
}

godot::Dictionary GodowindRuntime::execute_tes3_script(const godot::String& script_id,
        const godot::String& event, const godot::Dictionary& local_state,
        const godot::Dictionary& journal_state, bool menu_mode, bool xbox,
        const godot::Dictionary& global_state, const godot::Dictionary& function_values) {
    godot::Dictionary result;
    result["ok"] = false;
    if (m_game_id != "tes3" || !m_world_loaded) {
        result["error"] = "Load a TES3 world before executing TES3 object scripts.";
        return result;
    }
    const auto wanted = lower_copy(gd_to_std(script_id));
    const auto found = std::find_if(m_world.scripts.begin(), m_world.scripts.end(),
        [&](const auto& script) { return lower_copy(script.editor_id) == wanted; });
    const auto dialogue_info = std::find_if(m_world.dialogue_infos.begin(), m_world.dialogue_infos.end(),
        [&](const auto& info) { return lower_copy(info.info_id) == wanted; });
    if (found == m_world.scripts.end() && (dialogue_info == m_world.dialogue_infos.end()
            || dialogue_info->result_script.empty())) {
        result["error"] = "TES3 script not found: " + script_id;
        return result;
    }

    wraithguard::tes3::ScriptContext context;
    context.event = gd_to_std(event);
    context.menu_mode = menu_mode;
    context.xbox = xbox;
    const godot::Array function_keys = function_values.keys();
    for (int64_t index = 0; index < function_keys.size(); ++index) {
        const godot::String key = function_keys[index];
        if (lower_copy(gd_to_std(key)) == "_dialogue_speaker_id") {
            context.dialogue_speaker_id = gd_to_std(static_cast<godot::String>(function_values[key]));
            continue;
        }
        context.function_values[lower_copy(gd_to_std(key))] =
            static_cast<double>(function_values[key]);
    }
    std::unordered_map<std::string, godot::Node3D*> script_receiver_nodes;
    for (auto* root : m_loaded_roots) {
        if (!root) continue;
        std::vector<godot::Node*> pending{root};
        while (!pending.empty()) {
            auto* node = pending.back();
            pending.pop_back();
            if (!node) continue;
            if (node->has_meta("object_id") && node->has_meta("kagrenac_reference_key")) {
                auto* node3d = godot::Object::cast_to<godot::Node3D>(node);
                const auto reference_key = gd_to_std(static_cast<godot::String>(
                    node->get_meta("kagrenac_reference_key")));
                if (node3d && !reference_key.empty()) {
                    const auto object_id = lower_copy(gd_to_std(static_cast<godot::String>(
                        node->get_meta("object_id"))));
                    if (!object_id.empty()) script_receiver_nodes.try_emplace(object_id, node3d);
                    if (node->has_meta("kagrenac_actor_name")) {
                        const auto actor_name = lower_copy(gd_to_std(static_cast<godot::String>(
                            node->get_meta("kagrenac_actor_name"))));
                        if (!actor_name.empty()) script_receiver_nodes.try_emplace(actor_name, node3d);
                    }
                }
            }
            for (int64_t child_index = 0; child_index < node->get_child_count(); ++child_index)
                pending.push_back(node->get_child(child_index));
        }
    }
    for (const auto& stack : m_tes3_player_inventory.stacks())
        context.item_counts[lower_copy(stack.item_id)] += stack.count;
    for (const auto& [receiver, node] : script_receiver_nodes) {
        if (!node || !node->has_meta("kagrenac_reference_key")) continue;
        const auto key = gd_to_std(static_cast<godot::String>(
            node->get_meta("kagrenac_reference_key")));
        const auto inventory = m_tes3_container_inventories.find(key);
        if (inventory == m_tes3_container_inventories.end()) continue;
        for (const auto& stack : inventory->second.stacks())
            context.item_counts[receiver + ":" + lower_copy(stack.item_id)] += stack.count;
    }
    for (const auto& global : m_world.globals) {
        double value = global.value;
        if (global.type == 's') value = global.short_value;
        else if (global.type == 'l') value = global.integer_value;
        context.globals[lower_copy(global.editor_id)] = value;
    }
    std::unordered_map<std::string, double> locals;
    const godot::Array state_keys = local_state.keys();
    for (int64_t index = 0; index < state_keys.size(); ++index) {
        const godot::String key = state_keys[index];
        locals[lower_copy(gd_to_std(key))] = static_cast<double>(local_state[key]);
    }
    std::unordered_map<std::string, int32_t> journals;
    const godot::Array journal_keys = journal_state.keys();
    for (int64_t index = 0; index < journal_keys.size(); ++index) {
        const godot::String key = journal_keys[index];
        journals[lower_copy(gd_to_std(key))] = static_cast<int32_t>(journal_state[key]);
    }
    std::unordered_map<std::string, double> globals;
    const godot::Array global_keys = global_state.keys();
    for (int64_t index = 0; index < global_keys.size(); ++index) {
        const godot::String key = global_keys[index];
        globals[lower_copy(gd_to_std(key))] = static_cast<double>(global_state[key]);
    }
    const auto actions = found != m_world.scripts.end()
        ? wraithguard::tes3::execute_basic_script(*found, context, locals, &journals, &globals)
        : wraithguard::tes3::execute_dialogue_result_script(
            *dialogue_info, context, locals, &journals, &globals);
    const auto update_inspection_inventory = [&](godot::Node3D* reference,
                                                  const std::string& reference_key) {
        if (!reference) return;
        const auto inventory = get_tes3_container_inventory(std_to_gd(reference_key));
        std::function<void(godot::Node*)> update_node = [&](godot::Node* node) {
            if (!node) return;
            if (node->has_meta("kagrenac_inspection")) {
                auto detail = static_cast<godot::Dictionary>(node->get_meta("kagrenac_inspection"));
                detail["has_inventory"] = true;
                detail["container_key"] = std_to_gd(reference_key);
                detail["inventory"] = inventory;
                node->set_meta("kagrenac_inspection", detail);
            }
            for (int64_t child_index = 0; child_index < node->get_child_count(); ++child_index)
                update_node(node->get_child(child_index));
        };
        update_node(reference);
    };
    godot::Array action_array;
    for (const auto& action : actions) {
        godot::Dictionary item;
        switch (action.kind) {
            case wraithguard::tes3::ScriptAction::Kind::MessageBox:
                item["kind"] = "message_box";
                item["text"] = std_to_gd(action.text);
                {
                    godot::PackedStringArray buttons;
                    for (const auto& button : action.buttons) buttons.push_back(std_to_gd(button));
                    item["buttons"] = buttons;
                }
                break;
            case wraithguard::tes3::ScriptAction::Kind::EnableMagicMenu:
                item["kind"] = "enable_magic_menu";
                break;
            case wraithguard::tes3::ScriptAction::Kind::DisableMagicMenu:
                item["kind"] = "disable_magic_menu";
                break;
            case wraithguard::tes3::ScriptAction::Kind::EnableMapMenu:
                item["kind"] = "enable_map_menu";
                break;
            case wraithguard::tes3::ScriptAction::Kind::EnablePlayerJumping:
                item["kind"] = "enable_player_jumping";
                break;
            case wraithguard::tes3::ScriptAction::Kind::EnablePlayerFighting:
                item["kind"] = "enable_player_fighting";
                break;
            case wraithguard::tes3::ScriptAction::Kind::EnablePlayerMagic:
                item["kind"] = "enable_player_magic";
                break;
            case wraithguard::tes3::ScriptAction::Kind::AiTravel:
            case wraithguard::tes3::ScriptAction::Kind::AiWander:
            case wraithguard::tes3::ScriptAction::Kind::ForceSneak:
            case wraithguard::tes3::ScriptAction::Kind::ClearForceSneak: {
                const auto kind = action.kind;
                item["kind"] = kind == wraithguard::tes3::ScriptAction::Kind::AiTravel
                    ? "ai_travel" : kind == wraithguard::tes3::ScriptAction::Kind::AiWander
                    ? "ai_wander" : kind == wraithguard::tes3::ScriptAction::Kind::ForceSneak
                    ? "force_sneak" : "clear_force_sneak";
                item["receiver"] = std_to_gd(action.receiver);
                godot::Array values;
                for (const auto value : action.numeric_arguments) values.push_back(value);
                item["arguments"] = values;
                break;
            }
            case wraithguard::tes3::ScriptAction::Kind::StartScript:
            case wraithguard::tes3::ScriptAction::Kind::StopScript:
                item["kind"] = action.kind == wraithguard::tes3::ScriptAction::Kind::StartScript
                    ? "start_script" : "stop_script";
                item["script_id"] = std_to_gd(action.script_id);
                break;
            case wraithguard::tes3::ScriptAction::Kind::AddTopic:
                item["kind"] = "add_topic";
                item["topic_id"] = std_to_gd(action.topic_id);
                break;
            case wraithguard::tes3::ScriptAction::Kind::DialogueChoice: {
                item["kind"] = "dialogue_choice";
                godot::PackedStringArray labels;
                godot::PackedInt32Array values;
                for (std::size_t index = 0; index < action.choice_labels.size(); ++index) {
                    labels.push_back(std_to_gd(action.choice_labels[index]));
                    if (index < action.choice_values.size())
                        values.push_back(action.choice_values[index]);
                }
                item["labels"] = labels;
                item["values"] = values;
                break;
            }
            case wraithguard::tes3::ScriptAction::Kind::Goodbye:
                item["kind"] = "goodbye";
                break;
            case wraithguard::tes3::ScriptAction::Kind::ModDisposition:
            case wraithguard::tes3::ScriptAction::Kind::SetFight:
                item["kind"] = action.kind == wraithguard::tes3::ScriptAction::Kind::ModDisposition
                    ? "mod_disposition" : "set_fight";
                item["receiver"] = std_to_gd(action.receiver);
                item["value"] = action.actor_value;
                break;
            case wraithguard::tes3::ScriptAction::Kind::ModifyPlayerFactionReputation:
                item["kind"] = "modify_player_faction_reputation";
                item["faction_id"] = std_to_gd(action.faction_id);
                item["value"] = action.actor_value;
                break;
            case wraithguard::tes3::ScriptAction::Kind::ModifyPlayerReputation:
                item["kind"] = "modify_player_reputation";
                item["value"] = action.actor_value;
                break;
            case wraithguard::tes3::ScriptAction::Kind::SetPlayerReputation:
                item["kind"] = "set_player_reputation";
                item["value"] = action.actor_value;
                break;
            case wraithguard::tes3::ScriptAction::Kind::JournalUpdate:
                item["kind"] = "journal_update";
                item["quest_id"] = std_to_gd(action.quest_id);
                item["journal_index"] = action.journal_index;
                item["adds_journal_entry"] = action.adds_journal_entry;
                if (const auto entry = wraithguard::tes3::resolve_journal_entry(
                        m_world, action.quest_id, action.journal_index); entry.quest) {
                    item["quest_title"] = std_to_gd(entry.quest->display_name);
                    if (entry.entry) item["journal_text"] = std_to_gd(entry.entry->text);
                }
                break;
            case wraithguard::tes3::ScriptAction::Kind::AddItem: {
                item["kind"] = "add_item";
                item["item_id"] = std_to_gd(action.item_id);
                item["count"] = action.item_count;
                std::string error;
                const bool player_receiver = lower_copy(action.receiver) == "player";
                bool added = false;
                if (player_receiver) {
                    added = m_tes3_player_inventory.add(
                        {action.item_id, action.item_count, {}, {}, {}}, m_tes3_item_catalog, error);
                } else if (const auto receiver = script_receiver_nodes.find(lower_copy(action.receiver));
                           receiver != script_receiver_nodes.end() && receiver->second) {
                    const auto key = gd_to_std(static_cast<godot::String>(
                        receiver->second->get_meta("kagrenac_reference_key")));
                    auto& inventory = m_tes3_container_inventories[key];
                    added = inventory.add({action.item_id, action.item_count, {}, {}, {}},
                        m_tes3_item_catalog, error);
                    if (added) update_inspection_inventory(receiver->second, key);
                }
                item["ok"] = added;
                item["receiver_is_player"] = player_receiver;
                if (!player_receiver && !added && error.empty())
                    error = "MWScript AddItem receiver is not a loaded actor or reference.";
                if (!added) item["error"] = std_to_gd(error);
                if (added) {
                    if (const auto* definition = m_tes3_item_catalog.find(action.item_id)) {
                        item["item_name"] = std_to_gd(definition->name);
                        if (!definition->script_id.empty())
                            item["item_script_id"] = std_to_gd(definition->script_id);
                    }
                }
                break;
            }
            case wraithguard::tes3::ScriptAction::Kind::RemoveItem: {
                item["kind"] = "remove_item";
                item["item_id"] = std_to_gd(action.item_id);
                item["count"] = action.item_count;
                std::string error;
                const bool player_receiver = lower_copy(action.receiver) == "player";
                std::vector<wraithguard::tes3::ItemStack> removed;
                bool did_remove = false;
                if (player_receiver) {
                    did_remove = m_tes3_player_inventory.remove(
                        action.item_id, action.item_count, m_tes3_item_catalog, removed, error);
                } else if (const auto receiver = script_receiver_nodes.find(lower_copy(action.receiver));
                           receiver != script_receiver_nodes.end() && receiver->second) {
                    const auto key = gd_to_std(static_cast<godot::String>(
                        receiver->second->get_meta("kagrenac_reference_key")));
                    const auto inventory = m_tes3_container_inventories.find(key);
                    if (inventory != m_tes3_container_inventories.end()) {
                        did_remove = inventory->second.remove(action.item_id, action.item_count,
                            m_tes3_item_catalog, removed, error);
                        if (did_remove) update_inspection_inventory(receiver->second, key);
                    }
                }
                item["ok"] = did_remove;
                item["receiver_is_player"] = player_receiver;
                if (!player_receiver && !did_remove && error.empty())
                    error = "MWScript RemoveItem receiver is not a loaded inventory-bearing reference.";
                if (!did_remove) item["error"] = std_to_gd(error);
                break;
            }
        }
        godot::PackedStringArray buttons;
        for (const auto& button : action.buttons) buttons.push_back(std_to_gd(button));
        item["buttons"] = buttons;
        action_array.push_back(item);
    }
    godot::Dictionary updated_state;
    for (const auto& [name, value] : locals) updated_state[std_to_gd(name)] = value;
    godot::Dictionary updated_journal_state;
    for (const auto& [quest_id, journal_index] : journals)
        updated_journal_state[std_to_gd(quest_id)] = journal_index;
    godot::Dictionary updated_global_state;
    for (const auto& [name, value] : globals)
        updated_global_state[std_to_gd(name)] = value;
    result["ok"] = true;
    result["actions"] = action_array;
    result["local_state"] = updated_state;
    result["journal_state"] = updated_journal_state;
    result["global_state"] = updated_global_state;
    return result;
}

godot::Array GodowindRuntime::get_tes3_player_inventory() const {
    godot::Array result;
    for (const auto& stack : m_tes3_player_inventory.stacks()) {
        godot::Dictionary item;
        item["id"] = std_to_gd(stack.item_id);
        item["count"] = stack.count;
        item["equipped"] = m_tes3_equipment.is_equipped(stack.item_id);
        if (const auto* definition = m_tes3_item_catalog.find(stack.item_id)) {
            item["name"] = std_to_gd(definition->name);
            item["weight"] = definition->weight;
            item["value"] = definition->value;
            item["model_path"] = std_to_gd(definition->model_path);
            item["icon_path"] = std_to_gd(definition->icon_path);
            godot::Array equipped_body_parts;
            for (const auto& part : definition->equipped_body_parts) {
                godot::Dictionary part_data;
                part_data["body_part_index"] = static_cast<int>(part.body_part_index);
                part_data["male_model"] = std_to_gd(part.male_model);
                part_data["female_model"] = std_to_gd(part.female_model);
                equipped_body_parts.push_back(part_data);
            }
            item["equipped_body_parts"] = equipped_body_parts;
            item["kind"] = static_cast<int>(definition->kind);
            item["condition_capacity"] = definition->condition_capacity;
            item["weapon_speed"] = definition->weapon_speed;
            item["weapon_reach"] = definition->weapon_reach;
            item["weapon_type"] = definition->weapon_type;
            item["chop_min"] = definition->chop_min;
            item["chop_max"] = definition->chop_max;
            item["slash_min"] = definition->slash_min;
            item["slash_max"] = definition->slash_max;
            item["thrust_min"] = definition->thrust_min;
            item["thrust_max"] = definition->thrust_max;
            item["armor_rating"] = definition->armor_rating;
            item["armor_type"] = definition->armor_type;
            item["enchantment_capacity"] = definition->enchantment_capacity;
            item["enchantment_id"] = std_to_gd(definition->enchantment_id);
            item["script_id"] = std_to_gd(definition->script_id);
        }
        result.push_back(item);
    }
    return result;
}

godot::Array GodowindRuntime::get_tes3_equipment() const {
    godot::Array result;
    for (const auto& id : m_tes3_equipment.item_ids()) {
        godot::Dictionary entry;
        entry["id"] = std_to_gd(id);
        if (const auto* definition = m_tes3_item_catalog.find(id)) {
            entry["name"] = std_to_gd(definition->name);
            entry["kind"] = static_cast<int64_t>(definition->kind);
        } else entry["name"] = std_to_gd(id);
        result.push_back(entry);
    }
    return result;
}

godot::Dictionary GodowindRuntime::set_tes3_item_equipped(const godot::String& item_id,
                                                            bool equipped) {
    godot::Dictionary result;
    const std::string id = lower_copy(gd_to_std(item_id));
    std::string error;
    if (!m_tes3_equipment.set_item_equipped(id, equipped, m_tes3_player_inventory,
            m_tes3_item_catalog, error)) {
        result["ok"] = false;
        result["error"] = std_to_gd(error);
        return result;
    }
    result["ok"] = true;
    result["equipped"] = equipped;
    result["equipment"] = get_tes3_equipment();
    result["player_inventory"] = get_tes3_player_inventory();
    return result;
}

godot::Array GodowindRuntime::get_tes3_container_inventory(const godot::String& container_key) const {
    godot::Array result;
    const auto found = m_tes3_container_inventories.find(gd_to_std(container_key));
    if (found == m_tes3_container_inventories.end()) return result;
    for (const auto& stack : found->second.stacks()) {
        godot::Dictionary item;
        item["id"] = std_to_gd(stack.item_id);
        item["count"] = stack.count;
        item["owner_id"] = std_to_gd(stack.owner_id);
        item["restocking"] = stack.restocking;
        item["organic"] = stack.organic;
        if (const auto* definition = m_tes3_item_catalog.find(stack.item_id)) {
            item["name"] = std_to_gd(definition->name);
            item["weight"] = definition->weight;
            item["value"] = definition->value;
            item["icon_path"] = std_to_gd(definition->icon_path);
            item["model_path"] = std_to_gd(definition->model_path);
            item["kind"] = static_cast<int>(definition->kind);
        }
        result.push_back(item);
    }
    return result;
}

godot::Dictionary GodowindRuntime::take_tes3_world_item(
        const godot::String& reference_key, const godot::String& item_id) {
    godot::Dictionary result;
    result["ok"] = false;
    if (m_game_id != "tes3" || !m_world_loaded) {
        result["error"] = "Load a Morrowind world before picking up items.";
        return result;
    }
    const auto key = gd_to_std(reference_key);
    const auto id = gd_to_std(item_id);
    if (key.empty() || id.empty()) {
        result["error"] = "The placed item has no stable reference or item ID.";
        return result;
    }
    if (m_tes3_removed_world_items.contains(key)) {
        result["error"] = "That item was already picked up.";
        return result;
    }
    const auto* definition = m_tes3_item_catalog.find(id);
    if (!definition) {
        result["error"] = "That object does not resolve to a Morrowind inventory item.";
        return result;
    }

    auto player_inventory = m_tes3_player_inventory;
    std::string error;
    if (!player_inventory.add({id, 1, {}, {}, {}}, m_tes3_item_catalog, error)) {
        result["error"] = std_to_gd(error);
        return result;
    }
    m_tes3_player_inventory = std::move(player_inventory);
    m_tes3_removed_world_items.insert(key);
    result["ok"] = true;
    result["item_id"] = std_to_gd(id);
    result["item_script_id"] = std_to_gd(definition->script_id);
    result["player_inventory"] = get_tes3_player_inventory();
    return result;
}

godot::Dictionary GodowindRuntime::transfer_tes3_container_item(
        const godot::String& container_key, const godot::String& item_id,
        int32_t count, bool take_from_container) {
    godot::Dictionary result;
    result["ok"] = false;
    if (m_game_id != "tes3" || !m_world_loaded) {
        result["error"] = "Load a Morrowind world before transferring inventory items.";
        return result;
    }
    const auto found = m_tes3_container_inventories.find(gd_to_std(container_key));
    if (found == m_tes3_container_inventories.end()) {
        result["error"] = "That container is no longer loaded.";
        return result;
    }
    const std::string transfer_id = lower_copy(gd_to_std(item_id));
    if (!take_from_container
        && m_tes3_equipment.is_equipped(transfer_id)) {
        result["error"] = "Unequip the item before moving it out of the player inventory.";
        return result;
    }
    std::string error;
    const bool transferred = take_from_container
        ? wraithguard::tes3::transfer_items(found->second, m_tes3_player_inventory,
            transfer_id, count, m_tes3_item_catalog,
            std::numeric_limits<float>::infinity(), error)
        : wraithguard::tes3::transfer_items(m_tes3_player_inventory, found->second,
            transfer_id, count, m_tes3_item_catalog,
            std::numeric_limits<float>::infinity(), error);
    result["ok"] = transferred;
    if (!transferred) result["error"] = std_to_gd(error);
    result["player_inventory"] = get_tes3_player_inventory();
    result["container_inventory"] = get_tes3_container_inventory(container_key);
    if (transferred && take_from_container) {
        if (const auto* definition = m_tes3_item_catalog.find(transfer_id)) {
            result["item_id"] = std_to_gd(definition->id);
            result["item_script_id"] = std_to_gd(definition->script_id);
        }
    }
    return result;
}

godot::Dictionary GodowindRuntime::quick_loot_tes3_container(
        const godot::String& container_key) {
    godot::Dictionary result;
    result["ok"] = false;
    if (m_game_id != "tes3" || !m_world_loaded) {
        result["error"] = "Load a Morrowind world before quick-looting.";
        return result;
    }
    const auto key = gd_to_std(container_key);
    const auto organic = m_tes3_container_organic.find(key);
    if (organic == m_tes3_container_organic.end() || !organic->second) {
        result["error"] = "That object is not an organic Morrowind container.";
        return result;
    }
    const auto found = m_tes3_container_inventories.find(key);
    if (found == m_tes3_container_inventories.end()) {
        result["error"] = "That container is no longer loaded.";
        return result;
    }

    auto container_inventory = found->second;
    auto player_inventory = m_tes3_player_inventory;
    std::int64_t transferred_count = 0;
    godot::Array item_scripts;
    while (!container_inventory.empty()) {
        const auto& next_stack = container_inventory.stacks().front();
        const std::string item_id = next_stack.item_id;
        const int32_t count = next_stack.count;
        std::string error;
        if (!wraithguard::tes3::transfer_items(container_inventory, player_inventory,
                item_id, count, m_tes3_item_catalog,
                std::numeric_limits<float>::infinity(), error)) {
            result["error"] = std_to_gd(error);
            return result;
        }
        transferred_count += count;
        if (const auto* definition = m_tes3_item_catalog.find(item_id);
                definition && !definition->script_id.empty()) {
            godot::Dictionary item_script;
            item_script["item_id"] = std_to_gd(definition->id);
            item_script["script_id"] = std_to_gd(definition->script_id);
            item_scripts.push_back(item_script);
        }
    }

    found->second = std::move(container_inventory);
    m_tes3_player_inventory = std::move(player_inventory);
    result["ok"] = true;
    result["transferred_count"] = transferred_count;
    result["item_scripts"] = item_scripts;
    result["player_inventory"] = get_tes3_player_inventory();
    result["container_inventory"] = get_tes3_container_inventory(container_key);
    return result;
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
    m_loaded_tes4_reference_cells.clear();
    m_model_index = {};
    m_tes3_item_catalog = {};
    m_tes3_player_inventory = {};
    m_tes3_container_inventories.clear();
    m_tes3_container_organic.clear();
    m_tes3_removed_world_items.clear();
    if (m_game_id != "tes3") return load_tes4_plugins(selected_plugins);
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
        m_tes3_item_catalog.rebuild(m_world);
        m_tes3_dialogue_catalog.rebuild(m_world);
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
        if (!parser.parse_layer(reader, m_world, false)) {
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
    m_tes3_item_catalog.rebuild(m_world);
    m_tes3_dialogue_catalog.rebuild(m_world);
    m_world_loaded = loaded > 0;
    godot::UtilityFunctions::print("GodowindRuntime: load order loaded plugins=", loaded,
        " cells=", static_cast<int64_t>(m_world.cells.size()),
        " statics=", static_cast<int64_t>(m_world.statics.size()),
        " bsas=", static_cast<int64_t>(m_bsas.size()));
    return m_world_loaded;
}

bool GodowindRuntime::load_game_for_cell(const godot::PackedStringArray& selected_plugins,
                                         const godot::String& cell_editor_id) {
    m_last_error.clear();
    m_world_loaded = false;
    finish_cell_asset_prefetch();
    if (m_game_id == "tes3") {
        m_last_error = "CELL-scoped load is for TES4-family test starts.";
        return false;
    }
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
    m_loaded_tes4_reference_cells.clear();
    m_model_index = {};
    return load_tes4_plugins(selected_plugins, gd_to_std(cell_editor_id));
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
    if (!parser.parse_layer(reader, m_world, false)) {
        m_last_error = "Could not parse records in Morrowind ESS save.";
        return false;
    }
    keening::tes3::RecordParser::build_indexes(m_world);
    m_model_index.rebuild(m_world);
    m_tes3_item_catalog.rebuild(m_world);
    m_tes3_dialogue_catalog.rebuild(m_world);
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
        m_tes4_world = keening::tes4::WorldData{};
        m_loaded_tes4_reference_cells.clear();
        m_model_index = {};

        // Cache world/cell coordinates, LAND geometry, landscape materials,
        // and base object definitions once. Placed references remain scoped to
        // the requested region and are loaded in one batch before tile builds.
        static const std::set<std::string> terrain_record_types = {
            "WRLD", "CELL", "LAND", "LTEX", "TXST", "REGN", "WTHR", "CLMT", "WATR", "GRAS", "TREE",
            "STAT", "SCOL", "MSTT", "FURN", "CONT", "DOOR", "ACTI", "LIGH", "KEYM", "FLST",
            "WEAP", "AMMO", "ARMO", "ARMA", "CLOT", "BOOK", "ALCH", "INGR", "MISC",
            "NPC_", "CREA", "RACE", "HDPT", "HAIR", "EYES", "BPTD", "CLAS", "FACT", "PACK"
        };
        keening::tes4::RecordParser parser;
        const auto game = m_game_id == "tes4" ? keening::GameId::Tes4
            : m_game_id == "fo3" ? keening::GameId::Fo3 : keening::GameId::Fnv;
        int loaded = 0;
        bool semantic_ok = true;
        for (const auto& name : m_plugin_load_order) {
            const fs::path path = fs::path(m_data_files) / name;
            keening::ESMReader reader;
            if (!reader.load_types(path.string(), terrain_record_types, game)) {
                m_last_error = "Failed to load terrain records from " + name + ": " + reader.last_error();
                return false;
            }
            semantic_ok = parser.parse_layer(reader, m_tes4_world) && semantic_ok;
            ++loaded;
        }
        keening::tes4::RecordParser::build_indexes(m_tes4_world);
        mount_all_bsas();
        if (m_tes4_world.lands.empty()) {
            m_last_error = "No TES4-family LAND records were found in the selected load order.";
            return false;
        }
        godot::UtilityFunctions::print("GodowindRuntime: loaded terrain plugins=", loaded,
            " lands=", static_cast<int64_t>(m_tes4_world.lands.size()),
            " worlds=", static_cast<int64_t>(list_terrain_worldspaces().size()),
            " archives=", static_cast<int64_t>(m_bsas.size()));
        if (!semantic_ok)
            godot::UtilityFunctions::push_warning("GodowindRuntime: some non-terrain semantic records were malformed; valid terrain and definitions remain available.");
        m_last_error.clear();
        m_world_loaded = true;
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
        if (!parser.parse_layer(reader, m_world, false)) {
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

void GodowindRuntime::clear_bsa_archives() {
    m_bsas.clear();
    m_bsa_path.clear();
    m_last_error.clear();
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
            if constexpr (requires { it->icon_path; it->texture_path; })
                icon_path = it->icon_path.empty() ? it->texture_path : it->icon_path;
            else if constexpr (requires { it->icon_path; }) icon_path = it->icon_path;
            else if constexpr (requires { it->texture_path; }) icon_path = it->texture_path;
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

bool GodowindRuntime::mount_all_bsas() {
    return mount_game_bsas(true);
}

bool GodowindRuntime::mount_game_bsas(bool include_all_archives) {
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
    // (for example Fallout - Meshes.bsa). Starting-cell loads can skip
    // unrelated DLC and voice archives, while full loads retain every archive.
    if (m_game_id != "tes3") {
        std::set<std::string> selected_archive_names;
        for (const auto& plugin : m_plugin_load_order) {
            const std::string stem = lower_copy(fs::path(plugin).stem().string());
            selected_archive_names.insert(stem + ".bsa");
        }
        const std::string base_prefix = m_game_id == "tes4" ? "oblivion - " : "fallout - ";
        for (const auto& [key, path] : available) {
            if (!include_all_archives) {
                const bool base_archive = key.rfind(base_prefix, 0) == 0;
                const bool selected_plugin_archive = selected_archive_names.count(key) != 0;
                const bool voice_archive = key.find("voice") != std::string::npos;
                if ((!base_archive && !selected_plugin_archive) || voice_archive) continue;
            }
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

bool GodowindRuntime::play_tes3_dialogue_voice(const godot::String& asset_path_value,
                                               const godot::Vector3& position) {
    m_last_error.clear();
    const std::string asset_path = gd_to_std(asset_path_value);
    if (m_game_id != "tes3" || asset_path.empty()) return false;
    const std::string cache_key = wraithguard::normalize_asset_path(asset_path);
    godot::Ref<godot::AudioStream> audio;
    const auto cached = m_sound_stream_cache.find(cache_key);
    if (cached != m_sound_stream_cache.end()) {
        audio = cached->second;
    } else {
        auto stream = open_asset_stream(asset_path);
        if (!stream || !stream->good()) {
            // Some content writes SNAM as a SOUN record ID rather than a file path.
            return play_sound_effect(asset_path_value, position);
        }
        audio = decode_audio_stream(stream->read_all(), asset_path, false);
        if (!audio.is_valid()) return false;
        m_sound_stream_cache.emplace(cache_key, audio);
    }
    auto* player = memnew(godot::AudioStreamPlayer3D);
    player->set_name(std_to_gd("DialogueVoice_" + sanitize_node_name(asset_path)));
    player->set_stream(audio);
    player->set_max_distance(35.0f);
    player->set_unit_size(8.0f);
    add_child(player);
    player->set_global_position(position);
    player->connect("finished", godot::Callable(player, "queue_free"));
    player->play();
    return true;
}

void GodowindRuntime::on_tes3_trigger_body_entered(godot::Node3D* body,
        const godot::String& object_id, const godot::String& script_id) {
    if (body) emit_signal("tes3_area_triggered", body, object_id, script_id);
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
    godot::PackedStringArray cell_ids;
    cell_ids.push_back(cell_id);
    return start_cells_asset_prefetch(cell_ids, include_transition_destinations);
}

bool GodowindRuntime::start_cells_asset_prefetch(
    const godot::PackedStringArray& cell_ids, bool include_transition_destinations) {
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

    std::string missing_cells_message;
    if (m_game_id == "tes3") {
        std::vector<const keening::tes3::CellRecord*> cells_to_prefetch;
        std::set<std::pair<int, int>> exterior_grids;
        std::set<std::string> seen_cells;
        std::vector<std::string> missing_cells;
        for (int64_t index = 0; index < cell_ids.size(); ++index) {
            const std::string id = gd_to_std(cell_ids[index]);
            if (id.empty() || !seen_cells.insert(lower_copy(id)).second) continue;
            const auto* cell = find_cell(id);
            if (!cell) {
                missing_cells.push_back(id);
                continue;
            }
            cells_to_prefetch.push_back(cell);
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
        }
        // A door's destination neighborhood is the world shown immediately
        // after leaving an interior. Warm those meshes during the intro too.
        for (const auto& [center_x, center_y] : exterior_grids) {
            for (int grid_y = center_y - 1; grid_y <= center_y + 1; ++grid_y) {
                for (int grid_x = center_x - 1; grid_x <= center_x + 1; ++grid_x) {
                    const std::string key = std::to_string(grid_x) + "_" + std::to_string(grid_y);
                    if (const auto* exterior = find_cell(key); exterior && exterior->is_exterior())
                        cells_to_prefetch.push_back(exterior);
                }
            }
        }
        if (cells_to_prefetch.empty()) {
            m_last_error = missing_cells.empty() ? "No cells were supplied for prefetch"
                : "No preloaded cells were found; first missing cell: " + missing_cells.front();
            return false;
        }
        if (!missing_cells.empty()) {
            missing_cells_message = "Preload cells not found in the selected load order: ";
            for (std::size_t index = 0; index < missing_cells.size(); ++index) {
                if (index) missing_cells_message += ", ";
                missing_cells_message += missing_cells[index];
            }
        }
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
    } else {
        using FormID = keening::tes4::FormID;
        std::set<FormID> target_cells;
        std::vector<std::string> missing_cells;
        std::unordered_map<FormID, std::string> model_paths;
        const auto index_models = [&](const auto& records) {
            for (const auto& record : records) {
                if (!record.model_path.empty()) model_paths[record.form_id] = record.model_path;
            }
        };
        index_models(m_tes4_world.statics);
        index_models(m_tes4_world.static_collections);
        index_models(m_tes4_world.movable_statics);
        index_models(m_tes4_world.key_items);
        index_models(m_tes4_world.trees);
        index_models(m_tes4_world.furniture);
        index_models(m_tes4_world.containers);
        index_models(m_tes4_world.doors);
        index_models(m_tes4_world.activators);
        index_models(m_tes4_world.lights);
        index_models(m_tes4_world.weapons);
        index_models(m_tes4_world.armors);
        index_models(m_tes4_world.clothings);
        index_models(m_tes4_world.creatures);
        for (int64_t index = 0; index < cell_ids.size(); ++index) {
            const std::string id = gd_to_std(cell_ids[index]);
            if (id.empty()) continue;
            const size_t separator = id.find('_');
            int parsed_grid_x = 0;
            int parsed_grid_y = 0;
            const auto parse_grid_coordinate = [](std::string_view value, int& output) {
                if (value.empty()) return false;
                const auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), output);
                return error == std::errc{} && end == value.data() + value.size();
            };
            const bool grid_id = separator != std::string::npos &&
                parse_grid_coordinate(std::string_view(id).substr(0, separator), parsed_grid_x) &&
                parse_grid_coordinate(std::string_view(id).substr(separator + 1), parsed_grid_y);
            if (grid_id) {
                const int grid_x = parsed_grid_x;
                const int grid_y = parsed_grid_y;
                const FormID worldspace_id = find_terrain_worldspace(grid_x, grid_y);
                if (worldspace_id == 0) {
                    missing_cells.push_back(id);
                    continue;
                }
                if (!load_tes4_region_cell_content(worldspace_id, grid_x, grid_y,
                        include_transition_destinations ? 1 : 0)) {
                    m_last_error = "Could not read TES4 placed references for prefetch: " + m_last_error;
                    return false;
                }
                const int radius = include_transition_destinations ? 1 : 0;
                for (int y = grid_y - radius; y <= grid_y + radius; ++y) {
                    for (int x = grid_x - radius; x <= grid_x + radius; ++x) {
                        const auto land = m_tes4_world.lands_by_world_grid.find(
                            std::to_string(worldspace_id) + ":" + std::to_string(x) + "_" + std::to_string(y));
                        if (land == m_tes4_world.lands_by_world_grid.end() || !land->second) continue;
                        if (land->second->cell_id != 0) target_cells.insert(land->second->cell_id);
                        for (const FormID ltex_id : land->second->textures) {
                            const auto ltex = std::find_if(m_tes4_world.ltex.begin(), m_tes4_world.ltex.end(),
                                [&](const auto& record) { return record.form_id == ltex_id; });
                            if (ltex == m_tes4_world.ltex.end()) continue;
                            add_uncached_land_texture(ltex->texture_path);
                            if (ltex->texture_set_id == 0) continue;
                            const auto texture_set = std::find_if(m_tes4_world.texture_sets.begin(),
                                m_tes4_world.texture_sets.end(), [&](const auto& record) {
                                    return record.form_id == ltex->texture_set_id;
                                });
                            if (texture_set != m_tes4_world.texture_sets.end()) {
                                for (const auto& texture_path : texture_set->texture_paths)
                                    add_uncached_land_texture(texture_path);
                            }
                        }
                    }
                }
                continue;
            }
            auto cell = m_tes4_world.cells_by_editor_id.find(id);
            if (cell == m_tes4_world.cells_by_editor_id.end()) {
                cell = std::find_if(m_tes4_world.cells_by_editor_id.begin(),
                    m_tes4_world.cells_by_editor_id.end(), [&](const auto& entry) {
                        return lower_copy(entry.first) == lower_copy(id);
                    });
            }
            if (cell == m_tes4_world.cells_by_editor_id.end() || !cell->second) {
                missing_cells.push_back(id);
                continue;
            }
            target_cells.insert(cell->second->form_id);
        }
        for (const FormID cell_id : target_cells) {
            const auto cell = m_tes4_world.cells_by_id.find(cell_id);
            if (cell == m_tes4_world.cells_by_id.end() || !cell->second) continue;
            for (const auto& reference : cell->second->references) {
                const FormID base = reference.base_form_id;
                if (const auto model = model_paths.find(base); model != model_paths.end())
                    add_uncached_mesh(model->second);
                if (const auto actor = m_tes4_world.creatures_by_id.find(base);
                    actor != m_tes4_world.creatures_by_id.end() && actor->second)
                    add_uncached_mesh(wraithguard::tes4::actor_definition(*actor->second).model_path);
                if (const auto actor = m_tes4_world.npcs_by_id.find(base);
                    actor != m_tes4_world.npcs_by_id.end() && actor->second) {
                    const auto definition = wraithguard::tes4::actor_definition(*actor->second);
                    add_uncached_mesh(definition.model_path);
                    const auto appearance = wraithguard::tes4::resolve_npc_appearance(
                        m_tes4_world, *actor->second);
                    for (const auto& part : appearance.model_parts) add_uncached_mesh(part.model_path);
                }
                if (const auto collection = m_tes4_world.static_collections_by_id.find(base);
                    collection != m_tes4_world.static_collections_by_id.end() && collection->second) {
                    for (const auto& part : collection->second->parts) {
                        const auto stat = m_tes4_world.statics_by_id.find(part.static_id);
                        if (stat != m_tes4_world.statics_by_id.end() && stat->second)
                            add_uncached_mesh(stat->second->model_path);
                    }
                }
            }
        }
        if (target_cells.empty()) {
            m_last_error = missing_cells.empty() ? "No TES4 cells were found for asset prefetch"
                : "TES4 cells were not found for asset prefetch; first missing cell: " + missing_cells.front();
            return false;
        }
        if (!missing_cells.empty()) {
            missing_cells_message = "Some TES4 prefetch cells were not found: ";
            for (size_t i = 0; i < missing_cells.size(); ++i) {
                if (i) missing_cells_message += ", ";
                missing_cells_message += missing_cells[i];
            }
        }
    }
    std::vector<std::string> paths(unique_paths.begin(), unique_paths.end());
    {
        const std::lock_guard<std::mutex> lock(m_cell_prefetch_mutex);
        m_prefetched_asset_bytes.clear();
        m_cell_prefetch_item.clear();
        m_cell_prefetch_error = missing_cells_message;
    }
    m_cell_prefetch_current.store(0);
    m_cell_prefetch_total.store(static_cast<int>(paths.size()));
    m_cell_prefetch_running.store(true);
    std::vector<std::string> prefetch_roots;
    prefetch_roots.push_back(gd_to_std(godot::ProjectSettings::get_singleton()->globalize_path(
        "res://data_files/" + std_to_gd(m_game_id))));
    prefetch_roots.push_back((fs::path(gd_to_std(godot::OS::get_singleton()->get_user_data_dir())) /
        "data_files" / m_game_id).string());
    prefetch_roots.push_back(m_data_files);
    const bool scan_nif_dependencies = m_game_id == "tes3";
    m_cell_prefetch_thread = std::thread([this, paths = std::move(paths),
                                           prefetch_roots = std::move(prefetch_roots),
                                           scan_nif_dependencies]() mutable {
        try {
            constexpr size_t max_prefetch_bytes = 128u * 1024u * 1024u;
            size_t prefetched_bytes = 0;
            std::set<std::string> unique(paths.begin(), paths.end());
            const auto note_prefetch_issue = [&](const std::string& message) {
                const std::lock_guard<std::mutex> lock(m_cell_prefetch_mutex);
                if (m_cell_prefetch_error.empty()) m_cell_prefetch_error = message;
            };
            const auto open_prefetch_stream = [&](const std::string& asset_path) -> sunder::ByteStreamPtr {
                const auto keys = wraithguard::asset_lookup_keys(asset_path);
                std::error_code ec;
                for (const auto& candidate : keys) {
                    std::string relative = candidate;
                    std::replace(relative.begin(), relative.end(), '\\', '/');
                    for (const auto& root : prefetch_roots) {
                        const fs::path path = fs::path(root) / fs::path(relative);
                        ec.clear();
                        if (fs::is_regular_file(path, ec)) {
                            auto stream = sunder::stream_file(path.string());
                            if (stream && stream->good()) return stream;
                        }
                    }
                }
                for (auto archive = m_bsas.rbegin(); archive != m_bsas.rend(); ++archive) {
                    if (!*archive || !(*archive)->is_open()) continue;
                    for (const auto& candidate : keys) {
                        if (!(*archive)->has_file(candidate)) continue;
                        auto stream = (*archive)->open_entry(candidate);
                        if (stream && stream->good()) return stream;
                    }
                }
                return {};
            };
            const auto read_bounded = [](sunder::ByteStream& stream, size_t limit) {
                std::vector<uint8_t> bytes;
                const uint64_t size = stream.size();
                const uint64_t offset = stream.tell();
                if (size > offset && size - offset > limit) return bytes;
                if (size > offset) bytes.reserve(static_cast<size_t>(size - offset));
                std::array<uint8_t, 64u * 1024u> chunk{};
                while (true) {
                    const size_t remaining = limit - bytes.size();
                    if (remaining == 0) {
                        uint8_t extra = 0;
                        if (stream.read(&extra, 1) > 0) bytes.clear();
                        break;
                    }
                    const size_t count = stream.read(chunk.data(), std::min(chunk.size(), remaining));
                    if (count == 0) break;
                    bytes.insert(bytes.end(), chunk.begin(), chunk.begin() + static_cast<std::ptrdiff_t>(count));
                }
                return bytes;
            };
            for (size_t index = 0; index < paths.size(); ++index) {
                const auto& path = paths[index];
                {
                    const std::lock_guard<std::mutex> lock(m_cell_prefetch_mutex);
                    m_cell_prefetch_item = path;
                }
                try {
                    auto stream = open_prefetch_stream(path);
                    if (stream && stream->good()) {
                        auto bytes = read_bounded(*stream, max_prefetch_bytes);
                        if (!bytes.empty()) {
                            if (scan_nif_dependencies && lower_copy(path).ends_with(".nif")) {
                                try {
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
                                } catch (const std::exception& error) {
                                    note_prefetch_issue("Could not scan NIF texture references in " + path +
                                        ": " + error.what());
                                } catch (...) {
                                    note_prefetch_issue("Could not scan NIF texture references in " + path);
                                }
                            }
                            if (bytes.size() <= max_prefetch_bytes - prefetched_bytes) {
                                prefetched_bytes += bytes.size();
                                const std::lock_guard<std::mutex> lock(m_cell_prefetch_mutex);
                                m_prefetched_asset_bytes.emplace(wraithguard::normalize_asset_path(path),
                                    std::move(bytes));
                            }
                        }
                    }
                } catch (const std::exception& error) {
                    note_prefetch_issue("Could not prefetch asset " + path + ": " + error.what());
                } catch (...) {
                    note_prefetch_issue("Could not prefetch asset: " + path);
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
    s += " cells=" + std::to_string(m_game_id == "tes3" ? m_world.cells.size() : m_tes4_world.cells.size());
    s += " statics=" + std::to_string(m_game_id == "tes3" ? m_world.statics.size() :
        m_tes4_world.statics.size() + m_tes4_world.static_collections.size() +
        m_tes4_world.movable_statics.size());
    s += " lands=" + std::to_string(m_game_id == "tes3" ? m_world.lands.size() : m_tes4_world.lands.size());
    s += " ltex=" + std::to_string(m_game_id == "tes3" ? m_world.ltex.size() : m_tes4_world.ltex.size());
    return std_to_gd(s);
}

int GodowindRuntime::get_cell_count() const {
    return static_cast<int>(m_game_id == "tes3" ? m_world.cells.size() : m_tes4_world.cells.size());
}

int GodowindRuntime::get_static_count() const {
    return static_cast<int>(m_game_id == "tes3" ? m_world.statics.size() :
        m_tes4_world.statics.size() + m_tes4_world.static_collections.size() +
        m_tes4_world.movable_statics.size());
}

int GodowindRuntime::get_land_count() const {
    return static_cast<int>(m_game_id == "tes3" ? m_world.lands.size() : m_tes4_world.lands.size());
}

int GodowindRuntime::get_ltex_count() const {
    return static_cast<int>(m_game_id == "tes3" ? m_world.ltex.size() : m_tes4_world.ltex.size());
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
    if (!m_data_files.empty()) {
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
    }

    // Oblivion and the Fallout games keep their loading artwork in BSA files.
    // The title menu has already mounted its game archives before New Game;
    // expose only actual loading illustrations, not frame/UI textures.
    std::vector<std::string> archived;
    for (const auto& archive : m_bsas) {
        if (!archive || !archive->is_open()) continue;
        for (std::string path : archive->list_files()) {
            std::replace(path.begin(), path.end(), '\\', '/');
            const std::string key = lower_copy(path);
            const auto loading_dir = key.find("textures/menus/loading/");
            const auto extension = key.find_last_of('.');
            if (loading_dir == std::string::npos || key.find("/load_", loading_dir) == std::string::npos ||
                extension == std::string::npos || key.substr(extension) != ".dds")
                continue;
            archived.push_back(std::move(path));
        }
    }
    std::sort(archived.begin(), archived.end());
    archived.erase(std::unique(archived.begin(), archived.end()), archived.end());
    for (const auto& path : archived) out.append(std_to_gd(path));
    return out;
}

godot::Ref<godot::Image> GodowindRuntime::load_splash_image(const godot::String& path) {
    m_last_error.clear();
    const std::string asset_path = gd_to_std(path);
    auto stream = open_asset_stream(asset_path);
    if (!stream || !stream->good()) {
        m_last_error = "Splash image was not found";
        return {};
    }
    const std::vector<uint8_t> bytes = stream->read_all();
    godot::Ref<godot::Image> image = image_texture_from_bytes(bytes, asset_path);
    if (!image.is_valid() || image->is_empty()) {
        m_last_error = "Splash image could not be decoded";
        return {};
    }
    return image;
}

} // namespace godowind
