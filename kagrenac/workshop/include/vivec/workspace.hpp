/**
 * @file kagrenac/workshop/include/vivec/workspace.hpp
 * @brief workspace.
 */

// kagrenac/workshop/include/vivec/workspace.hpp
#pragma once

#include <string>
#include <vector>
#include <optional>
#include <filesystem>

namespace vivec {

namespace fs = std::filesystem;

/**
 * Persistent workspace configuration for Vivec.
 * Stored as JSON next to the binary or in a user-config location.
 */
struct WorkspaceConfig {
    std::string data_files_root;     // path to Morrowind Data Files
    std::string export_root;         // selected output data_files root
    std::string active_plugin;       // currently selected plugin name
    std::string godot_project_root;  // optional Godot project path
    std::vector<std::string> recent_plugins;

    bool valid() const {
        return !data_files_root.empty() && fs::is_directory(data_files_root);
    }
};

class Workspace {
public:
    static Workspace& instance();

    /** Load from default location (creates empty if missing). */
    bool load();
    bool save() const;

    const WorkspaceConfig& config() const { return cfg_; }
    WorkspaceConfig& config() { return cfg_; }

    void set_data_files(const std::string& path);
    void set_export_root(const std::string& path);
    void set_active_plugin(const std::string& name);
    void set_godot_project(const std::string& path);

    /** Scan data_files_root for .esm / .esp / .omwaddon. */
    std::vector<std::string> list_plugins() const;

    /** Resolve a plugin name or relative path against data_files_root. */
    std::optional<std::string> resolve_plugin_path(const std::string& name_or_path) const;

    /** Default config file path. */
    static fs::path config_path();

private:
    Workspace() = default;
    WorkspaceConfig cfg_;
};

} // namespace vivec
