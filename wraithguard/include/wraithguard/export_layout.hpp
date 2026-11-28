/**
 * @file wraithguard/include/wraithguard/export_layout.hpp
 * @brief export layout.
 */

// wraithguard/include/wraithguard/export_layout.hpp
#pragma once

#include "wraithguard/conversion_context.hpp"

#include <filesystem>
#include <string>
#include <iostream>

namespace wraithguard {

namespace fs = std::filesystem;

/**
 * Canonical export tree:
 *
 *   EXPORT_ROOT/
 *   └── GAME_ID/                                e.g. tes3
 *       └── data_files/
 *           ├── music/
 *           ├── textures/                    # loose converted textures
 *           ├── video/
 *           ├── splash/
 *           ├── PLUGIN_NAME/                    e.g. Morrowind.esm
 *           │   ├── *.tres
 *           │   ├── scenes/
 *           │   ├── json/                       # optional
 *           │   └── terrain/
 *           │       ├── land/                   # one glTF (+ sidecars) per LAND grid
 *           │       │   └── GRID_X_GRID_Y.gltf
 *           └── ARCHIVE_NAME/                   e.g. Morrowind.bsa
 *               ├── meshes/
 *               ├── textures/
 *               ├── sounds/
 *               └── terrain/                    # BSA-sourced terrain textures if any
 */
struct ExportLayout {
    static std::string game_root(const ConversionContext& ctx) {
        if ((ctx.build_mode == BuildMode::GodotProject ||
             ctx.build_mode == BuildMode::GodotStream ||
             ctx.build_mode == BuildMode::GodotHybrid) &&
            !ctx.godot_project_root.empty()) {
            return fs::path(ctx.godot_project_root).string();
        }
        return (fs::path(ctx.export_root) / ctx.identity.game_id).string();
    }

    static std::string data_files_root(const ConversionContext& ctx) {
        const bool project = ctx.build_mode == BuildMode::GodotProject ||
                             ctx.build_mode == BuildMode::GodotStream ||
                             ctx.build_mode == BuildMode::GodotHybrid;
        if (project) {
            // The project directory is the output root; keep the TES namespace
            // below it so the whole folder is directly openable by Godot.
            return (fs::path(game_root(ctx)) / ctx.identity.game_id / "data_files").string();
        }
        return (fs::path(game_root(ctx)) / "data_files").string();
    }

    static std::string plugin_root(const ConversionContext& ctx) {
        return (fs::path(data_files_root(ctx)) / ctx.identity.plugin_name).string();
    }

    static std::string plugin_tres(const ConversionContext& ctx) {
        return (fs::path(plugin_root(ctx)) / (ctx.identity.plugin_name + ".tres")).string();
    }

    static std::string scenes_dir(const ConversionContext& ctx) {
        return (fs::path(plugin_root(ctx)) / "scenes").string();
    }

    static std::string json_dir(const ConversionContext& ctx) {
        return (fs::path(plugin_root(ctx)) / "json").string();
    }

    // ─── Terrain (plugin-side LAND products) ────────────────────

    static std::string terrain_dir(const ConversionContext& ctx) {
        return (fs::path(plugin_root(ctx)) / "terrain").string();
    }

    /** Per-grid LAND meshes: terrain/land/GRID_X_GRID_Y.gltf. */
    static std::string terrain_land_dir(const ConversionContext& ctx) {
        return (fs::path(terrain_dir(ctx)) / "land").string();
    }

    static std::string terrain_land_file(const ConversionContext& ctx, int grid_x, int grid_y) {
        return (fs::path(terrain_land_dir(ctx)) /
                (std::to_string(grid_x) + "_" + std::to_string(grid_y) + ".gltf")).string();
    }

    /** Terrain is intentionally tile-based. There is no combined terrain mesh, atlas,
     * or heightmap side-product in the normal baked pipeline. LAND itself is the
     * authoritative height source; each exported tile is independently loadable. */

    // ─── BSA-side converted assets ──────────────────────────────

    static std::string bsa_name(const ConversionContext& ctx) {
        if (!ctx.bsa_path.empty())
            return fs::path(ctx.bsa_path).filename().string();
        fs::path p = ctx.identity.plugin_name;
        std::string stem = p.stem().string();
        if (stem.empty()) stem = "Morrowind";
        return stem + ".bsa";
    }

    static std::string bsa_root(const ConversionContext& ctx) {
        return (fs::path(data_files_root(ctx)) / bsa_name(ctx)).string();
    }

    static std::string meshes_dir(const ConversionContext& ctx) {
        return (fs::path(bsa_root(ctx)) / "meshes").string();
    }

    static std::string textures_dir(const ConversionContext& ctx) {
        return (fs::path(bsa_root(ctx)) / "textures").string();
    }

    static std::string sounds_dir(const ConversionContext& ctx) {
        return (fs::path(bsa_root(ctx)) / "sound").string();
    }

    /** Terrain textures that originated in the BSA (if separated). */
    static std::string bsa_terrain_dir(const ConversionContext& ctx) {
        return (fs::path(bsa_root(ctx)) / "terrain").string();
    }

    static std::string music_dir(const ConversionContext& ctx) {
        return (fs::path(data_files_root(ctx)) / "music").string();
    }

    static std::string video_dir(const ConversionContext& ctx) {
        return (fs::path(data_files_root(ctx)) / "video").string();
    }

    static std::string splash_dir(const ConversionContext& ctx) {
        return (fs::path(data_files_root(ctx)) / "splash").string();
    }

    static std::string game_assets_dir(const ConversionContext& ctx) {
        return data_files_root(ctx);
    }

    static bool ensure_dirs(const ConversionContext& ctx) {
        const std::vector<std::string> dirs = {
            data_files_root(ctx), plugin_root(ctx), scenes_dir(ctx), json_dir(ctx),
            terrain_dir(ctx), terrain_land_dir(ctx), bsa_root(ctx),
            meshes_dir(ctx), textures_dir(ctx), sounds_dir(ctx), bsa_terrain_dir(ctx),
            music_dir(ctx), video_dir(ctx), splash_dir(ctx)
        };
        for (const auto& dir : dirs) {
            std::error_code ec;
            fs::create_directories(dir, ec);
            if (ec && !fs::exists(dir)) {
                std::cerr << "Failed to create directory: " << dir
                          << ": " << ec.message() << "\n";
                return false;
            }
        }
        return true;
    }
};

} // namespace wraithguard
