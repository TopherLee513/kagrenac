/**
 * @file kagrenac/workshop/include/vivec/commands.hpp
 * @brief Public declarations for Vivec CLI, TUI, asset, and pipeline commands.
 */

// kagrenac/workshop/include/vivec/commands.hpp
#pragma once

#include <string>
#include <vector>
#include <unordered_map>

namespace vivec {

// ─── Command Args Parser ─────────────────────────────────────
struct CommandArgs {
    std::vector<std::string> args;
    std::unordered_map<std::string, std::string> flags;

    CommandArgs(int argc, char** argv);

    bool has_flag(const std::string& flag) const;
    std::string get_value(const std::string& flag, const std::string& default_value = "") const;
    size_t size() const { return args.size(); }
    const std::string& operator[](size_t i) const { return args[i]; }
};

// ─── Command Function Type ───────────────────────────────────
using CommandFunction = int (*)(const CommandArgs&);

/** @brief Launch the dependency-free interactive terminal UI. */
int cmd_tui(const CommandArgs& args);

// ─── Workspace ───────────────────────────────────────────────
int cmd_workspace_init  (const CommandArgs& args);
int cmd_workspace_status(const CommandArgs& args);   // also "status"
int cmd_workspace_use   (const CommandArgs& args);   // "use"
int cmd_set_export      (const CommandArgs& args);

// ─── Identity / load order ───────────────────────────────────
int cmd_info            (const CommandArgs& args);
int cmd_masters         (const CommandArgs& args);
int cmd_load_order      (const CommandArgs& args);

// ─── Plugin inspection (existing) ────────────────────────────
int cmd_dump            (const CommandArgs& args);
int cmd_clean           (const CommandArgs& args);
int cmd_patch           (const CommandArgs& args);
int cmd_find            (const CommandArgs& args);
int cmd_stats           (const CommandArgs& args);
int cmd_audit            (const CommandArgs& args);

// ─── Full / staged pipeline ──────────────────────────────────
int cmd_build_all       (const CommandArgs& args);   // primary entry
int cmd_build           (const CommandArgs& args);   // alias

// ─── Individual export stages ────────────────────────────────
int cmd_export_json     (const CommandArgs& args);
int cmd_export_bin      (const CommandArgs& args);
int cmd_export_plugin   (const CommandArgs& args);
int cmd_export_all_plugins(const CommandArgs& args);
int cmd_export_bsa      (const CommandArgs& args);
int cmd_export_assets   (const CommandArgs& args);
int cmd_export_terrain  (const CommandArgs& args);
int cmd_export_tres     (const CommandArgs& args);
int cmd_export_scene    (const CommandArgs& args);
/** @brief Export referenced assets, terrain tiles, and cell scenes together. */
int cmd_export_world    (const CommandArgs& args);
int cmd_export_cells    (const CommandArgs& args);
int cmd_export_interior (const CommandArgs& args);
int cmd_export_exterior (const CommandArgs& args);

// ─── Asset conversion ────────────────────────────────────────
int cmd_convert         (const CommandArgs& args);
/** @brief Export plugin to JSON — one file per record type. */
int cmd_plugin_json     (const CommandArgs& args);
/** @brief Export BOOK and SCPT source text to UTF-8 .txt files. */
int cmd_plugin_text     (const CommandArgs& args);
/** @brief Export plugin record groups as Godot .tres stubs. */
int cmd_plugin_godot    (const CommandArgs& args);
int cmd_convert_nif     (const CommandArgs& args);
int cmd_convert_nif_batch(const CommandArgs& args);
int cmd_convert_textures(const CommandArgs& args);
int cmd_convert_video   (const CommandArgs& args);
int cmd_convert_videos  (const CommandArgs& args);  // batch from Data Files/Video
int cmd_convert_splash  (const CommandArgs& args);
int cmd_copy_music      (const CommandArgs& args);

// ─── Simple BSA extract / list (use workspace data_files_path) ─

int cmd_scan_assets     (const CommandArgs& args);
int cmd_get_textures    (const CommandArgs& args);
int cmd_get_icons       (const CommandArgs& args);
int cmd_get_bookart     (const CommandArgs& args);
int cmd_convert_icons   (const CommandArgs& args);
int cmd_convert_bookart (const CommandArgs& args);
int cmd_extract_icons   (const CommandArgs& args);
int cmd_extract_bookart (const CommandArgs& args);
int cmd_get_meshes      (const CommandArgs& args);
int cmd_get_models      (const CommandArgs& args);
int cmd_get_images      (const CommandArgs& args);
int cmd_index_assets    (const CommandArgs& args);
int cmd_get_bsa         (const CommandArgs& args);
int cmd_get_plugin_assets(const CommandArgs& args);
int cmd_get_animations  (const CommandArgs& args);
int cmd_get_sound       (const CommandArgs& args);
int cmd_get_audio       (const CommandArgs& args);
int cmd_copy_sound     (const CommandArgs& args);
int cmd_clean_raw       (const CommandArgs& args);
int cmd_extract_meshes  (const CommandArgs& args);
int cmd_extract_textures(const CommandArgs& args);
int cmd_extract_all     (const CommandArgs& args);
int cmd_extract_folder  (const CommandArgs& args);
int cmd_list_folder     (const CommandArgs& args);
int cmd_list_bsa        (const CommandArgs& args);

// ─── Verification ────────────────────────────────────────────
int cmd_verify          (const CommandArgs& args);
int cmd_doctor          (const CommandArgs& args);
int cmd_list_missing_assets(const CommandArgs& args);
int cmd_validate        (const CommandArgs& args);
int cmd_manifest        (const CommandArgs& args);

// ─── Godot project ───────────────────────────────────────────
int cmd_godot_project_init(const CommandArgs& args);

// ─── Cache / utility ─────────────────────────────────────────
int cmd_cache_status    (const CommandArgs& args);
int cmd_cache_clear     (const CommandArgs& args);
int cmd_build_world     (const CommandArgs& args);   // legacy alias → build_all

} // namespace vivec
