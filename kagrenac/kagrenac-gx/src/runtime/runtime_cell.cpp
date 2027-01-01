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
#include <godot_cpp/classes/bone_attachment3d.hpp>
#include <godot_cpp/classes/skeleton3d.hpp>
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
#include <wraithguard/tes3_transform.hpp>

#include <algorithm>
#include <array>
#include <cctype>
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



std::string sanitize_node_name(std::string s) {
    for (char& c : s) {
        if (c == '/' || c == '\\' || c == ':' || c == '%' || c == '"' || c == '.' || c == ' ')
            c = '_';
    }
    if (s.empty()) s = "ref";
    if (s.size() > 48) s.resize(48);
    return s;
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
        godot::PackedByteArray region_sound_chances;
        for (const auto chance : region.sound_chances) region_sound_chances.push_back(chance);
        node->set_meta("tes3_region_sound_chances", region_sound_chances);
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



} // namespace

godot::Node3D* GodowindRuntime::build_tes3_player_preview(const godot::String& race_id,
                                                           bool female,
                                                           const godot::String& head_id,
                                                           const godot::String& hair_id) {
    if (m_game_id != "tes3" || !m_world_loaded) return nullptr;
    wraithguard::tes3::CharacterCatalog characters;
    characters.rebuild(m_world);
    std::map<std::uint8_t, wraithguard::tes3::ActorBodyPart> selected;
    for (auto& part : characters.player_body_parts(gd_to_std(race_id), female))
        selected[part.part] = std::move(part);
    const auto apply_head_or_hair = [&](const godot::String& requested_id, std::uint8_t slot) {
        const auto wanted = lower_copy(gd_to_std(requested_id));
        if (wanted.empty()) return;
        const auto found = std::find_if(m_world.body_parts.begin(), m_world.body_parts.end(),
            [&](const auto& part) {
                return lower_copy(part.editor_id) == wanted && part.part == slot
                    && part.part_type == 0 && part.vampire == 0;
            });
        if (found == m_world.body_parts.end() || found->model_path.empty()) return;
        const auto base = selected.find(slot);
        const auto attachment = base == selected.end()
            ? std::string{} : base->second.attachment_bone;
        selected[slot] = {slot, found->editor_id, found->model_path, attachment};
    };
    apply_head_or_hair(head_id, 0);
    apply_head_or_hair(hair_id, 1);
    for (const auto& item_id : m_tes3_equipment.item_ids()) {
        const auto* item = m_tes3_item_catalog.find(item_id);
        if (!item || (item->kind != wraithguard::tes3::ItemKind::Armor
                && item->kind != wraithguard::tes3::ItemKind::Clothing)) continue;
        for (const auto& body_part : item->equipped_body_parts) {
            if (body_part.body_part_index > std::numeric_limits<std::uint8_t>::max()) continue;
            const auto slot = static_cast<std::uint8_t>(body_part.body_part_index);
            const auto base = selected.find(slot);
            const auto model = female ? body_part.female_model : body_part.male_model;
            if (model.empty()) continue;
            selected[slot] = {slot, item->id + "_preview_" + std::to_string(slot), model,
                base == selected.end() ? std::string{} : base->second.attachment_bone};
        }
    }

    auto* root = memnew(godot::Node3D);
    root->set_name("TES3PlayerPreview");
    godot::Ref<wraithguard::AssetBuilder> builder;
    builder.instantiate();
    godot::Skeleton3D* skeleton = nullptr;
    std::unordered_map<std::string, godot::BoneAttachment3D*> attachments;
    std::vector<uint8_t> animation_bytes;
    bool animation_loaded = false;
    const auto load_animation = [&]() {
        if (animation_loaded) return;
        animation_loaded = true;
        auto stream = open_asset_stream("meshes/xbase_anim.kf");
        if (stream && stream->good()) animation_bytes = stream->read_all();
    };
    const auto texture_resolver = [&](const std::string& texture_path) {
        auto stream = open_asset_stream(texture_path);
        return stream && stream->good() ? stream->read_all() : std::vector<uint8_t>{};
    };
    for (const auto& [slot, part] : selected) {
        (void)slot;
        auto stream = open_asset_stream(part.model_path);
        if (!stream || !stream->good()) continue;
        const auto bytes = stream->read_all();
        if (bytes.empty()) continue;
        godot::PackedByteArray packed;
        packed.resize(static_cast<int64_t>(bytes.size()));
        std::memcpy(packed.ptrw(), bytes.data(), bytes.size());
        std::string failure;
        auto* rig = builder->build_rigged_nif_bytes_with_textures(packed,
            std_to_gd(part.model_path), texture_resolver);
        if (rig) {
            load_animation();
            if (!animation_bytes.empty()) {
                godot::PackedByteArray animation;
                animation.resize(static_cast<int64_t>(animation_bytes.size()));
                std::memcpy(animation.ptrw(), animation_bytes.data(), animation_bytes.size());
                builder->add_kf_animations(rig, animation, "Idle");
            }
            root->add_child(rig);
            continue;
        }
        failure = gd_to_std(builder->last_error());
        if (!failure.empty() && failure != "NIF contains no skin instances") continue;
        auto mesh = builder->build_nif_bytes_with_textures(packed,
            std_to_gd(part.model_path), texture_resolver);
        if (!mesh.is_valid() || mesh->get_surface_count() == 0) continue;
        godot::Node3D* parent = root;
        if (!part.attachment_bone.empty()) {
            if (!skeleton) {
                auto skeleton_stream = open_asset_stream("meshes/xbase_anim.nif");
                if (skeleton_stream && skeleton_stream->good()) {
                    const auto skeleton_bytes = skeleton_stream->read_all();
                    godot::PackedByteArray skeleton_data;
                    skeleton_data.resize(static_cast<int64_t>(skeleton_bytes.size()));
                    std::memcpy(skeleton_data.ptrw(), skeleton_bytes.data(), skeleton_bytes.size());
                    auto* skeleton_root = builder->build_skeleton_nif_bytes(
                        skeleton_data, "TES3PlayerPreviewSkeleton");
                    skeleton = skeleton_root
                        ? godot::Object::cast_to<godot::Skeleton3D>(
                            skeleton_root->get_node_or_null("Skeleton3D")) : nullptr;
                    if (skeleton) {
                        root->add_child(skeleton_root);
                        load_animation();
                        if (!animation_bytes.empty()) {
                            godot::PackedByteArray animation;
                            animation.resize(static_cast<int64_t>(animation_bytes.size()));
                            std::memcpy(animation.ptrw(), animation_bytes.data(), animation_bytes.size());
                            builder->add_kf_animations(skeleton_root, animation, "Idle");
                        }
                    }
                }
            }
            if (skeleton) {
                auto found = attachments.find(part.attachment_bone);
                if (found == attachments.end()
                        && skeleton->find_bone(std_to_gd(part.attachment_bone)) >= 0) {
                    auto* attachment = memnew(godot::BoneAttachment3D);
                    attachment->set_bone_name(std_to_gd(part.attachment_bone));
                    skeleton->add_child(attachment);
                    found = attachments.emplace(part.attachment_bone, attachment).first;
                }
                if (found != attachments.end()) parent = found->second;
            }
        }
        auto* instance = memnew(godot::MeshInstance3D);
        instance->set_name(std_to_gd("Preview_" + part.record_id));
        instance->set_mesh(mesh);
        parent->add_child(instance);
    }
    return root;
}

godot::Node3D* GodowindRuntime::build_tes3_item_preview(const godot::String& item_id) {
    if (m_game_id != "tes3" || !m_world_loaded) return nullptr;
    const auto* item = m_tes3_item_catalog.find(gd_to_std(item_id));
    if (!item || item->model_path.empty()) return nullptr;
    auto stream = open_asset_stream(item->model_path);
    if (!stream || !stream->good()) return nullptr;
    const auto bytes = stream->read_all();
    if (bytes.empty()) return nullptr;
    godot::PackedByteArray packed;
    packed.resize(static_cast<int64_t>(bytes.size()));
    std::memcpy(packed.ptrw(), bytes.data(), bytes.size());
    godot::Ref<wraithguard::AssetBuilder> builder;
    builder.instantiate();
    auto mesh = builder->build_nif_bytes_with_textures(packed, std_to_gd(item->model_path),
        [&](const std::string& texture_path) {
            auto texture_stream = open_asset_stream(texture_path);
            return texture_stream && texture_stream->good()
                ? texture_stream->read_all() : std::vector<uint8_t>{};
        });
    if (!mesh.is_valid() || mesh->get_surface_count() == 0) return nullptr;
    const godot::AABB bounds = mesh->get_aabb();
    const auto dimensions = bounds.get_size();
    const double largest = std::max({std::abs(dimensions.x), std::abs(dimensions.y),
                                     std::abs(dimensions.z)});
    if (!std::isfinite(largest) || largest <= 0.0001) return nullptr;
    auto* root = memnew(godot::Node3D);
    root->set_name("TES3ItemPreview");
    root->set_scale(godot::Vector3(static_cast<real_t>(0.82 / largest),
        static_cast<real_t>(0.82 / largest), static_cast<real_t>(0.82 / largest)));
    auto* instance = memnew(godot::MeshInstance3D);
    instance->set_mesh(mesh);
    instance->set_position(-bounds.get_center());
    root->add_child(instance);
    return root;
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
    std::vector<uint8_t> actor_animation_bytes;
    bool actor_animation_loaded = false;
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
    const auto load_rigged_model = [&](const std::string& path, const std::string& object_id,
                                       std::string& failure)
        -> godot::Node3D* {
        failure.clear();
        if (!builder.is_valid()) {
            failure = "Wraithguard Godot adapter unavailable";
            return nullptr;
        }
        auto bytes = take_prefetched_asset_bytes(path);
        if (bytes.empty()) {
            auto stream = open_asset_stream(path);
            if (stream && stream->good()) bytes = stream->read_all();
        }
        if (bytes.empty()) {
            failure = "Asset missing or unreadable";
            return nullptr;
        }
        godot::PackedByteArray gd_bytes;
        gd_bytes.resize(static_cast<int64_t>(bytes.size()));
        std::memcpy(gd_bytes.ptrw(), bytes.data(), bytes.size());
        auto* rig = builder->build_rigged_nif_bytes_with_textures(gd_bytes, std_to_gd(path),
            [&](const std::string& texture_path) {
                auto prefetched = take_prefetched_asset_bytes(texture_path);
                if (!prefetched.empty()) return prefetched;
                auto stream = open_asset_stream(texture_path);
                if (stream && stream->good()) return stream->read_all();
                add_missing_asset("Texture " + texture_path + " (skinned mesh " + path +
                                  ", object " + object_id + ")");
                return std::vector<uint8_t>{};
            });
        if (!rig) failure = gd_to_std(builder->last_error());
        return rig;
    };
    const auto load_actor_animation = [&]() {
        if (actor_animation_loaded) return;
        actor_animation_loaded = true;
        auto animation_stream = open_asset_stream("meshes/xbase_anim.kf");
        if (animation_stream && animation_stream->good())
            actor_animation_bytes = animation_stream->read_all();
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
        std::uint16_t ai_hello = 0;
        std::string race_id;
        std::string class_id;
        std::string faction_id;
        std::int32_t disposition = -1;
        std::int32_t faction_rank = -1;
        std::int32_t gender = -1;
        std::int32_t level = 1;
        std::int32_t reputation = 0;
        std::vector<std::pair<std::string, int32_t>> inventory;
        std::vector<keening::tes3::ContainerItem> container_items;
        bool organic_container = false;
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
            if constexpr (requires { record.items; record.organic; }) {
                target.organic_container = record.organic != 0;
                for (const auto& item : record.items)
                    target.container_items.push_back(item);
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
            if constexpr (requires { record.ai_hello; }) target.ai_hello = record.ai_hello;
            if constexpr (requires { record.race_id; record.class_id; record.faction_id;
                                     record.attributes.disposition; record.faction_rank; record.female; }) {
                target.race_id = record.race_id;
                target.class_id = record.class_id;
                target.faction_id = record.faction_id;
                target.disposition = record.attributes.disposition;
                target.faction_rank = record.faction_rank;
                target.gender = record.female ? 1 : 0;
            }
            if constexpr (requires { record.attributes.level; record.attributes.reputation; }) {
                target.level = record.attributes.level;
                target.reputation = record.attributes.reputation;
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
        const auto& ref = resolved_reference.reference;
        ++reference_index;
        std::string progress_item = ref.object_id;
        if (!resolved_reference.model_path.empty())
            progress_item += " — " + resolved_reference.model_path;
        report_load_progress(this, "CELL " + (cell->editor_id.empty() ? id : cell->editor_id),
                             progress_item, reference_index,
                             static_cast<int>(portable_cell.references.size()));
        const std::string reference_key = ref.source_plugin + ":"
            + std::to_string(ref.refr_index) + ":"
            + (cell->is_interior ? cell->editor_id : cell->grid_key());
        if (m_tes3_removed_world_items.contains(reference_key)) continue;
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
        mi->set_meta("kagrenac_reference_key", std_to_gd(reference_key));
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
            && (wraithguard::normalize_asset_path(modl) == "meshes/editormarker.nif"
                || object_key.rfind("sound_", 0) == 0
                || lower_copy(info->script).rfind("sound_", 0) == 0);
        const bool collision_marker = object_key.find("collision") != std::string::npos
            && wraithguard::normalize_asset_path(modl).find("editormarker_box_01.nif") != std::string::npos;
        if (sound_emitter_placeholder) {
            mi->set_meta("kagrenac_editor_placeholder", true);
            mi->set_visible(false);
            modl.clear();
            auto* dot = make_debug_marker(n + "_SoundMarker", xf,
                godot::Color(1.0f, 0.16f, 0.12f), "sound", m_debug_mode, {});
            dot->set_scale(dot->get_scale() * 0.5f);
            dot->set_layer_mask(1u << 19);
            root->add_child(dot);
        }
        if (collision_marker) {
            mi->set_meta("kagrenac_editor_placeholder", true);
            mi->set_visible(false);
        }
        const std::string effective_script = !ref.script_id.empty()
            ? ref.script_id : info ? info->script : std::string{};
        mi->set_meta("tes3_script_id", std_to_gd(effective_script));
        if (!effective_script.empty()) {
            mi->add_to_group("kagrenac_scripted_reference");
        }
        const bool actor = info && (info->kind == "actor" || info->kind == "creature");
        const bool small_map_excluded = actor || (info && info->kind == "item");
        if (small_map_excluded || marker) mi->set_layer_mask(1u << 19);
        if (actor) {
            mi->set_meta("kagrenac_actor_kind", std_to_gd(info->kind));
            mi->set_meta("kagrenac_actor_name", std_to_gd(info->name));
            mi->set_meta("kagrenac_model_scale", actor_scale);
            mi->set_meta("kagrenac_disposition", info->disposition);
            mi->add_to_group("kagrenac_actor");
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
        godot::AABB actor_body_bounds;
        bool has_actor_body_bounds = false;
        godot::Node3D* actor_skeleton_root = nullptr;
        godot::Skeleton3D* actor_skeleton = nullptr;
        std::unordered_map<std::string, godot::BoneAttachment3D*> actor_attachments;
        const bool actor_uses_body_parts = actor && info->kind == "actor"
            && !resolved_reference.actor_body_parts.empty();
        if (!modl.empty()) {
            mi->set_meta("modl", std_to_gd(modl));
            ++with_modl;
        }
        if (!modl.empty() && !actor_uses_body_parts) {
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
        if (actor_uses_body_parts) {
            godot::PackedStringArray loaded_parts;
            for (const auto& body_part : resolved_reference.actor_body_parts) {
                std::string rig_failure;
                auto* rigged_part = load_rigged_model(body_part.model_path,
                    ref.object_id + ":" + body_part.record_id, rig_failure);
                if (rigged_part) {
                    load_actor_animation();
                    if (!actor_animation_bytes.empty()) {
                        godot::PackedByteArray animation_data;
                        animation_data.resize(static_cast<int64_t>(actor_animation_bytes.size()));
                        std::memcpy(animation_data.ptrw(), actor_animation_bytes.data(), actor_animation_bytes.size());
                        builder->add_kf_animations(rigged_part, animation_data, "Idle");
                    }
                    rigged_part->set_name(std_to_gd("BodyPart_" + sanitize_node_name(body_part.record_id)));
                    rigged_part->set_meta("tes3_body_part_id", std_to_gd(body_part.record_id));
                    rigged_part->set_meta("modl", std_to_gd(body_part.model_path));
                    rigged_part->set_meta("nif_decoded", true);
                    rigged_part->set_meta("asset_streamed_in_memory", true);
                    auto* rigged_mesh = godot::Object::cast_to<godot::MeshInstance3D>(
                        rigged_part->get_node_or_null("SkinnedMesh"));
                    if (rigged_mesh) {
                        const auto part_bounds = rigged_mesh->get_aabb();
                        if (!has_actor_body_bounds) {
                            actor_body_bounds = part_bounds;
                            has_actor_body_bounds = true;
                        } else {
                            actor_body_bounds = actor_body_bounds.merge(part_bounds);
                        }
                    }
                    mi->add_child(rigged_part);
                    loaded_parts.push_back(std_to_gd(body_part.record_id));
                    actor_body_loaded = true;
                    ++streamed;
                    continue;
                }
                // Static BODY meshes are valid for vanilla assets with no
                // skin instances. A failed rigged NIF must never fall through
                // to static rendering, which draws skin-space vertices in the
                // wrong pose and recreates the ground-pile regression.
                if (!rig_failure.empty() && rig_failure != "NIF contains no skin instances") {
                    add_missing_asset("Rigged NPC body part " + body_part.record_id + " ("
                        + body_part.model_path + ", " + rig_failure + ")");
                    continue;
                }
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
                godot::Node3D* part_parent = mi;
                if (!body_part.attachment_bone.empty()) {
                    if (!actor_skeleton_root) {
                        auto skeleton_stream = open_asset_stream("meshes/xbase_anim.nif");
                        if (skeleton_stream && skeleton_stream->good()) {
                            const auto skeleton_bytes = skeleton_stream->read_all();
                            godot::PackedByteArray packed_skeleton;
                            packed_skeleton.resize(static_cast<int64_t>(skeleton_bytes.size()));
                            if (!skeleton_bytes.empty())
                                std::memcpy(packed_skeleton.ptrw(), skeleton_bytes.data(), skeleton_bytes.size());
                            actor_skeleton_root = builder->build_skeleton_nif_bytes(
                                packed_skeleton, std_to_gd(ref.object_id + ":ActorSkeleton"));
                            if (actor_skeleton_root) {
                                actor_skeleton = godot::Object::cast_to<godot::Skeleton3D>(
                                    actor_skeleton_root->get_node_or_null("Skeleton3D"));
                                if (actor_skeleton) {
                                    mi->add_child(actor_skeleton_root);
                                    load_actor_animation();
                                    if (!actor_animation_bytes.empty()) {
                                        godot::PackedByteArray animation_data;
                                        animation_data.resize(static_cast<int64_t>(actor_animation_bytes.size()));
                                        std::memcpy(animation_data.ptrw(), actor_animation_bytes.data(), actor_animation_bytes.size());
                                        builder->add_kf_animations(actor_skeleton_root, animation_data, "Idle");
                                    }
                                }
                            }
                        }
                    }
                    if (actor_skeleton) {
                        auto attachment_it = actor_attachments.find(body_part.attachment_bone);
                        if (attachment_it == actor_attachments.end()) {
                            const godot::String bone_name = std_to_gd(body_part.attachment_bone);
                            const int32_t bone_index = actor_skeleton->find_bone(bone_name);
                            if (bone_index >= 0) {
                                auto* attachment = memnew(godot::BoneAttachment3D);
                                attachment->set_name(std_to_gd("Attach_" + sanitize_node_name(body_part.attachment_bone)));
                                attachment->set_bone_name(bone_name);
                                actor_skeleton->add_child(attachment);
                                attachment_it = actor_attachments.emplace(body_part.attachment_bone, attachment).first;
                            }
                        }
                        if (attachment_it != actor_attachments.end()) {
                            part_parent = attachment_it->second;
                            const int32_t bone_index = actor_skeleton->find_bone(
                                std_to_gd(body_part.attachment_bone));
                            if (bone_index >= 0) {
                                // build_mesh() has already baked the BODY NIF's
                                // node hierarchy into model-root coordinates.
                                // BoneAttachment3D contributes the target bone's
                                // pose, so cancel its rest transform here. At rest
                                // the vertices stay in the actor's model space;
                                // subsequent animation then moves them with the
                                // correct bone instead of adding its offset twice.
                                part_instance->set_transform(
                                    actor_skeleton->get_bone_global_rest(bone_index).affine_inverse());
                            }
                        }
                    }
                }
                part_parent->add_child(part_instance);
                const auto part_bounds = part_mesh->get_aabb();
                if (!has_actor_body_bounds) {
                    actor_body_bounds = part_bounds;
                    has_actor_body_bounds = true;
                } else {
                    actor_body_bounds = actor_body_bounds.merge(part_bounds);
                }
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
        } else if (!modl.empty() && !actor_uses_body_parts) {
            const auto failure = failed_meshes.find(wraithguard::normalize_asset_path(modl));
            const std::string diagnostic = modl + ": " + (failure == failed_meshes.end()
                ? "Model loader unavailable" : failure->second);
            mi->set_meta("nif_decode_error", std_to_gd(diagnostic));
            const bool sound_emitter_ref = resolved_reference.sound.has_value();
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
        if (actor) {
            const float local_ground_offset = actor_body_loaded && has_actor_body_bounds
                ? actor_body_bounds.position.y
                : mesh.is_valid() ? mesh->get_aabb().position.y : 0.0f;
            mi->set_meta("kagrenac_ground_snap_offset", local_ground_offset * world_scale);
        }
        mi->set_meta("tes3_inventory_count", static_cast<int64_t>(ref.inventory.size()));

        const bool teleports = resolved_reference.has_transition;
        const bool door = info && info->kind == "door";
        const bool activator = info && info->kind == "activator";
        const bool selectable = !marker && !collision_marker && !sound_emitter_placeholder
            && (teleports || door || (activator && !resolved_reference.sound) || !effective_script.empty()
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
                // Physical collision uses layer 1. Enable layer 2 below only
                // when this body also has explicit inspection metadata; scenery
                // and invisible collision markers must not block the HUD ray.
                body->set_collision_layer(1);
                body->set_collision_mask(0);
                body->set_name(std_to_gd(n + "_Collision"));
                body->set_transform(actor ? godot::Transform3D() : xf);
                if (actor) body->add_to_group("kagrenac_actor_collision");
                auto* shape_node = memnew(godot::CollisionShape3D);
                shape_node->set_meta("kagrenac_debug_collision", true);
                shape_node->set_visible(m_debug_mode);
                if (actor && actor_body_loaded && faces.is_empty()) {
                    godot::Ref<godot::CapsuleShape3D> shape;
                    shape.instantiate();
                    const auto body_size = has_actor_body_bounds
                        ? actor_body_bounds.size : godot::Vector3(0.64f, 1.7f, 0.64f);
                    const bool valid_bounds = has_actor_body_bounds
                        && std::isfinite(body_size.x) && std::isfinite(body_size.y)
                        && std::isfinite(body_size.z) && body_size.x > 0.05f
                        && body_size.y > 0.1f && body_size.z > 0.05f
                        && body_size.y < 5.0f;
                    const float radius = valid_bounds
                        ? std::clamp(std::max(body_size.x, body_size.z) * 0.35f, 0.18f, 0.48f)
                        : 0.32f;
                    const float height = valid_bounds
                        ? std::max(body_size.y, radius * 2.0f) : 1.7f;
                    shape->set_radius(radius);
                    shape->set_height(height);
                    shape_node->set_position(valid_bounds
                        ? actor_body_bounds.position + body_size * 0.5f
                        : godot::Vector3(0, 0.85f, 0));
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
                if (actor) mi->add_child(body);
                else root->add_child(body);
            }
        }

        // Keep the interaction target separate from NIF physical collision.
        // TES3 meshes often contain collision geometry whose bounds are offset
        // from the visible mesh (notably irregular containers and scripted
        // scenery). Using that StaticBody for the HUD ray makes the prompt
        // appear beside the object even though movement collision is correct.
        // A render-bounds Area3D gives activation a stable target while the
        // physical body remains on layer 1.
        const bool needs_render_interaction_target = selectable && solid && !actor
            && !door && !teleports;
        if (selectable && (!hit_target || needs_render_interaction_target)) {
            auto* area = memnew(godot::Area3D);
            area->set_name(std_to_gd(n + "_Target"));
            area->set_transform(actor ? godot::Transform3D() : xf);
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
            if (actor) mi->add_child(area);
            else root->add_child(area);
            hit_target = area;
        }
        const bool script_trigger_volume = !effective_script.empty()
            && (collision_marker || object_key.find("trigger") != std::string::npos);
        if (script_trigger_volume) {
            auto* trigger = memnew(godot::Area3D);
            trigger->set_name(std_to_gd(n + "_ScriptTrigger"));
            trigger->set_transform(xf);
            trigger->set_collision_layer(0);
            trigger->set_collision_mask(1);
            trigger->set_monitoring(true);
            trigger->set_meta("kagrenac_script_trigger", true);
            trigger->set_meta("kagrenac_object_id", std_to_gd(ref.object_id));
            trigger->set_meta("kagrenac_script_id", std_to_gd(effective_script));
            auto* trigger_shape = memnew(godot::CollisionShape3D);
            trigger_shape->set_meta("kagrenac_debug_collision", true);
            trigger_shape->set_visible(m_debug_mode);
            godot::Ref<godot::BoxShape3D> shape;
            shape.instantiate();
            const godot::AABB bounds = mi->get_aabb();
            if (!bounds.size.is_zero_approx()) {
                shape->set_size(godot::Vector3(std::max(0.2f, bounds.size.x),
                    std::max(0.2f, bounds.size.y), std::max(0.2f, bounds.size.z)));
                trigger_shape->set_position(bounds.get_center());
            } else {
                shape->set_size(godot::Vector3(1.0f, 1.0f, 1.0f));
                trigger_shape->set_position(godot::Vector3(0.0f, 0.5f, 0.0f));
            }
            trigger_shape->set_shape(shape);
            trigger->add_child(trigger_shape);
            trigger->connect("body_entered",
                godot::Callable(this, "_on_tes3_trigger_body_entered").bind(
                    std_to_gd(ref.object_id), std_to_gd(effective_script)));
            root->add_child(trigger);
        }
        if (selectable && hit_target) {
            // Layer 2 is reserved for deliberate HUD/crosshair targets. Keep
            // ordinary scenery, collision proxies, and editor markers on the
            // physical-only layer so they cannot occlude small shelf items.
            hit_target->set_collision_layer(hit_target->get_collision_layer() | 2u);
            godot::Dictionary target;
            std::string label = info ? info->name : std::string{};
            if (label.empty() && (door || teleports)) label = ref.destination_cell.empty()
                ? "Door" : ref.destination_cell;
            target["name"] = std_to_gd(label);
            if (label.empty() && (!effective_script.empty() || (info && info->kind == "item")))
                target["name"] = std_to_gd(ref.object_id);
            target["kind"] = door || teleports ? "door" : info ? info->kind.c_str() : "";
            target["id"] = std_to_gd(ref.object_id);
            target["reference_key"] = std_to_gd(reference_key);
            target["script"] = std_to_gd(effective_script);
            if (info && info->kind == "actor") {
                target["ai_hello"] = info->ai_hello;
                target["race_id"] = std_to_gd(info->race_id);
                target["class_id"] = std_to_gd(info->class_id);
                target["faction_id"] = std_to_gd(info->faction_id);
                target["disposition"] = info->disposition;
                target["actor_rank"] = info->faction_rank;
                target["actor_gender"] = info->gender;
                target["actor_level"] = info->level;
                target["actor_reputation"] = info->reputation;
            }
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
            const bool inventory_bearing = info && (info->kind == "container"
                || info->kind == "actor" || info->kind == "creature");
            const std::string container_key = reference_key;
            const bool has_inventory = inventory_bearing || !content_inventory.empty();
            auto inventory_it = m_tes3_container_inventories.end();
            if (has_inventory) {
                auto inserted = m_tes3_container_inventories.try_emplace(container_key);
                inventory_it = inserted.first;
                if (info && info->kind == "container")
                    m_tes3_container_organic[container_key] = info->organic_container;
                if (inserted.second) {
                    bool template_inventory_built = false;
                    if (info && ref.inventory.empty() && info->kind == "container") {
                        keening::tes3::ContainerRecord container_template;
                        container_template.organic = info->organic_container ? 1u : 0u;
                        container_template.items = info->container_items;
                        auto built = wraithguard::tes3::build_container_inventory(
                            container_template, m_tes3_item_catalog);
                        inventory_it->second = std::move(built.inventory);
                        template_inventory_built = true;
                        for (const auto& diagnostic : built.diagnostics)
                            godot::UtilityFunctions::push_warning(
                                "GodowindRuntime: container template: " + std_to_gd(diagnostic));
                    } else if (info && ref.inventory.empty() &&
                               (info->kind == "actor" || info->kind == "creature")) {
                        keening::tes3::NPCRecord actor_template;
                        actor_template.inventory = info->inventory;
                        std::vector<std::string> diagnostics;
                        inventory_it->second = wraithguard::tes3::build_actor_inventory(
                            actor_template, m_tes3_item_catalog, diagnostics);
                        template_inventory_built = true;
                        for (const auto& diagnostic : diagnostics)
                            godot::UtilityFunctions::push_warning(
                                "GodowindRuntime: actor inventory template: " + std_to_gd(diagnostic));
                    }
                    if (!template_inventory_built) {
                        for (const auto& [item_id, count] : content_inventory) {
                            if (count <= 0) continue;
                            std::string error;
                            if (!inventory_it->second.add({item_id, count, {}, {}, {}},
                                    m_tes3_item_catalog, error)) {
                                godot::UtilityFunctions::push_warning(
                                    "GodowindRuntime: ignored invalid container stack "
                                    + std_to_gd(item_id) + ": " + std_to_gd(error));
                            }
                        }
                    }
                }
            }
            godot::Array target_inventory;
            if (inventory_it != m_tes3_container_inventories.end()) {
                for (const auto& stack : inventory_it->second.stacks()) {
                    const auto& item_id = stack.item_id;
                    godot::Dictionary item;
                    item["id"] = std_to_gd(item_id);
                    item["count"] = stack.count;
                    item["restocking"] = stack.restocking;
                    item["organic"] = stack.organic;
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
            }
            target["inventory"] = target_inventory;
            target["has_inventory"] = !target_inventory.is_empty() || inventory_bearing;
            target["organic_container"] = info && info->organic_container;
            target["quick_loot"] = info && info->organic_container;
            if (has_inventory) target["container_key"] = std_to_gd(container_key);
            if (info && info->kind == "item")
                target["kagrenac_pickup_node"] = godot::Variant(static_cast<godot::Object*>(mi));
            target["locked"] = ref.lock_level > 0;
            target["lock_level"] = ref.lock_level;
            target["source_plugin"] = std_to_gd(ref.source_plugin);
            target["script_origin"] = ref.script_id.empty() ? "Base object" : "Reference";
            target["lock_id"] = std_to_gd(ref.source_plugin + ":" + std::to_string(ref.refr_index)
                + ":" + (cell->is_interior ? cell->editor_id : cell->grid_key()));
            hit_target->set_meta("kagrenac_inspection", target);
        }

        const auto* light_record = resolved_reference.light ? &*resolved_reference.light : nullptr;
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

        const auto* sound_intent = resolved_reference.sound ? &*resolved_reference.sound : nullptr;
        if (sound_intent) {
            if (!marker && !sound_emitter_placeholder) {
                auto* sound_marker = make_debug_marker(n + "_SoundMarker", xf,
                    godot::Color(1.0f, 0.16f, 0.12f), "sound", m_debug_mode,
                    {});
                sound_marker->set_scale(sound_marker->get_scale() * 0.5f);
                sound_marker->set_layer_mask(1u << 19);
                root->add_child(sound_marker);
            }
            const std::string& sound_id = sound_intent->sound_id;
            auto stream = open_asset_stream(sound_intent->asset_path);
            if (stream && stream->good()) {
                const auto bytes = stream->read_all();
                const bool loop_sound = sound_intent->trigger == wraithguard::tes3::SoundTrigger::Light;
                godot::Ref<godot::AudioStream> audio = decode_audio_stream(bytes, sound_intent->asset_path, loop_sound);
                if (audio.is_valid()) {
                    auto* emitter = memnew(godot::AudioStreamPlayer3D);
                    emitter->set_name(std_to_gd(n + "_SoundEmitter"));
                    emitter->set_stream(audio);
                    emitter->set_transform(xf);
                    if (sound_intent->max_distance > 0)
                        emitter->set_max_distance(wraithguard::to_godot(static_cast<float>(sound_intent->max_distance)));
                    if (sound_intent->min_distance > 0)
                        emitter->set_unit_size(std::max(0.1f, wraithguard::to_godot(static_cast<float>(sound_intent->min_distance))));
                    if (sound_intent->volume < 1.0f)
                        emitter->set_volume_db(20.0f * std::log10(std::max(sound_intent->volume, 0.0001f)));
                    emitter->set_meta("tes3_sound_id", std_to_gd(sound_id));
                    emitter->set_meta("tes3_sound_path", std_to_gd(sound_intent->asset_path));
                    emitter->set_meta("tes3_sound_loop", loop_sound);
                    root->add_child(emitter);
                    if (loop_sound) pending_emitters.push_back(emitter);
                } else {
                    add_missing_asset("Unsupported audio " + sound_intent->asset_path +
                                      " (sound " + sound_id + ", object " + ref.object_id + ")");
                }
            } else {
                add_missing_asset("Audio " + sound_intent->asset_path +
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



} // namespace godowind
