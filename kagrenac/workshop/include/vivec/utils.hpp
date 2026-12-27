/**
 * @file kagrenac/workshop/include/vivec/utils.hpp
 * @brief Path, plugin, workspace, and Godot project utility interfaces.
 */

// vivec/commands/utils.hpp
#pragma once

#include <keening/esm_reader.hpp>
#include <string>
#include <vector>
#include <filesystem>
#include <iostream>
#include <map>
#include <set>

namespace fs = std::filesystem;

namespace vivec {

// ANSI colors
extern const char* ANSI_RESET;
extern const char* ANSI_MASTER;
extern const char* ANSI_PLUGIN;
extern const char* ANSI_OK;
extern const char* ANSI_WARN;

struct PluginEntry {
    std::string filename;
    std::string stem;
    bool is_master = false;
    bool has_bsa = false;
};

// Simple settings structure (shared across commands)
struct SimpleSettings {
    std::string data_files_path;
    std::string working_plugin;
    std::string export_path; // selected output data_files folder
    std::string godot_project_path;
    std::string game_id = "tes3";
    bool initialized = false;
    
    // Tracking/Manifest settings
    bool enable_tracking = false;      // Default OFF
    bool enable_manifests = false;     // Default OFF
    bool enable_auditing = false;      // Default OFF
    bool verbose = false;
    
    void load();
    void save();
};

// Settings accessor
SimpleSettings& get_settings();

// Plugin utilities
bool color_enabled();
std::vector<PluginEntry> scan_plugins(const fs::path& data_files);
/** Find the base TES3 plugin by case-insensitive filename. */
fs::path find_morrowind_plugin(const fs::path& data_files);
void print_plugin_table(const std::vector<PluginEntry>& plugins);
std::string find_matching_bsa(const fs::path& data_files, const std::string& plugin_filename);
fs::path resolve_plugin(const std::string& arg);
/** Resolve a plugin and all declared masters recursively, master-first. */
std::vector<std::string> resolve_plugin_load_order(const fs::path& plugin_path);
fs::path resolve_bsa(const std::string& arg);
fs::path default_plugin();
/** Resolve BSA from optional name, else matching working_plugin, else Morrowind.bsa under data_files_path. */
fs::path default_bsa(const std::string& optional_name = "");
/**
 * Rebuild a filesystem path that was split on spaces by the shell.
 * Tries successive joins of args[start..] until an existing regular file
 * is found. Sets consumed to how many args were used.
 */
fs::path join_path_args(const std::vector<std::string>& args, size_t start,
                        size_t& consumed, bool must_exist = true);
int open_plugin_header(const fs::path& plugin);

// ============================================================================
// Path Helpers — FINALIZED STRUCTURE
// ============================================================================

/**
 * Export structure (CANON):
 *   EXPORT_ROOT/GAME_ID/data_files/
 *     ├── PLUGIN.esm|esp/
 *     │   ├── <plugin>.km|kp  # complete ESM/ESP binary
 *     │   ├── json/          # Record JSON exports
 *     │   ├── data/          # Godot .tres files
 *     │   ├── terrain/       # Terrain GLTF meshes
 *     │   ├── assets/        # Plugin-specific assets
 *     │   └── manifest.json, task-*, tracking/, audit/
 *     ├── ARCHIVE.bsa/
 *     │   ├── terrain/       # LTEX → stem.png (get_terrain_textures)
 *     │   ├── textures/ meshes/ sounds/ videos/ raw/
 *     │   └── manifest.json
 *     ├── videos/
 *     ├── splash/
 *     └── music/
 */

std::string get_data_files_root(const std::string& game_id);
std::string get_plugin_root(const std::string& game_id, const std::string& plugin_filename);
std::string get_plugin_json_dir(const std::string& game_id, const std::string& plugin_filename);
std::string get_plugin_data_dir(const std::string& game_id, const std::string& plugin_filename);
std::string get_plugin_terrain_dir(const std::string& game_id, const std::string& plugin_filename);
std::string get_plugin_assets_dir(const std::string& game_id, const std::string& plugin_filename, const std::string& subdir = "");
std::string get_plugin_manifest_path(const std::string& game_id, const std::string& plugin_filename);
std::string get_plugin_task_path(const std::string& game_id, const std::string& plugin_filename, const std::string& task_type);
std::string get_plugin_tracking_dir(const std::string& game_id, const std::string& plugin_filename);
std::string get_plugin_audit_dir(const std::string& game_id, const std::string& plugin_filename);

std::string get_bsa_root(const std::string& game_id, const std::string& bsa_filename);
std::string get_bsa_asset_dir(const std::string& game_id, const std::string& bsa_filename, const std::string& asset_type);
std::string get_bsa_terrain_tex_dir(const std::string& game_id, const std::string& bsa_filename);
std::string get_loose_asset_dir(const std::string& game_id, const std::string& bucket);
std::string get_bsa_asset_path(const std::string& game_id, const std::string& bsa_filename, const std::string& bsa_internal_path);
std::string get_bsa_manifest_path(const std::string& game_id, const std::string& bsa_filename);

// Legacy wrappers for backward compatibility
std::string get_plugin_name(const fs::path& plugin_path);
std::string detect_game_id(const fs::path& plugin_path);
std::string get_export_path(const std::string& subdir = "");
std::string plugin_root(const std::string& game_id, const std::string& plugin_stem);
std::string plugin_json_dir(const std::string& game_id, const std::string& plugin_stem);
std::string plugin_data_dir(const std::string& game_id, const std::string& plugin_stem);
std::string plugin_assets_dir(const std::string& game_id, const std::string& plugin_stem, const std::string& subdir = "");
std::string plugin_terrain_dir(const std::string& game_id, const std::string& plugin_stem);
std::string get_json_path(const std::string& game_id, const std::string& plugin_name, const std::string& subdir = "");
std::string get_data_path(const std::string& game_id, const std::string& plugin_name, const std::string& subdir = "");
std::string get_assets_path(const std::string& game_id, const std::string& plugin_or_bucket, const std::string& subdir = "");
std::string get_terrain_path(const std::string& game_id, const std::string& plugin_name, const std::string& subdir = "");
std::string get_matching_bsa_path(const fs::path& plugin);

// Helper to determine path type
bool is_plugin_asset_path(const std::string& path);
bool is_bsa_asset_path(const std::string& path);

struct PathComponents {
    std::string export_root;
    std::string game_id;
    std::string container;
    std::string container_type; // "plugin" or "bsa"
    std::string subpath;
    std::string extension;
    
    bool is_plugin() const { return container_type == "plugin"; }
    bool is_bsa() const { return container_type == "bsa"; }
};
PathComponents parse_export_path(const std::string& full_path);

/** Resolve working plugin path or error message. */
fs::path require_working_plugin(std::string* err = nullptr);
fs::path require_working_bsa(std::string* err = nullptr);

// ============================================================================
// Global Settings Helpers
// ============================================================================

/** Check if verbose mode is enabled */
bool is_verbose();

/** Check if tracking is enabled */
bool is_tracking_enabled();

/** Check if manifests are enabled */
bool is_manifests_enabled();

/** Check if auditing is enabled */
bool is_auditing_enabled();

// ============================================================================
// Tracking/Manifest Toggle Commands
// ============================================================================

int cmd_tracking_on();
int cmd_tracking_off();
int cmd_manifest_on();
int cmd_manifest_off();
int cmd_audit_on();
int cmd_audit_off();
int cmd_verbose_on();
int cmd_verbose_off();
int cmd_show_settings();

/** Canonical default Godot project folder (never the Vivec source tree). */
inline constexpr const char* kDefaultGodotProjectDir = "_godot";

/** Absolute path to ./_godot under the process CWD. */
std::string default_godot_project_path();

/**
 * True if path looks like Kagrenac source (vivec/, keening/, etc.) and must
 * not be used as a Godot project root.
 */
bool is_forbidden_godot_project_path(const std::string& path);

/**
 * Resolve the Godot project directory:
 * - empty / unset → ./_godot
 * - forbidden source path → ./_godot (with warning on stderr)
 * - otherwise → absolute path as given
 */
std::string resolve_godot_project_path(const std::string& requested);

} // namespace vivec
