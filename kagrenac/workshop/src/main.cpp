/**
 * @file kagrenac/workshop/src/main.cpp
 * @brief main.
 */

// kagrenac/workshop/src/main.cpp
#include <vivec/commands.hpp>
#include <vivec/command_aliases.hpp>
#include <vivec/workspace.hpp>
#include <vivec/tui.hpp>

#include <iostream>
#include <map>
#include <string>

using CommandMap = std::map<std::string, vivec::CommandFunction>;

static CommandMap build_command_map() {
    // Canonical names use underscores. resolve_command() maps dashes ↔ underscores.
    CommandMap m = {
        {"tui",                      vivec::cmd_tui},
        // workspace
        {"workspace_init",          vivec::cmd_workspace_init},
        {"status",                  vivec::cmd_workspace_status},
        {"use",                     vivec::cmd_workspace_use},
        {"set_export",              vivec::cmd_set_export},
        {"set_data_files_output",   vivec::cmd_set_export},

        // identity
        {"info",                    vivec::cmd_info},
        {"masters",                 vivec::cmd_masters},
        {"load_order",              vivec::cmd_load_order},

        // plugin / keening
        {"dump",                    vivec::cmd_dump},
        {"clean",                   vivec::cmd_clean},
        {"patch",                   vivec::cmd_patch},
        {"find",                    vivec::cmd_find},
        {"convert",                 vivec::cmd_convert},
        {"plugin_json",             vivec::cmd_plugin_json},
        {"plugin_text",             vivec::cmd_plugin_text},
        {"plugin_godot",            vivec::cmd_plugin_godot},
        {"stats",                   vivec::cmd_stats},
        {"audit",                   vivec::cmd_audit},
        {"validate",                vivec::cmd_validate},
        {"manifest",                vivec::cmd_manifest},

        // assets / sunder
        {"export_bsa",              vivec::cmd_export_bsa},
        {"export_assets",           vivec::cmd_export_assets},
        {"convert_nif",             vivec::cmd_convert_nif},
        {"convert_nif_batch",       vivec::cmd_convert_nif_batch},
        {"convert_textures",        vivec::cmd_convert_textures},
        {"convert_video",           vivec::cmd_convert_video},
        {"convert_videos",          vivec::cmd_convert_videos},
        {"convert_splash",          vivec::cmd_convert_splash},
        {"copy_music",              vivec::cmd_copy_music},

        // simple BSA extract / list (workspace data_files_path + working_plugin)
        {"extract_meshes",          vivec::cmd_extract_meshes},
        {"extract_textures",        vivec::cmd_extract_textures},
        {"extract_all",             vivec::cmd_extract_all},
        {"extract_folder",          vivec::cmd_extract_folder},
        {"list_folder",             vivec::cmd_list_folder},
        {"list_bsa",                vivec::cmd_list_bsa},
        
                {"get_meshes",              vivec::cmd_get_meshes},
        {"get_models",              vivec::cmd_get_models},
        {"get_animations",          vivec::cmd_get_animations},
        {"get_sound",               vivec::cmd_get_sound},
        {"copy_sound",              vivec::cmd_copy_sound},
        {"get_audio",               vivec::cmd_get_audio},
        {"get_bsa",                 vivec::cmd_get_bsa},
        {"get_all",                 vivec::cmd_get_bsa},
        {"get_plugin_assets",       vivec::cmd_get_plugin_assets},
        {"asset_manifest",          vivec::cmd_index_assets},
        {"index_assets",             vivec::cmd_index_assets},
        {"scan_assets",             vivec::cmd_scan_assets},
        {"get_textures",            vivec::cmd_get_textures},
        {"get_icons",               vivec::cmd_get_icons},
        {"get_bookart",             vivec::cmd_get_bookart},
        {"convert_icons",           vivec::cmd_convert_icons},
        {"convert_bookart",         vivec::cmd_convert_bookart},
        {"extract_icons",           vivec::cmd_extract_icons},
        {"extract_bookart",         vivec::cmd_extract_bookart},
        {"get_images",              vivec::cmd_get_images},
        {"clean_raw",               vivec::cmd_clean_raw},

        // pipeline (wraithguard optional – cmds no-op / error if not linked)
        {"build_all",               vivec::cmd_build_all},
        {"build",                   vivec::cmd_build},
        {"build_world",             vivec::cmd_build_world},
        {"export_json",             vivec::cmd_export_json},
        {"export_bin",              vivec::cmd_export_bin},
        {"export_plugin",           vivec::cmd_export_plugin},
        {"export_all_plugins",      vivec::cmd_export_all_plugins},
        {"export_terrain",          vivec::cmd_export_terrain},
        {"export_tres",             vivec::cmd_export_tres},
        {"export_scene",            vivec::cmd_export_scene},
        {"export_world",            vivec::cmd_export_world},
        {"export_cells",            vivec::cmd_export_cells},
        {"export_interior",         vivec::cmd_export_interior},
        {"export_exterior",         vivec::cmd_export_exterior},

        // verification
        {"verify",                  vivec::cmd_verify},
        {"doctor",                  vivec::cmd_doctor},
        {"list_missing_assets",     vivec::cmd_list_missing_assets},

        // godot
        {"godot_project_init",      vivec::cmd_godot_project_init},

        // cache
        {"cache_status",            vivec::cmd_cache_status},
        {"cache_clear",             vivec::cmd_cache_clear},
    };
    return m;
}

void print_usage() {
    std::cout << R"(
Kagrenac / Vivec 0.2.1 — Morrowind → structured data + assets (+ optional Godot)

Commands accept dashes or underscores:  convert-nif  ==  convert_nif

Workspace:
  use <Data Files path>         Set Data Files directory
  use <N|name>                  Select working plugin (after Data Files is set)
  workspace-init [path]         Initialize workspace (alias: init)
  set-data-files-output <path>  Select the output data_files folder
  set-export <path>             Alias for set-data-files-output
  status                        Show workspace
  tui                           Launch the interactive terminal UI

Keening (required):
  info / masters / load-order / dump / stats / audit / find / validate
  audit <plugin> [--type TYPE] [--game ID]  Parse records with explicit TES4-family identity
  plugin-json / plugin-text / plugin-godot / export-bin / export-plugin / export-all-plugins / convert / clean / patch
  validate / manifest           Validate/export plugin metadata

Sunder (required):
  export-bsa / convert-nif / convert-nif-batch / convert-textures
  convert-video(s) / convert-splash / copy-music

BSA extract / list (uses data_files_path + working_plugin BSA by default):
  extract-meshes [Optional.bsa] [--convert]
  extract-textures / extract-icons / extract-bookart
  extract-all / extract-folder <folder>
  get-meshes [Optional.bsa] [--glb] [--no-collision]
  get-models [Optional.bsa] [--glb] [--no-collision]  NIF + KF
  get-animations [Optional.bsa]  Convert Morrowind .kf → .anim.gltf
  get-bsa / get-all [Optional.bsa]  Convert the whole BSA in-memory
  get-plugin-assets [Optional.plugin]  Import only assets referenced by a plugin
  asset-manifest [plugin]              Index referenced assets and their sources
  scan-assets [Optional.bsa]  Scan loose Data Files or BSA assets by folder/type
  get-textures / get-icons / get-bookart / get-images
  get-sound [Optional.bsa]    Copy Sound assets from a BSA without raw extraction
  copy-sound [Sound dir]      Copy loose Data Files/Sound assets
  get-audio                   Copy loose Music + Sound assets
  convert-textures / convert-icons / convert-bookart / convert-nif-batch
  list-folder <folder> / list-bsa
  clean-raw [--meshes] [--textures|--images] [--all] [--dry-run]

Wraithguard (optional, ENABLE_GODOT):
  build-all [plugin]            Build Morrowind by default; --goty adds Tribunal + Bloodmoon
    --godot-project <path>       Write a self-contained Godot project here
    --export <data_files-path>   Select the command-line data_files output root
    --godot                       Build a baked Godot project
    --stream / --hybrid           Build a streamed or hybrid Godot project
    --engine-data                  Build engine-neutral converted data (no Godot shell)
  export-tres / export-json / export-terrain / export-scene
  export-cells / verify / doctor / list-missing-assets   (not implemented — exit 1)
  godot-project-init [path]

Examples:
  vivec use "/path/Data Files"
  vivec set-data-files-output ./data_files
  vivec use Morrowind.esm
  vivec extract-meshes --convert
  vivec convert-nif-batch
  vivec build-all Morrowind.esm
)";
}

int main(int argc, char** argv) {
    if (argc < 2) {
        print_usage();
        return 0;
    }
    if (std::string(argv[1]) == "--help" || std::string(argv[1]) == "-h" ||
        vivec::normalize_command(argv[1]) == "help") {
        print_usage();
        return 0;
    }

    // Normalize: convert-splash → convert_splash, then alias map
    std::string raw = argv[1];
    std::string canon = vivec::resolve_command(raw);

    static const CommandMap commands = build_command_map();
    auto it = commands.find(canon);
    if (it == commands.end()) {
        // Also try raw normalized form without alias table miss
        std::string norm = vivec::normalize_command(raw);
        it = commands.find(norm);
    }
    if (it == commands.end()) {
        std::cerr << "Unknown command: " << raw << " (resolved: " << canon << ")\n";
        print_usage();
        return 1;
    }

    // argv[1] is the command; CommandArgs sees remaining tokens
    vivec::CommandArgs args(argc - 1, argv + 1);
    // Drop the command token from positional args if present
    if (!args.args.empty() &&
        (vivec::normalize_command(args.args[0]) == canon ||
         args.args[0] == raw)) {
        args.args.erase(args.args.begin());
    }
    return it->second(args);
}

