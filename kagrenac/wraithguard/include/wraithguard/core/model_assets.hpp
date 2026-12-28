#pragma once

#include <sunder/asset_resolver.hpp>
#include <sunder/kf_converter.hpp>
#include <sunder/scene.hpp>

#include <string_view>

namespace wraithguard {

enum class ContentIssue {
    MissingRecord, MissingAsset, AssetReadFailed, UnsupportedFormat, DecodeFailed,
    MissingAnimationTarget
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

/** Decoded KF clip with source archive/loose-file provenance. */
struct PreparedAnimation {
    sunder::AssetResolution source;
    sunder::KFInfo animation;
    std::vector<ContentDiagnostic> diagnostics;
    bool decoded = false;
};

/** Channel-to-node link produced when a KF is assembled with a NIF scene. */
struct AnimationBinding {
    std::size_t animation_index = 0;
    std::size_t channel_index = 0;
    std::int32_t target_node = -1;
    bool spline_track = false;
    std::size_t spline_track_index = 0;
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

/** Decode a KF animation through Sunder and retain where its bytes came from. */
PreparedAnimation prepare_animation(const sunder::AssetResolver& resolver,
                                    std::string_view animation_path);

/** Match every clip's KF channel target names to portable scene nodes; unmatched tracks diagnose. */
std::vector<AnimationBinding> bind_animation(const sunder::scene::Scene& scene,
                                             const PreparedAnimation& animation,
                                             std::vector<ContentDiagnostic>& diagnostics);

} // namespace wraithguard
