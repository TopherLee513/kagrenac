/**
 * @file conversion_context.hpp
 * @brief Conversion pipeline configuration: build modes, stages, filters, and context.
 *
 * @details
 * Build modes define what is produced at *build time* versus what is resolved at
 * *runtime* by GodowindRuntime:
 *
 * | Mode | Build-time work | Runtime |
 * |------|-----------------|---------|
 * | GodotStream | Project shell only (no conversion) | Reads real Data Files via Keening+Sunder |
 * | GodotProject (baked) | Full load-order parse + asset conversion | Self-contained project |
 * | GodotHybrid | Bake overrides; base assets may stay external | Mixed |
 * | ExportTree / EngineData | Traditional export tree | N/A |
 */

#pragma once

#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace wraithguard {

/**
 * @brief Output strategy for the conversion pipeline.
 *
 * @note GodotStream must never run Parse or any Convert* stage. The pipeline
 *       enforces this with a hard reject; do not weaken that invariant.
 */
enum class BuildMode {
    ExportTree,      ///< Traditional Kagrenac export tree, partitioned by game and Data Files.
    GodotProject,    ///< Self-contained Godot project (baked assets + records).
    GodotStream,     ///< Godot shell only; runtime mounts external Data Files.
    GodotHybrid,     ///< Baked overrides plus external base-game assets.
    EngineData       ///< Engine-neutral data tree; no Godot project files.
};

/** @brief Human-readable name for logging and CLI. */
inline const char* build_mode_name(BuildMode mode) {
    switch (mode) {
        case BuildMode::ExportTree: return "export";
        case BuildMode::GodotProject: return "godot";
        case BuildMode::GodotStream: return "godot-stream";
        case BuildMode::GodotHybrid: return "godot-hybrid";
        case BuildMode::EngineData: return "engine-data";
        default: return "unknown";
    }
}

/**
 * @brief True when the mode writes a Godot project root (project.godot, etc.).
 */
inline bool is_godot_project_mode(BuildMode mode) {
    return mode == BuildMode::GodotProject ||
           mode == BuildMode::GodotStream ||
           mode == BuildMode::GodotHybrid;
}

/**
 * @brief True when build-time must not convert or parse Bethesda assets.
 */
inline bool is_stream_only_mode(BuildMode mode) {
    return mode == BuildMode::GodotStream;
}

/**
 * @brief Identity of a primary plugin as discovered by Keening.
 *
 * For multi-plugin (GOTY) builds, ConversionContext::plugin_load_order holds
 * the full ordered list; plugin_name is the primary/last plugin used for
 * output layout naming.
 */
struct PluginIdentity {
    std::string game_id;       ///< e.g. "tes3", "tes4"
    std::string plugin_name;   ///< e.g. "Morrowind.esm" or "Bloodmoon.esm"
    std::string plugin_path;   ///< Absolute or workspace-relative path
    std::vector<std::string> masters; ///< Declared masters from the primary plugin header
    int load_order_index = 0;
};

/**
 * @brief Optional filters for selective / incremental conversion.
 * Empty vectors mean "no restriction".
 */
struct ConversionFilter {
    std::vector<std::string> record_types;   ///< e.g. {"LAND","CELL","LTEX"}
    std::vector<std::string> mesh_globs;
    std::vector<std::string> texture_globs;
    std::vector<std::string> cell_names;
    bool interiors_only    = false;
    bool exteriors_only    = false;
    bool skip_terrain      = false;
    bool skip_videos       = false;
    bool skip_sounds       = false;
    bool skip_nif          = false;
    bool skip_textures     = false;
    bool continue_on_error = true;
};

/**
 * @brief Pipeline stages. Order is significant for build-all.
 *
 * Stream mode only permits Scenes and Verify.
 */
enum class Stage {
    Parse = 0,
    Json,
    ExtractBsa,
    ConvertTextures,
    ConvertNif,
    ConvertAudio,
    ConvertVideo,
    Terrain,
    Tres,
    Scenes,
    Verify
};

inline const char* stage_name(Stage stage) {
    switch (stage) {
        case Stage::Parse:            return "parse";
        case Stage::Json:             return "json";
        case Stage::ExtractBsa:       return "extract_bsa";
        case Stage::ConvertTextures:  return "convert_textures";
        case Stage::ConvertNif:       return "convert_nif";
        case Stage::ConvertAudio:     return "convert_audio";
        case Stage::ConvertVideo:     return "convert_video";
        case Stage::Terrain:          return "terrain";
        case Stage::Tres:             return "tres";
        case Stage::Scenes:           return "scenes";
        case Stage::Verify:           return "verify";
        default:                      return "unknown";
    }
}

inline std::optional<Stage> stage_from_string(const std::string& name) {
    if (name == "parse")             return Stage::Parse;
    if (name == "json")              return Stage::Json;
    if (name == "extract_bsa" || name == "bsa" || name == "assets") return Stage::ExtractBsa;
    if (name == "convert_textures" || name == "textures") return Stage::ConvertTextures;
    if (name == "convert_nif" || name == "nif") return Stage::ConvertNif;
    if (name == "convert_audio" || name == "audio" || name == "sound") return Stage::ConvertAudio;
    if (name == "convert_video" || name == "video" || name == "videos") return Stage::ConvertVideo;
    if (name == "terrain")           return Stage::Terrain;
    if (name == "tres" || name == "data") return Stage::Tres;
    if (name == "scenes" || name == "scene") return Stage::Scenes;
    if (name == "verify")            return Stage::Verify;
    return std::nullopt;
}

/**
 * @brief Full context passed through the conversion pipeline.
 *
 * plugin_load_order is the authoritative multi-plugin order for Parse and
 * asset resolution (Morrowind, Tribunal, Bloodmoon for GOTY). When empty,
 * the pipeline falls back to the primary plugin path plus its declared masters.
 */
struct ConversionContext {
    PluginIdentity identity;
    std::string data_files_root;
    std::string export_root;
    std::string godot_project_root;
    BuildMode build_mode = BuildMode::ExportTree;
    std::string bsa_path;  ///< Optional BSA override; empty = auto from load order
    /**
     * Ordered plugin filenames (or absolute paths) for multi-plugin builds.
     * Filenames are resolved against data_files_root.
     */
    std::vector<std::string> plugin_load_order;
    ConversionFilter filter;

    using ProgressFn = std::function<void(float /*0-1*/, const std::string& /*stage*/)>;
    ProgressFn on_progress;

    using CancelFn = std::function<bool()>;
    CancelFn should_cancel;

    bool cancelled() const {
        return should_cancel && should_cancel();
    }

    void report(float t, const std::string& stage) const {
        if (on_progress) on_progress(t, stage);
    }
};

/**
 * @brief Result of a single stage or full pipeline run.
 */
struct ConversionReport {
    bool ok = false;
    std::string error;
    std::string header_path;
    size_t records_written = 0;
    size_t meshes_converted = 0;
    size_t animations_converted = 0;
    size_t textures_converted = 0;
    size_t videos_converted = 0;
    size_t audio_copied = 0;
    size_t missing_assets = 0;
    size_t plugins_parsed = 0;  ///< Number of plugins layered into WorldData
    std::vector<std::string> warnings;
    std::vector<std::string> failed_files;
};

} // namespace wraithguard
