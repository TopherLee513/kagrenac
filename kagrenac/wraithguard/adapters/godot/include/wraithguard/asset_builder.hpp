/**
 * @file wraithguard/include/wraithguard/asset_builder.hpp
 * @brief asset builder.
 */

#pragma once

#include "wraithguard/asset_input.hpp"
#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/classes/ref_counted.hpp>
#include <string>
#include <vector>
#include <functional>

namespace sunder::scene { struct Scene; }

namespace wraithguard {

/** Godot-facing reconstruction of Sunder's engine-neutral asset data. */
class AssetBuilder : public godot::RefCounted {
    GDCLASS(AssetBuilder, godot::RefCounted)
public:
    AssetBuilder() = default;
    ~AssetBuilder() override = default;

    godot::Ref<godot::ArrayMesh> build_nif(const godot::String& path);
    godot::Ref<godot::ArrayMesh> build_nif_bytes(const godot::PackedByteArray& bytes, const godot::String& name = "memory.nif");

    /** Build a NIF mesh and resolve referenced textures through an in-memory loader.
     * The callback receives a normalized TES asset path and returns encoded image bytes.
     */
    godot::Ref<godot::ArrayMesh> build_nif_bytes_with_textures(
        const godot::PackedByteArray& bytes,
        const godot::String& name,
        const std::function<std::vector<uint8_t>(const std::string&)>& texture_loader);
    /** Build a skinned NIF as a node containing its Skeleton3D and MeshInstance3D. */
    godot::Node3D* build_rigged_nif_bytes_with_textures(
        const godot::PackedByteArray& bytes,
        const godot::String& name,
        const std::function<std::vector<uint8_t>(const std::string&)>& texture_loader);
    /** Build a Skeleton3D from a skeleton-only NIF such as TES3 xbase_anim.nif. */
    godot::Node3D* build_skeleton_nif_bytes(const godot::PackedByteArray& bytes,
                                             const godot::String& name);
    /** Build a rigged Godot scene from the adapter's portable scene JSON. */
    godot::Node3D* build_rigged_scene_json(const godot::String& json_text);
    /** Attach supported TES3 KF text-key clips to a realized rig. */
    bool add_kf_animations(godot::Node3D* rigged_model,
                           const godot::PackedByteArray& bytes,
                           const godot::String& autoplay_clip = "Idle");
    godot::Ref<godot::ArrayMesh> build_scene_json(const godot::String& json_text);
    godot::Ref<godot::ArrayMesh> build_scene_json_file(const godot::String& path);
    godot::String last_error() const;

protected:
    static void _bind_methods();

private:
    godot::Node3D* build_rigged_scene(
        const sunder::scene::Scene& scene,
        const godot::String& name,
        const std::function<std::vector<uint8_t>(const std::string&)>& texture_loader);
    std::string m_last_error;
};

} // namespace wraithguard
