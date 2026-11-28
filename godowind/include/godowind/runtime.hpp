/**
 * @file runtime.hpp
 * @brief Streaming game façade for Godowind GDExtension.
 *
 * Loads Morrowind Data Files via Keening + Sunder and builds live Godot
 * node trees through Wraithguard-oriented streaming (no bake required).
 *
 * Typical GDScript flow:
 * @code
 *   var rt := GodowindRuntime.new()
 *   add_child(rt)
 *   rt.set_data_files("/storage/.../Morrowind/Data Files")
 *   rt.load_game()
 *   var cell := rt.load_cell("Seyda Neen, Census and Excise Office")
 * @endcode
 */
#pragma once

#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string.hpp>

#include <keening/tes3/world_data.hpp>

#include <memory>
#include <string>
#include <vector>

#include <sunder/stream.hpp>

namespace godowind {

/**
 * @class GodowindRuntime
 * @brief Root runtime node: Data Files → plugins → BSA → streamed cells.
 */
class GodowindRuntime : public godot::Node3D {
    GDCLASS(GodowindRuntime, godot::Node3D)

public:
    /** Constructed in .cpp so unique_ptr<BsaArchive> sees a complete type. */
    GodowindRuntime();
    ~GodowindRuntime() override;

    /** Game install path or Bethesda "Data Files" path. */
    void set_data_files(const godot::String& path);
    godot::String get_data_files() const;

    /** Scan *.esm / *.esp under Data Files (Morrowind→Tribunal→Bloodmoon first). */
    godot::PackedStringArray scan_plugins() const;

    /** Load selected plugins and their masters; empty selection defaults to Morrowind.esm. */
    bool load_game(const godot::PackedStringArray& selected_plugins = {});

    /**
     * Parse one plugin into the in-memory WorldData (Keening).
     * Call for each master in load order, or once for a single-plugin test.
     */
    bool load_plugin(const godot::String& plugin_filename);

    /** Mount one BSA for runtime streaming. Empty is not accepted here; use mount_all_bsas(). */
    bool open_bsa(const godot::String& bsa_filename = godot::String());

    /** Mount BSAs for the selected plugin load order, skipping unrelated archives. */
    bool mount_all_bsas();

    /** Interior cell editor ids. */
    godot::PackedStringArray list_interior_cells() const;
    /** Exterior keys "x_y". */
    godot::PackedStringArray list_exterior_cells() const;

    /**
     * Stream one CELL into a Node3D tree (child of this node unless parent given).
     * Builds MeshInstance3D nodes by decoding NIF bytes in memory, resolving
     * dependency-ordered BSAs before loose files. TES3 positions use the shared
     * world scale; no Godot-project asset extraction is required.
     * @return root Node3D of the cell, or null on failure.
     */
    godot::Node3D* load_cell(const godot::String& cell_id);

    /** Stream a cell beneath an explicit world Node3D. */
    godot::Node3D* load_cell_into(const godot::String& cell_id, godot::Node3D* parent);

    /** Stream the terrain tile for an exterior grid into a Node3D. */
    godot::Node3D* load_terrain(int grid_x, int grid_y, godot::Node3D* parent = nullptr);

    /** Return the effective model path for a TES3 object definition. */
    godot::String resolve_model(const godot::String& object_id) const;

    /** Clear previously loaded cell roots named "Cell_*". */
    void unload_cells();

    bool is_ready() const;
    godot::String get_last_error() const;
    godot::String get_status() const;

    /** Number of cells / statics currently in WorldData. */
    int get_cell_count() const;
    int get_static_count() const;

protected:
    static void _bind_methods();

private:
    std::string m_data_files;
    std::string m_last_error;
    std::string m_bsa_path;
    std::vector<std::unique_ptr<sunder::BsaArchive>> m_bsas;
    std::string m_plugin_path;
    std::vector<std::string> m_plugin_load_order;
    keening::tes3::WorldData m_world;
    bool m_world_loaded = false;
    std::vector<godot::Node3D*> m_loaded_roots;

    const keening::tes3::CellRecord* find_cell(const std::string& id) const;
    const keening::tes3::LightRecord* find_light(const std::string& id) const;
    std::string resolve_modl(const std::string& object_id) const;
    sunder::ByteStreamPtr open_asset_stream(const std::string& asset_path) const;
    std::string find_loose_asset(const std::string& asset_path) const;
    const keening::tes3::LandRecord* find_land(int grid_x, int grid_y) const;
};

} // namespace godowind
