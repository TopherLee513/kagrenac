/**
 * @file kagrenac/workshop/src/commands_workspace.cpp
 * @brief commands workspace.
 */

// kagrenac/workshop/src/commands_workspace.cpp
#include <vivec/commands.hpp>
#include <vivec/utils.hpp>

#include <keening/esm_reader.hpp>

#include <iostream>
#include <filesystem>
#include <sstream>

namespace fs = std::filesystem;

namespace vivec {

// ─── Workspace Commands ──────────────────────────────────────────────

int cmd_workspace_init(const CommandArgs& args) {
    auto& settings = get_settings();
    settings.load();
    
    if (args.size() > 0) {
        settings.data_files_path = args[0];
    }
    if (settings.working_plugin.empty()) {
        const fs::path base_plugin = find_morrowind_plugin(settings.data_files_path);
        if (!base_plugin.empty()) settings.working_plugin = base_plugin.filename().string();
    }
    if (args.has_flag("--export")) {
        settings.export_path = args.get_value("--export");
    }
    
    settings.initialized = true;
    settings.save();
    
    std::cout << "Workspace initialized:\n";
    std::cout << "  Data Files: " << settings.data_files_path << "\n";
    std::cout << "  Output data_files: " << (settings.export_path.empty() ? "./data_files (default)" : settings.export_path) << "\n";
    return 0;
}

int cmd_workspace_status(const CommandArgs&) {
    auto& settings = get_settings();
    settings.load();
    
    std::cout << "=== Vivec Status ===\n";
    std::cout << "Data Files:  " << (settings.data_files_path.empty() ? "(not set)" : settings.data_files_path) << "\n";
    std::cout << "Working Plugin: " << (settings.working_plugin.empty() ? "(not set)" : settings.working_plugin) << "\n";
    std::cout << "Output data_files: " << (settings.export_path.empty() ? "./data_files (default)" : settings.export_path) << "\n";
    std::cout << "Godot Project: " << (settings.godot_project_path.empty() ? "(not set)" : settings.godot_project_path) << "\n";
    std::cout << "Game ID:     " << settings.game_id << "\n";
    std::cout << "Wraithguard: " << (VIVEC_HAS_WRAITHGUARD ? "yes" : "no") << "\n";
    
    if (!settings.data_files_path.empty() && fs::exists(settings.data_files_path)) {
        auto plugins = scan_plugins(settings.data_files_path);
        std::cout << "Plugins:     " << plugins.size() << " found\n";
        if (!settings.working_plugin.empty()) {
            std::cout << "Active:      " << settings.working_plugin << "\n";
        }
    }
    return 0;
}

int cmd_workspace_use(const CommandArgs& args) {
    if (args.size() < 1) {
        std::cerr << "Usage: use <Data Files path | plugin_name_or_index>\n";
        return 1;
    }

    auto& settings = get_settings();
    settings.load();

    std::string selector = args[0];

    // Directory → set Data Files root (same role as workspace-init)
    if (fs::is_directory(selector)) {
        settings.data_files_path = fs::absolute(selector).string();
        if (settings.working_plugin.empty()) {
            const fs::path base = find_morrowind_plugin(settings.data_files_path);
            if (!base.empty()) settings.working_plugin = base.filename().string();
        }
        settings.initialized = true;
        settings.save();
        auto plugins = scan_plugins(settings.data_files_path);
        std::cout << "Data Files: " << settings.data_files_path << "\n";
        std::cout << "Plugins:    " << plugins.size() << " found\n";
        return 0;
    }

    if (settings.data_files_path.empty()) {
        std::cerr << "Data Files path not set. Run: use <Data Files path>\n"
                  << "  or: workspace-init <path>\n";
        return 1;
    }

    auto plugins = scan_plugins(settings.data_files_path);
    if (plugins.empty()) {
        std::cerr << "No plugins found in: " << settings.data_files_path << "\n";
        return 1;
    }

    std::string filename;

    bool is_number = !selector.empty();
    for (char c : selector) {
        if (!std::isdigit(static_cast<unsigned char>(c))) {
            is_number = false;
            break;
        }
    }

    if (is_number) {
        int idx = std::stoi(selector) - 1;
        if (idx < 0 || idx >= (int)plugins.size()) {
            std::cerr << "Index out of range (1-" << plugins.size() << ")\n";
            return 1;
        }
        filename = plugins[idx].filename;
    } else {
        // Accept "Morrowind.esm", "Morrowind", or a full path under Data Files
        fs::path as_path(selector);
        std::string base = as_path.filename().string();
        for (const auto& p : plugins) {
            if (p.filename == selector || p.stem == selector ||
                p.filename == base || p.stem == as_path.stem().string()) {
                filename = p.filename;
                break;
            }
        }
        if (filename.empty()) {
            std::cerr << "Plugin not found: " << selector << "\n";
            return 1;
        }
    }

    settings.working_plugin = filename;
    settings.save();

    std::cout << "Working plugin set to: " << filename << "\n";
    return 0;
}

int cmd_set_export(const CommandArgs& args) {
    if (args.size() < 1) {
        std::cerr << "Usage: set-data-files-output <data_files-output-folder> (alias: set-export)\n";
        return 1;
    }
    
    auto& settings = get_settings();
    settings.load();
    settings.export_path = args[0];
    settings.save();
    
    std::cout << "Output data_files folder set to: " << settings.export_path << "\n";
    return 0;
}

// cmd_masters / cmd_load_order: see commands_plugin.cpp

// ─── Godot Project ────────────────────────────────────────────────────

int cmd_godot_project_init(const CommandArgs& args) {
    auto& settings = get_settings();
    settings.load();
    std::string path = args.size() > 0 ? args[0] :
                       (settings.godot_project_path.empty() ? default_godot_project_path() : settings.godot_project_path);
    bool force = args.has_flag("--force");

    fs::path root = resolve_godot_project_path(path);
    if (fs::exists(root / "project.godot") && !force) {
        settings.godot_project_path = root.string();
        settings.save();
        std::cout << "Godot project already initialized: " << root << "\n";
        return 0;
    }
    fs::create_directories(root / "tes3");
    fs::create_directories(root / "scenes");
    fs::create_directories(root / "scripts");

    std::ofstream project(root / "project.godot");
    if (!project) { std::cerr << "Cannot write " << (root / "project.godot") << "\n"; return 1; }
    project << "config_version=5\n\n[application]\nconfig/name=\"Kagrenac\"\n"
            << "run/main_scene=\"res://scenes/main.tscn\"\n\n"
            << "[rendering]\nrenderer/rendering_method=\"gl_compatibility\"\n"
            << "renderer/rendering_method.mobile=\"gl_compatibility\"\n";

    std::ofstream script(root / "scripts" / "kagrenac_main.gd");
    script << "extends Node3D\n\n@export var world_scene: PackedScene\n\nfunc _ready() -> void:\n    if world_scene != null:\n        add_child(world_scene.instantiate())\n";

    std::ofstream scene(root / "scenes" / "main.tscn");
    scene << "[gd_scene load_steps=2 format=3]\n\n"
          << "[ext_resource type=\"Script\" path=\"res://scripts/kagrenac_main.gd\" id=\"1_script\"]\n\n"
          << "[node name=\"Kagrenac\" type=\"Node3D\"]\nscript = ExtResource(\"1_script\")\n";

    if (!project || !script || !scene) {
        std::cerr << "Failed while writing Godot project files.\n"; return 1;
    }
    settings.godot_project_path = root.string();
    settings.save();
    std::cout << "Godot project initialized at: " << root << "\n";
    std::cout << "Godot Project Mode will write generated game data inside this folder.\n";
    return 0;
}

// ─── Cache Commands ──────────────────────────────────────────────────

int cmd_cache_status(const CommandArgs&) {
    std::cerr << "cache-status: not implemented\n";
    return 1;
}

int cmd_cache_clear(const CommandArgs&) {
    std::cerr << "cache-clear: not implemented\n";
    return 1;
}

// ─── Stub / deferred Commands ─────────────────────────────────────────

int cmd_export_assets(const CommandArgs&) {
    std::cerr << "export-assets: not implemented — use extract-all / export-bsa\n";
    return 1;
}

int cmd_build(const CommandArgs& args) {
    return cmd_build_all(args);
}

int cmd_export_cells(const CommandArgs& args) {
    extern int cmd_export_scene(const CommandArgs&);
    return cmd_export_scene(args);
}

int cmd_export_interior(const CommandArgs&) {
    std::cerr << "export-interior: not implemented\n";
    return 1;
}

int cmd_export_exterior(const CommandArgs&) {
    std::cerr << "export-exterior: not implemented\n";
    return 1;
}

int cmd_verify(const CommandArgs& args) {
    auto& settings = get_settings();
    settings.load();
    fs::path root;
    if (args.has_flag("--godot") || !settings.godot_project_path.empty()) {
        root = args.get_value("--godot-project", settings.godot_project_path);
        if (root.empty()) root = default_godot_project_path();
        root = fs::absolute(root);
    } else if (!settings.export_path.empty()) {
        root = fs::absolute(settings.export_path);
    } else {
        root = fs::absolute("./data_files");
    }
    std::cout << "=== Build Verification ===\n";
    std::cout << "Root: " << root << "\n";
    size_t tres = 0, scenes = 0, binaries = 0, json = 0;
    std::error_code ec;
    if (!fs::is_directory(root, ec)) { std::cerr << "Output root does not exist.\n"; return 1; }
    for (fs::recursive_directory_iterator it(root, ec), end; it != end && !ec; it.increment(ec)) {
        if (!it->is_regular_file(ec)) continue;
        const auto ext = it->path().extension().string();
        if (ext == ".tres") ++tres; else if (ext == ".tscn") ++scenes;
        else if (ext == ".bin") ++binaries; else if (ext == ".json") ++json;
    }
    std::cout << "Resources (.tres): " << tres << "\n"
              << "Scenes (.tscn):   " << scenes << "\n"
              << "Binary (.bin):    " << binaries << "\n"
              << "JSON indexes:      " << json << "\n";
    if (args.has_flag("--godot") || !settings.godot_project_path.empty()) {
        const bool project = fs::is_regular_file(root / "project.godot", ec);
        const bool main = fs::is_regular_file(root / "scenes" / "main.tscn", ec);
        std::cout << "project.godot:     " << (project ? "PASS" : "MISSING") << "\n"
                  << "main.tscn:         " << (main ? "PASS" : "MISSING") << "\n";
        return project && main ? 0 : 1;
    }
    return (tres || scenes || binaries || json) ? 0 : 1;
}

int cmd_doctor(const CommandArgs&) {
    std::cerr << "doctor: not implemented\n";
    return 1;
}

int cmd_list_missing_assets(const CommandArgs&) {
    std::cerr << "list-missing-assets: not implemented\n";
    return 1;
}

} // namespace vivec
