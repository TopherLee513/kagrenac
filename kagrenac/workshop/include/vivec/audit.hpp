/**
 * @file kagrenac/workshop/include/vivec/audit.hpp
 * @brief Workspace audit records and report serialization helpers.
 */

// vivec/commands/audit.hpp
#pragma once

#include "../commands.hpp"
#include "utils.hpp"
#include <nlohmann/json.hpp>
#include <filesystem>
#include <map>
#include <set>
#include <vector>
#include <chrono>

namespace fs = std::filesystem;
namespace vivec {

// ============================================================================
// Audit Result Structures
// ============================================================================

struct AuditResult {
    bool is_complete = false;
    size_t total_expected = 0;
    size_t total_found = 0;
    size_t total_missing = 0;
    size_t total_corrupt = 0;
    std::vector<std::string> missing_items;
    std::vector<std::string> corrupt_items;
    std::map<std::string, size_t> by_type;
    std::map<std::string, size_t> by_category;
    
    nlohmann::json to_json() const {
        nlohmann::json j;
        j["is_complete"] = is_complete;
        j["total_expected"] = total_expected;
        j["total_found"] = total_found;
        j["total_missing"] = total_missing;
        j["total_corrupt"] = total_corrupt;
        j["by_type"] = by_type;
        j["by_category"] = by_category;
        j["missing_items"] = missing_items;
        j["corrupt_items"] = corrupt_items;
        return j;
    }
};

// ============================================================================
// Task File Structures
// ============================================================================

struct TaskESM {
    std::string plugin_name;
    std::string game_id;
    std::vector<std::string> record_types_to_parse;
    std::vector<std::string> record_types_to_export_json;
    std::vector<std::string> record_types_to_export_tres;
    std::vector<std::string> record_types_completed;
    std::map<std::string, std::string> record_type_status;
    
    nlohmann::json to_json() const {
        nlohmann::json j;
        j["plugin_name"] = plugin_name;
        j["game_id"] = game_id;
        j["record_types_to_parse"] = record_types_to_parse;
        j["record_types_to_export_json"] = record_types_to_export_json;
        j["record_types_to_export_tres"] = record_types_to_export_tres;
        j["record_types_completed"] = record_types_completed;
        j["record_type_status"] = record_type_status;
        return j;
    }
    
    static TaskESM from_json(const nlohmann::json& j) {
        TaskESM task;
        task.plugin_name = j.value("plugin_name", "");
        task.game_id = j.value("game_id", "tes3");
        task.record_types_to_parse = j.value("record_types_to_parse", std::vector<std::string>{});
        task.record_types_to_export_json = j.value("record_types_to_export_json", std::vector<std::string>{});
        task.record_types_to_export_tres = j.value("record_types_to_export_tres", std::vector<std::string>{});
        task.record_types_completed = j.value("record_types_completed", std::vector<std::string>{});
        if (j.contains("record_type_status")) {
            task.record_type_status = j["record_type_status"].get<std::map<std::string, std::string>>();
        }
        return task;
    }
    
    void save(const fs::path& output_dir) const {
        fs::create_directories(output_dir);
        std::ofstream file(output_dir / "task-esm.json");
        file << to_json().dump(2);
    }
    
    static TaskESM load(const fs::path& path) {
        if (!fs::exists(path)) return TaskESM{};
        std::ifstream file(path);
        nlohmann::json j;
        file >> j;
        return from_json(j);
    }
};

struct TaskBSA {
    std::string plugin_name;
    std::string bsa_name;
    std::string bsa_path;
    std::vector<std::string> file_types_to_extract;
    std::vector<std::string> file_types_to_convert;
    std::map<std::string, std::string> file_status;
    std::map<std::string, std::string> conversion_status;
    std::vector<std::string> missing_textures;
    
    nlohmann::json to_json() const {
        nlohmann::json j;
        j["plugin_name"] = plugin_name;
        j["bsa_name"] = bsa_name;
        j["bsa_path"] = bsa_path;
        j["file_types_to_extract"] = file_types_to_extract;
        j["file_types_to_convert"] = file_types_to_convert;
        j["file_status"] = file_status;
        j["conversion_status"] = conversion_status;
        j["missing_textures"] = missing_textures;
        return j;
    }
    
    static TaskBSA from_json(const nlohmann::json& j) {
        TaskBSA task;
        task.plugin_name = j.value("plugin_name", "");
        task.bsa_name = j.value("bsa_name", "");
        task.bsa_path = j.value("bsa_path", "");
        task.file_types_to_extract = j.value("file_types_to_extract", std::vector<std::string>{});
        task.file_types_to_convert = j.value("file_types_to_convert", std::vector<std::string>{});
        if (j.contains("file_status")) {
            task.file_status = j["file_status"].get<std::map<std::string, std::string>>();
        }
        if (j.contains("conversion_status")) {
            task.conversion_status = j["conversion_status"].get<std::map<std::string, std::string>>();
        }
        task.missing_textures = j.value("missing_textures", std::vector<std::string>{});
        return task;
    }
    
    void save(const fs::path& output_dir) const {
        fs::create_directories(output_dir);
        std::ofstream file(output_dir / "task-bsa.json");
        file << to_json().dump(2);
    }
    
    static TaskBSA load(const fs::path& path) {
        if (!fs::exists(path)) return TaskBSA{};
        std::ifstream file(path);
        nlohmann::json j;
        file >> j;
        return from_json(j);
    }
};

struct TaskAssets {
    std::string game_id;
    std::string data_files_path;
    std::vector<std::string> asset_categories_to_process;
    std::map<std::string, std::string> asset_status;
    std::vector<std::string> missing_assets;
    
    nlohmann::json to_json() const {
        nlohmann::json j;
        j["game_id"] = game_id;
        j["data_files_path"] = data_files_path;
        j["asset_categories_to_process"] = asset_categories_to_process;
        j["asset_status"] = asset_status;
        j["missing_assets"] = missing_assets;
        return j;
    }
    
    static TaskAssets from_json(const nlohmann::json& j) {
        TaskAssets task;
        task.game_id = j.value("game_id", "tes3");
        task.data_files_path = j.value("data_files_path", "");
        task.asset_categories_to_process = j.value("asset_categories_to_process", std::vector<std::string>{});
        if (j.contains("asset_status")) {
            task.asset_status = j["asset_status"].get<std::map<std::string, std::string>>();
        }
        task.missing_assets = j.value("missing_assets", std::vector<std::string>{});
        return task;
    }
    
    void save(const fs::path& output_dir) const {
        fs::create_directories(output_dir);
        std::ofstream file(output_dir / "task-assets.json");
        file << to_json().dump(2);
    }
    
    static TaskAssets load(const fs::path& path) {
        if (!fs::exists(path)) return TaskAssets{};
        std::ifstream file(path);
        nlohmann::json j;
        file >> j;
        return from_json(j);
    }
};

// ============================================================================
// Manifest System
// ============================================================================

struct ExportManifest {
    std::string plugin_name;
    std::string game_id;
    std::string export_root;
    std::chrono::system_clock::time_point created_at;
    std::chrono::system_clock::time_point updated_at;
    std::string version = "1.0";
    
    // ESM data
    std::map<std::string, size_t> record_counts;
    std::set<std::string> record_types_exported_json;
    std::set<std::string> record_types_exported_tres;
    
    // BSA data
    std::map<std::string, std::string> extracted_files;
    std::map<std::string, std::string> converted_files;
    
    // Assets
    std::map<std::string, std::string> asset_files;     // category -> path
    std::set<std::string> asset_categories_complete;
    
    // Terrain
    std::map<std::string, std::string> terrain_files;   // grid_pos -> path
    size_t terrain_chunks_total = 0;
    size_t terrain_chunks_complete = 0;
    
    nlohmann::json to_json() const {
        nlohmann::json j;
        j["plugin_name"] = plugin_name;
        j["game_id"] = game_id;
        j["export_root"] = export_root;
        j["created_at"] = std::chrono::system_clock::to_time_t(created_at);
        j["updated_at"] = std::chrono::system_clock::to_time_t(updated_at);
        j["version"] = version;
        j["record_counts"] = record_counts;
        j["record_types_exported_json"] = record_types_exported_json;
        j["record_types_exported_tres"] = record_types_exported_tres;
        j["extracted_files"] = extracted_files;
        j["converted_files"] = converted_files;
        j["asset_files"] = asset_files;
        j["asset_categories_complete"] = asset_categories_complete;
        j["terrain_files"] = terrain_files;
        j["terrain_chunks_total"] = terrain_chunks_total;
        j["terrain_chunks_complete"] = terrain_chunks_complete;
        return j;
    }
    
    static ExportManifest from_json(const nlohmann::json& j) {
        ExportManifest m;
        m.plugin_name = j.value("plugin_name", "");
        m.game_id = j.value("game_id", "tes3");
        m.export_root = j.value("export_root", "");
        m.version = j.value("version", "1.0");
        if (j.contains("record_counts")) {
            m.record_counts = j["record_counts"].get<std::map<std::string, size_t>>();
        }
        if (j.contains("record_types_exported_json")) {
            m.record_types_exported_json = j["record_types_exported_json"].get<std::set<std::string>>();
        }
        if (j.contains("record_types_exported_tres")) {
            m.record_types_exported_tres = j["record_types_exported_tres"].get<std::set<std::string>>();
        }
        if (j.contains("extracted_files")) {
            m.extracted_files = j["extracted_files"].get<std::map<std::string, std::string>>();
        }
        if (j.contains("converted_files")) {
            m.converted_files = j["converted_files"].get<std::map<std::string, std::string>>();
        }
        if (j.contains("asset_files")) {
            m.asset_files = j["asset_files"].get<std::map<std::string, std::string>>();
        }
        if (j.contains("asset_categories_complete")) {
            m.asset_categories_complete = j["asset_categories_complete"].get<std::set<std::string>>();
        }
        if (j.contains("terrain_files")) {
            m.terrain_files = j["terrain_files"].get<std::map<std::string, std::string>>();
        }
        m.terrain_chunks_total = j.value("terrain_chunks_total", 0);
        m.terrain_chunks_complete = j.value("terrain_chunks_complete", 0);
        return m;
    }
    
    void save(const fs::path& output_dir) const {
        fs::create_directories(output_dir);
        std::ofstream file(output_dir / "export_manifest.json");
        file << to_json().dump(2);
    }
    
    static ExportManifest load(const fs::path& path) {
        if (!fs::exists(path)) return ExportManifest{};
        std::ifstream file(path);
        nlohmann::json j;
        file >> j;
        return from_json(j);
    }
};

// ============================================================================
// Tracking/Manifest Condition Helpers
// ============================================================================

inline bool should_track() {
    auto& settings = get_settings();
    settings.load();
    return settings.enable_tracking;
}

inline bool should_manifest() {
    auto& settings = get_settings();
    settings.load();
    return settings.enable_manifests;
}

inline bool should_audit() {
    auto& settings = get_settings();
    settings.load();
    return settings.enable_auditing;
}

inline bool is_verbose() {
    auto& settings = get_settings();
    settings.load();
    return settings.verbose;
}

// Conditional save functions
inline void save_manifest_if_enabled(const ExportManifest& manifest, const fs::path& output_dir) {
    if (should_manifest()) {
        manifest.save(output_dir);
    }
}

inline void save_task_if_enabled(const TaskESM& task, const fs::path& output_dir) {
    if (should_audit()) {
        task.save(output_dir);
    }
}

inline void save_task_if_enabled(const TaskBSA& task, const fs::path& output_dir) {
    if (should_audit()) {
        task.save(output_dir);
    }
}

inline void save_task_if_enabled(const TaskAssets& task, const fs::path& output_dir) {
    if (should_audit()) {
        task.save(output_dir);
    }
}

// ============================================================================
// Audit Commands
// ============================================================================

/**
 * vivec audit-esm-export [plugin] [export_root]
 * Checks export folder for plugin folders, logs each .json file by record type.
 * If incomplete, creates task-esm.json with record groups that still need parsing/saving.
 */
int cmd_audit_esm_export(const std::string& plugin_arg, const std::string& export_root_arg);

/**
 * vivec audit-asset-export [data_files] [export_root]
 * Checks export folder for Splash PNGs, Music folders/files, Video files.
 * Logs each asset file by file type.
 * If incomplete, creates task-assets.json with list of assets to convert.
 */
int cmd_audit_asset_export(const std::string& data_files_arg, const std::string& export_root_arg);

/**
 * vivec audit-bsa-export [plugin] [bsa_path] [export_root]
 * Checks export folder for BSA folders, logs each asset file by file type.
 * If incomplete, creates task-bsa.json with files still needing extraction/conversion.
 */
int cmd_audit_bsa_export(const std::string& plugin_arg, const std::string& bsa_arg, const std::string& export_root_arg);

/**
 * vivec audit-all [plugin] [export_root]
 * Runs all audits and generates a comprehensive report.
 */
int cmd_audit_all(const std::string& plugin_arg, const std::string& export_root_arg);

/**
 * vivec audit-terrain [plugin] [export_root]
 * Checks terrain export completeness (GLTF meshes, textures, JSON data).
 */
int cmd_audit_terrain(const std::string& plugin_arg, const std::string& export_root_arg);

/**
 * vivec manifest-show [plugin] [export_root]
 * Shows the current export manifest for a plugin.
 */
int cmd_manifest_show(const std::string& plugin_arg, const std::string& export_root_arg);

/**
 * vivec manifest-update [plugin] [export_root]
 * Updates the export manifest by scanning the export directory.
 */
int cmd_manifest_update(const std::string& plugin_arg, const std::string& export_root_arg);

/**
 * vivec manifest-generate [plugin] [export_root]
 * Generates a fresh manifest from the plugin data.
 */
int cmd_manifest_generate(const std::string& plugin_arg, const std::string& export_root_arg);

} // namespace vivec