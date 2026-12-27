/**
 * @file kagrenac/workshop/include/vivec/command_aliases.hpp
 * @brief command aliases.
 */

// vivec/command_aliases.hpp
// Normalize CLI tokens: convert-nif == convert_nif
#pragma once

#include <string>
#include <cctype>
#include <unordered_map>

namespace vivec {

/** Lowercase and map '-' → '_' so one registry key works. */
inline std::string normalize_command(std::string s) {
    for (char& c : s) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (c == '-')
            c = '_';
    }
    return s;
}

/**
 * Canonical command names (underscore form) that exist in main.cpp's map.
 * Aliases resolve to these. Do not list archived/unwired commands here.
 */
inline const std::unordered_map<std::string, std::string>& command_canon() {
    static const std::unordered_map<std::string, std::string> m = {
        // workspace
        {"workspace_init",        "workspace_init"},
        {"init",                  "workspace_init"},
        {"status",                "status"},
        {"workspace_status",      "status"},
        {"use",                   "use"},
        {"workspace_use",         "use"},
        {"set_export",            "set_export"},
        {"setexport",             "set_export"},

        // identity
        {"info",                  "info"},
        {"masters",               "masters"},
        {"load_order",            "load_order"},
        {"loadorder",             "load_order"},

        // plugin / keening
        {"dump",                  "dump"},
        {"clean",                 "clean"},
        {"patch",                 "patch"},
        {"find",                  "find"},
        {"convert",               "convert"},
        {"stats",                 "stats"},
        {"validate",              "validate"},
        {"manifest",              "manifest"},

        // assets / sunder
        {"export_bsa",            "export_bsa"},
        {"export_assets",         "export_assets"},
        {"convert_nif",           "convert_nif"},
        {"convert_nif_batch",     "convert_nif_batch"},
        {"nif_batch",             "convert_nif_batch"},
        {"convert_textures",      "convert_textures"},
        {"convert_video",         "convert_video"},
        {"convert_videos",        "convert_videos"},
        {"convert_splash",        "convert_splash"},
        {"copy_music",            "copy_music"},

        // BSA extract / list
        {"extract_meshes",        "extract_meshes"},
        {"extract_textures",      "extract_textures"},
        {"extract_all",           "extract_all"},
        {"extract_folder",        "extract_folder"},
        {"list_folder",           "list_folder"},
        
        {"get_meshes",             "get_meshes"},
        {"convert_meshes",          "get_meshes"},
        {"scan_assets",            "scan_assets"},
        {"scan_data",              "scan_assets"},
        {"get_textures",           "get_textures"},
        {"get_icons",              "get_icons"},
        {"get_bookart",            "get_bookart"},
        {"convert_icons",          "convert_icons"},
        {"convert_bookart",        "convert_bookart"},
        {"extract_icons",          "extract_icons"},
        {"extract_bookart",        "extract_bookart"},
        {"get_images",             "get_images"},
        {"get_sound",              "get_sound"},
        {"copy_sound",             "copy_sound"},
        {"get_audio",              "get_audio"},
        {"convert_images",          "get_images"},
        {"clean_raw",             "clean_raw"},
        
        {"clean_extracted",       "clean_raw"},
        {"list_bsa",              "list_bsa"},
        {"tui",                   "tui"},

        // pipeline
        {"build_all",             "build_all"},
        {"build",                 "build"},
        {"build_world",           "build_world"},
        {"export_json",           "export_json"},
        {"export_terrain",        "export_terrain"},
        {"export_tres",           "export_tres"},
        {"export_scene",          "export_scene"},
        {"export_world",          "export_world"},
        {"export_scenes",         "export_scene"},
        {"export_cells",          "export_cells"},
        {"export_interior",       "export_interior"},
        {"export_exterior",       "export_exterior"},

        // verification
        {"verify",                "verify"},
        {"doctor",                "doctor"},
        {"list_missing",          "list_missing_assets"},
        {"list_missing_assets",   "list_missing_assets"},

        // godot
        {"godot_project_init",    "godot_project_init"},
        {"godot_init",            "godot_project_init"},
        {"godot_project",         "godot_project_init"},

        // cache
        {"cache_status",          "cache_status"},
        {"cache_clear",           "cache_clear"},
    };
    return m;
}

/** Returns canonical name (may be pass-through if unknown). */
inline std::string resolve_command(const std::string& raw) {
    const std::string key = normalize_command(raw);
    const auto& m = command_canon();
    auto it = m.find(key);
    if (it != m.end())
        return it->second;
    for (const auto& kv : m) {
        if (kv.second == key)
            return key;
    }
    return key;
}

} // namespace vivec
