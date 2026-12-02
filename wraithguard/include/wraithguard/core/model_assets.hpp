#pragma once

#include <sunder/asset_resolver.hpp>
#include <sunder/scene.hpp>

#include <string_view>

namespace wraithguard {

enum class ContentIssue {
    MissingRecord, MissingAsset, AssetReadFailed, UnsupportedFormat, DecodeFailed
};

struct ContentDiagnostic {
    ContentIssue issue;
    std::string subject;
    std::string message;
};

struct PreparedModel {
    sunder::AssetResolution source;
    sunder::scene::Scene scene;
    std::vector<sunder::AssetResolution> textures;
    std::vector<ContentDiagnostic> diagnostics;
    bool decoded = false;
};

/** Normalize separators, leading relative markers, and ASCII path case. */
std::string normalize_asset_path(std::string_view path);

/** Return lookup candidates in preference order, including supported texture aliases. */
std::vector<std::string> asset_lookup_keys(std::string_view path);

/**
 * Decode a NIF and resolve its texture dependencies against a mounted Sunder index.
 * The result owns its scene and provenance. The caller must keep the resolver
 * mounted and refrain from rebuilding it for the duration of the call.
 */
PreparedModel prepare_model(const sunder::AssetResolver& resolver, std::string_view model_path);

} // namespace wraithguard
