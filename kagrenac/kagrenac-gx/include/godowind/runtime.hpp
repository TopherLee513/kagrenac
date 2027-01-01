/**
 * @file runtime.hpp
 * @brief Streaming game façade for Godowind GDExtension.
 *
 * Loads Morrowind Data Files via Keening + Sunder and builds live Godot
 * node trees through Wraithguard-oriented streaming (no bake required).
 *
 * Typical GDScript flow for a Morrowind terrain backdrop:
 * @code
 *   var rt := GodowindRuntime.new()
 *   add_child(rt)
 *   rt.set_game_id("tes3")
 *   rt.set_data_files("/path/to/Morrowind/Data Files")
 *   rt.load_terrain_data(PackedStringArray(["Morrowind.esm", "Tribunal.esm", "Bloodmoon.esm"]))
 *   rt.load_terrain_region(-2, -9, 1, $World/Terrain)
 * @endcode
 *
 * TES4-family game ids share this node; their exterior LAND/CELL runtime path
 * remains experimental and keeps the same streamed grid interface.
 */
#pragma once

#include <wraithguard/core/tes3_content.hpp>
#include <wraithguard/core/tes3_inventory.hpp>
#include <wraithguard/core/tes3_dialogue.hpp>
#include <wraithguard/core/tes3_startup.hpp>
#include <wraithguard/core/quest.hpp>
#include <sunder/stream.hpp>

#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/audio_stream_player.hpp>
#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/shader.hpp>
#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <atomic>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>

#include <keening/tes3/world_data.hpp>
#include <keening/tes4/records.hpp>

#include <map>
#include <memory>
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <set>
#include <thread>
#include <unordered_map>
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

    /** Configure Sunder's process-wide nif.xml path before any NIF/KF parsing. */
    bool configure_nif_schema_path(const godot::String& path);

    /** Parse the installation's Morrowind.ini with Keening and expose a Godot-safe snapshot. */
    godot::Dictionary read_morrowind_ini() const;

    /**
     * Active game: `tes3` (Morrowind), `tes4` (Oblivion), `fo3`, or `fnv`.
     * Aliases `morrowind` and `oblivion` are normalized.
     */
    void set_game_id(const godot::String& game_id);
    godot::String get_game_id() const;

    /** Scan *.esm / *.esp under Data Files (Morrowind→Tribunal→Bloodmoon first). */
    godot::PackedStringArray scan_plugins() const;
    /** Read HEDR and master metadata for each plugin without loading its records. */
    godot::Array inspect_plugin_headers() const;
    /** Read character, date, playtime, health, dependencies, and thumbnail metadata from a save. */
    godot::Dictionary inspect_save(const godot::String& path) const;
    /** Return playable TES3 race, class, and birthsign data for CharGen. */
    godot::Dictionary get_character_creation_catalog() const;
    /** Resolve the TES3 new-game cell and transform from the loaded CharGen script. */
    godot::Dictionary get_tes3_new_game_start() const;
    /** Return loaded TES3 quest definitions and ordered journal stages. */
    godot::Array get_tes3_quest_catalog() const;
    /** Return loaded TES3 faction rank definitions for gameplay state and eligibility checks. */
    godot::Array get_tes3_faction_catalog() const;
    /** Execute the supported TES3 script subset and return actions plus updated local state. */
    godot::Dictionary execute_tes3_script(const godot::String& script_id,
        const godot::String& event, const godot::Dictionary& local_state = {},
        const godot::Dictionary& journal_state = {},
        bool menu_mode = false, bool xbox = false,
        const godot::Dictionary& global_state = {},
        const godot::Dictionary& function_values = {});
    /** Return ordered TES3 INFO candidates after identity and SCVR filtering. */
    godot::Array get_tes3_dialogue_responses(const godot::String& topic_id,
        const godot::Dictionary& speaker_context = {}) const;
    /** Return actor-specific and script-learned topics with eligible INFO responses. */
    godot::Array get_tes3_dialogue_topics(const godot::Dictionary& speaker_context,
        const godot::PackedStringArray& known_topics = {}) const;
    godot::Array get_tes3_player_inventory() const;
    godot::Array get_tes3_equipment() const;
    godot::Node3D* build_tes3_player_preview(const godot::String& race_id, bool female,
        const godot::String& head_id = {}, const godot::String& hair_id = {});
    godot::Node3D* build_tes3_item_preview(const godot::String& item_id);
    godot::Array get_tes3_spell_icons(const godot::PackedStringArray& spell_ids) const;
    godot::Dictionary set_tes3_item_equipped(const godot::String& item_id, bool equipped);
    godot::Array get_tes3_container_inventory(const godot::String& container_key) const;
    godot::Dictionary take_tes3_world_item(const godot::String& reference_key,
        const godot::String& item_id);
    godot::Dictionary transfer_tes3_container_item(const godot::String& container_key,
        const godot::String& item_id, int32_t count, bool take_from_container);
    godot::Dictionary quick_loot_tes3_container(const godot::String& container_key);

    /** Load selected plugins and their masters; empty selection defaults to Morrowind.esm. */
    bool load_game(const godot::PackedStringArray& selected_plugins = {});
    /** Start TES3 plugin parsing on a worker; call finish_load_game_async() on the main thread. */
    bool start_load_game_async(const godot::PackedStringArray& selected_plugins = {});
    bool is_load_game_async_running() const;
    godot::Dictionary get_load_game_async_status() const;
    bool finish_load_game_async();
    /** Load a TES4-family test CELL and its placed references without parsing unrelated placements. */
    bool load_game_for_cell(const godot::PackedStringArray& selected_plugins, const godot::String& cell_editor_id);
    /** Start TES4-family starting-cell plugin loading without blocking Godot's main thread. */
    bool start_load_game_for_cell_async(const godot::PackedStringArray& selected_plugins,
                                        const godot::String& cell_editor_id);
    bool is_load_game_for_cell_async_running() const;
    godot::Dictionary get_load_game_for_cell_async_status() const;
    bool finish_load_game_for_cell_async();
    /** Append a TES3 ESS as the final world-data layer after selected plugins. */
    bool append_save_overlay(const godot::String& save_path);
    /** Read versioned Godowind .kwsave state as a Godot-safe dictionary. */
    godot::Dictionary read_godowind_save(const godot::String& save_path) const;
    /** Write versioned Godowind .kwsave state from a JSON-encoded snapshot. */
    bool write_godowind_save(const godot::String& save_path,
                             const godot::String& snapshot_json);

    /** Bake TES3 load-order data to a Keening container. Empty output_path uses runtime user:// storage. */
    godot::String bake_keening_world_cache(const godot::String& output_path = {});

    /**
     * Load terrain and its lookup records for the selected game. TES3 reads
     * LAND/LTEX; TES4-family reads WRLD/CELL/LAND/LTEX plus related terrain,
     * climate, and water records. TES4-family support is partial and does not
     * imply complete worldspace streaming or playable-game compatibility.
     */
    bool load_terrain_data(const godot::PackedStringArray& selected_plugins = {});
    /** Return the resolved TES4-family CELL climate/water selectors and weather palette. */
    godot::Dictionary get_tes4_cell_environment(int64_t cell_form_id) const;
    /** Return portable TES4-family WTHR palette/timing values for Godowind environment realization. */
    godot::Dictionary get_tes4_weather_data(int64_t weather_form_id) const;

    /**
     * Parse one plugin into the in-memory WorldData (Keening).
     * Call for each master in load order, or once for a single-plugin test.
     */
    bool load_plugin(const godot::String& plugin_filename);

    /** Mount one BSA for runtime streaming. Empty is not accepted here; use mount_all_bsas(). */
    bool open_bsa(const godot::String& bsa_filename = godot::String());
    void clear_bsa_archives();

    /** Mount BSAs for the selected plugin load order, skipping unrelated archives. */
    bool mount_all_bsas();

    /** Open one archive for the editor media workflow without changing gameplay mounts. */
    bool open_media_archive(const godot::String& archive_path);
    /** List normalized entry paths from the currently opened media archive. */
    godot::PackedStringArray list_media_archive_entries() const;
    /** Read one entry from the currently opened media archive through Sunder. */
    godot::PackedByteArray read_media_archive_entry(const godot::String& entry_path);
    /** Decode DDS image bytes through Sunder for project PNG conversion. */
    godot::Ref<godot::Image> decode_dds_bytes(const godot::PackedByteArray& bytes);
    /** Resolve and decode an item's ITEX icon from loose files or mounted BSAs. */
    godot::Ref<godot::Image> load_item_icon(const godot::String& item_id);
    /** Resolve and decode a game texture from loose files or mounted BSAs. */
    godot::Ref<godot::Image> load_asset_image(const godot::String& asset_path);
    /** Convert a video file to OGV through Sunder's configured FFmpeg backend. */
    bool convert_video_to_ogv(const godot::String& input_path, const godot::String& output_path);

    /** Show editor marker meshes in streamed cells for debugging. */
    void set_debug_mode(bool enabled);
    bool get_debug_mode() const;

    /** Look up a numeric TES3 game setting, falling back when it is absent. */
    float get_gmst_float(const godot::String& setting_id, float fallback) const;
    /** Play a supported music asset from loose files or mounted BSA archives. */
    bool play_background_music(const godot::String& asset_path);
    void stop_background_music();
    /** Play one TES3 sound record at a world position. */
    bool play_sound_effect(const godot::String& sound_id, const godot::Vector3& position);
    bool play_tes3_dialogue_voice(const godot::String& asset_path, const godot::Vector3& position);
    void on_tes3_trigger_body_entered(godot::Node3D* body,
        const godot::String& object_id, const godot::String& script_id);
    /** Play the next alternating TES3 bare-footstep sound record. */
    bool play_footstep(const godot::Vector3& position);

    /** Interior cell editor ids. */
    godot::PackedStringArray list_interior_cells() const;
    /** Exterior keys "x_y". */
    godot::PackedStringArray list_exterior_cells() const;
    godot::Array get_exterior_map_data() const;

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

    /**
     * Prefetch a cell's unique NIF and referenced texture bytes on a worker.
     * For an interior, include_transition_destinations also warms the exterior
     * cells around its doors. The worker performs file reads and portable NIF
     * inspection only; Godot objects are created on the main thread by
     * load_cell_into(). Call finish_cell_asset_prefetch() before loading to
     * join the worker and consume its byte cache.
     */
    bool start_cell_asset_prefetch(const godot::String& cell_id,
                                   bool include_transition_destinations = true);
    bool start_cells_asset_prefetch(const godot::PackedStringArray& cell_ids,
                                    bool include_transition_destinations = false);
    bool is_cell_asset_prefetch_running() const;
    godot::Dictionary get_cell_asset_prefetch_status() const;
    void finish_cell_asset_prefetch();

    /** Stream the terrain tile for an exterior grid into a Node3D. */
    godot::Node3D* load_terrain(int grid_x, int grid_y, godot::Node3D* parent = nullptr);
    godot::Node3D* load_tes4_terrain(keening::tes4::FormID worldspace_id, int grid_x, int grid_y,
                                     godot::Node3D* parent = nullptr, int lod_step = 1);

    /**
     * Stream a square of LAND tiles around a grid cell. Radius 1 is a 3×3.
     * Radius is clamped to 0..8. Missing cells are skipped. Each tile keeps a
     * static body so the mesh can be walked later.
     * Replaces terrain nodes previously created by this runtime.
     * @return number of tiles actually built.
     */
    int load_terrain_region(int grid_x, int grid_y, int radius = 1, godot::Node3D* parent = nullptr);

    /** TES4-family terrain grids are qualified by WRLD because coordinates can repeat. */
    godot::PackedStringArray list_terrain_worldspaces() const;
    godot::PackedStringArray list_terrain_grids(int64_t worldspace_id) const;
    int64_t get_terrain_worldspace_id(int grid_x, int grid_y) const;
    bool prepare_terrain_region_world(int64_t worldspace_id, int grid_x, int grid_y, int radius);
    godot::Node3D* load_terrain_world(int64_t worldspace_id, int grid_x, int grid_y,
                                      godot::Node3D* parent = nullptr, int lod_step = 1);
    int load_terrain_region_world(int64_t worldspace_id, int grid_x, int grid_y,
                                  int radius = 1, godot::Node3D* parent = nullptr);

    /** Remove terrain tiles created by load_terrain() or load_terrain_region(). */
    void unload_terrain();

    /** Return the effective model path for a TES3 object definition. */
    godot::String resolve_model(const godot::String& object_id) const;

    /** Clear previously loaded cell roots named "Cell_*". */
    void unload_cells(godot::Node3D* keep = nullptr);

    /** The New Game intro movie, if installed. */
    godot::PackedStringArray list_intro_videos() const;

    /** Find an installed Video file by name, matching case-insensitively. */
    godot::String find_video_path(const godot::String& filename) const;

    /** Morrowind main-menu loop, Video/mw_menu.bik. Empty if the install has none. */
    godot::String menu_video_path() const;

    /** Still menu art, textures/menu_morrowind. Empty image if it is not in the archives. */
    godot::Ref<godot::Image> load_menu_background();

    /**
     * Godot user path for the Vvardenfell paper map,
     * `user://data_files/tes3/Morrowind-300.jpg`.
     */
    godot::String user_world_map_path() const;
    /** HTTPS source for that 300 dpi scan. */
    godot::String world_map_source_url() const;

    /** Loose loading-screen art from the install's Splash folder. */
    godot::PackedStringArray list_splash_images() const;

    /** Decode one splash path from list_splash_images(). */
    godot::Ref<godot::Image> load_splash_image(const godot::String& path);

    /**
     * Convert one .bik to a cached .ogv Godot can play. Returns the .ogv path,
     * or empty when ffmpeg or the source is unavailable.
     */
    godot::String convert_bik_to_ogv(const godot::String& bik_path);
    /** Convert a BIK on a worker thread; poll get_bik_conversion_status() on the main thread. */
    bool start_bik_conversion(const godot::String& bik_path);
    godot::Dictionary get_bik_conversion_status();
    /** Decode a BIK to bounded frame/audio queues without making Godot depend on OGV imports. */
    bool start_bik_stream(const godot::String& bik_path);
    godot::Dictionary get_bik_stream_status() const;
    godot::Dictionary pop_bik_video_frame();
    godot::Dictionary pop_bik_audio_frame();
    void stop_bik_stream();

    bool is_ready() const;
    godot::String get_last_error() const;
    godot::String get_status() const;

    /** Number of cells / statics / lands / land textures currently in WorldData. */
    int get_cell_count() const;
    int get_static_count() const;
    int get_land_count() const;
    int get_ltex_count() const;

protected:
    static void _bind_methods();
    bool load_tes4_plugins(const godot::PackedStringArray& selected_plugins,
                           const std::string& cell_editor_id = {});

private:
    bool mount_game_bsas(bool include_all_archives);
    bool load_tes4_plugins_prepared(const std::string& cell_editor_id,
                                    std::string& error, bool& semantic_ok, int& loaded);

    struct TES3LoadResult {
        keening::tes3::WorldData world;
        std::vector<std::string> plugin_load_order;
        std::string plugin_path;
        std::string error;
        int loaded_plugins = 0;
        bool from_baked_cache = false;
        bool indexes_ready = false;
    };

    struct TES4CellLoadResult {
        bool success = false;
        bool semantic_ok = true;
        int loaded_plugins = 0;
        std::string error;
    };

    std::string m_data_files;
    std::string m_game_id = "tes3";
    std::string m_last_error;
    std::string m_bsa_path;
    std::vector<std::unique_ptr<sunder::BsaArchive>> m_bsas;
    std::unique_ptr<sunder::BsaArchive> m_media_archive;
    std::string m_plugin_path;
    std::vector<std::string> m_plugin_load_order;
    keening::tes3::WorldData m_world;
    keening::tes4::WorldData m_tes4_world;
    wraithguard::tes3::ModelIndex m_model_index;
    wraithguard::tes3::ItemCatalog m_tes3_item_catalog;
    wraithguard::tes3::DialogueCatalog m_tes3_dialogue_catalog;
    wraithguard::tes3::Inventory m_tes3_player_inventory;
    wraithguard::tes3::Equipment m_tes3_equipment;
    std::unordered_map<std::string, wraithguard::tes3::Inventory> m_tes3_container_inventories;
    std::unordered_map<std::string, bool> m_tes3_container_organic;
    std::set<std::string> m_tes3_removed_world_items;
    bool m_world_loaded = false;
    bool m_debug_mode = false;
    std::vector<godot::Node3D*> m_loaded_roots;
    std::vector<godot::Node3D*> m_terrain_roots;
    std::map<std::string, godot::Ref<godot::Image>> m_land_texture_cache;
    std::map<std::string, godot::Ref<godot::Image>> m_item_icon_cache;
    std::map<std::string, godot::Ref<godot::ArrayMesh>> m_nif_mesh_cache;
    std::map<std::string, godot::Ref<godot::AudioStream>> m_sound_stream_cache;
    std::set<keening::tes4::FormID> m_loaded_tes4_reference_cells;
    std::size_t m_footstep_sound_cursor = 0;
    std::thread m_world_load_thread;
    std::atomic<bool> m_world_load_running{false};
    std::atomic<int> m_world_load_current{0};
    std::atomic<int> m_world_load_total{0};
    mutable std::mutex m_world_load_mutex;
    std::string m_world_load_item;
    std::unique_ptr<TES3LoadResult> m_world_load_result;
    std::thread m_tes4_cell_load_thread;
    std::atomic<bool> m_tes4_cell_load_running{false};
    std::atomic<int> m_tes4_cell_load_current{0};
    std::atomic<int> m_tes4_cell_load_total{0};
    mutable std::mutex m_tes4_cell_load_mutex;
    std::string m_tes4_cell_load_item;
    std::unique_ptr<TES4CellLoadResult> m_tes4_cell_load_result;
    godot::Ref<godot::Shader> m_land_shader;
    godot::AudioStreamPlayer* m_music_player = nullptr;
    std::thread m_cell_prefetch_thread;
    std::atomic<bool> m_cell_prefetch_running{false};
    std::atomic<int> m_cell_prefetch_current{0};
    std::atomic<int> m_cell_prefetch_total{0};
    mutable std::mutex m_cell_prefetch_mutex;
    std::string m_cell_prefetch_item;
    std::string m_cell_prefetch_error;
    std::unordered_map<std::string, std::vector<uint8_t>> m_prefetched_asset_bytes;
    std::thread m_bik_conversion_thread;
    std::condition_variable m_bik_conversion_condition;
    std::atomic<bool> m_bik_conversion_running{false};
    std::atomic<float> m_bik_conversion_progress{0.0f};
    bool m_bik_conversion_started = false;
    bool m_bik_conversion_stop = false;
    bool m_bik_conversion_pending = false;
    mutable std::mutex m_bik_conversion_mutex;
    std::string m_bik_conversion_input;
    std::string m_bik_conversion_game_id;
    std::string m_bik_conversion_user_dir;
    std::string m_bik_conversion_result;
    std::string m_bik_conversion_error;
    std::thread m_bik_stream_thread;
    mutable std::mutex m_bik_stream_mutex;
    std::condition_variable m_bik_stream_condition;
    std::deque<sunder::VideoFrame> m_bik_video_frames;
    std::deque<sunder::VideoAudioFrame> m_bik_audio_frames;
    sunder::VideoStreamInfo m_bik_stream_info;
    std::string m_bik_stream_error;
    std::string m_bik_stream_input;
    std::atomic<bool> m_bik_stream_running{false};
    std::atomic<bool> m_bik_stream_done{false};
    bool m_bik_stream_stop = false;
    void bik_stream_worker();

    void bik_conversion_worker();

    bool prepare_load_order(const godot::PackedStringArray& selected_plugins);

    godot::Node3D* load_tes4_cell_into(const godot::String& cell_id, godot::Node3D* parent);
    godot::Node3D* load_tes4_cell_record_into(
        const keening::tes4::CellRecord& cell, godot::Node3D* parent, bool register_for_unload = true);
    bool load_tes4_region_cell_content(keening::tes4::FormID worldspace_id,
                                       int grid_x, int grid_y, int radius);
    keening::tes4::FormID find_terrain_worldspace(int grid_x, int grid_y) const;

    const keening::tes3::CellRecord* find_cell(const std::string& id) const;
    const keening::tes3::LightRecord* find_light(const std::string& id) const;
    std::string resolve_modl(const std::string& object_id) const;
    sunder::ByteStreamPtr open_asset_stream(const std::string& asset_path) const;
    std::vector<uint8_t> take_prefetched_asset_bytes(const std::string& asset_path);
    std::string find_loose_asset(const std::string& asset_path) const;
    const keening::tes3::LandRecord* find_land(int grid_x, int grid_y) const;
};

} // namespace godowind
