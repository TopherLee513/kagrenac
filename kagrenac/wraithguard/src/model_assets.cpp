#include <wraithguard/core/model_assets.hpp>

#include <sunder/nif_converter.hpp>

#include <algorithm>
#include <cctype>
#include <set>

namespace wraithguard {

std::string normalize_asset_path(std::string_view path) {
    std::string key(path);
    for (char& c : key) {
        if (c == '\\') c = '/';
        if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    }
    const auto first = key.find_first_not_of('/');
    if (first == std::string::npos) return {};
    key.erase(0, first);
    while (key.starts_with("./")) key.erase(0, 2);
    return key;
}

std::vector<std::string> asset_lookup_keys(std::string_view path) {
    const std::string key = normalize_asset_path(path);
    if (key.empty()) return {};

    std::vector<std::string> keys{key};
    auto add = [&](std::string value) {
        if (std::find(keys.begin(), keys.end(), value) == keys.end())
            keys.push_back(std::move(value));
    };
    const bool rooted = key.starts_with("meshes/") || key.starts_with("textures/")
        || key.starts_with("sound/") || key.starts_with("music/") || key.starts_with("icons/");
    const bool image = key.ends_with(".dds") || key.ends_with(".tga") || key.ends_with(".bmp")
        || key.ends_with(".png") || key.ends_with(".jpg") || key.ends_with(".jpeg");
    const bool audio = key.ends_with(".wav") || key.ends_with(".mp3") || key.ends_with(".ogg");
    if (!rooted) add((image ? "textures/" : audio ? "sound/" : "meshes/") + key);
    const auto slash = key.rfind('/');
    if (image && slash != std::string::npos) add("textures/" + key.substr(slash + 1));

    const auto count = keys.size();
    for (std::size_t i = 0; i < count; ++i) {
        const std::string candidate = keys[i];
        if (candidate.size() < 4) continue;
        const auto stem = candidate.substr(0, candidate.size() - 4);
        if (candidate.ends_with(".tga") || candidate.ends_with(".bmp")) add(stem + ".dds");
        if (candidate.ends_with(".dds") || candidate.ends_with(".bmp")) add(stem + ".tga");
    }
    return keys;
}

static sunder::AssetResolution resolve_asset(const sunder::AssetResolver& resolver,
                                             std::string_view path) {
    for (const auto& key : asset_lookup_keys(path)) {
        auto resolution = resolver.resolve(key);
        if (resolution.found()) return resolution;
    }
    return resolver.resolve(std::string(path));
}

PreparedModel prepare_model(const sunder::AssetResolver& resolver, std::string_view model_path) {
    PreparedModel result;
    if (!normalize_asset_path(model_path).ends_with(".nif")) {
        result.diagnostics.push_back({ContentIssue::UnsupportedFormat, std::string(model_path),
                                      "Scene preparation requires a NIF model"});
        return result;
    }

    result.source = resolve_asset(resolver, model_path);
    if (!result.source.found()) {
        result.diagnostics.push_back({ContentIssue::MissingAsset, std::string(model_path),
                                      "Model is absent from mounted archives and loose files"});
        return result;
    }
    std::vector<std::uint8_t> bytes;
    if (!resolver.read(result.source.asset_path, bytes)) {
        result.diagnostics.push_back({ContentIssue::AssetReadFailed, result.source.asset_path,
                                      "Cannot read " + result.source.source()->path.string()});
        return result;
    }
    sunder::NIFConverter converter;
    result.decoded = converter.parse_scene(bytes, result.scene);
    if (!result.decoded) {
        result.diagnostics.push_back({ContentIssue::DecodeFailed, result.source.asset_path,
                                      converter.last_error()});
        return result;
    }

    std::set<std::string> paths;
    for (const auto& texture : result.scene.textures) {
        if (!texture.path.empty()) paths.insert(normalize_asset_path(texture.path));
    }
    for (const auto& material : result.scene.materials) {
        for (const auto* texture : {&material.base_color_texture, &material.normal_texture,
                                    &material.emissive_texture}) {
            if (!texture->empty()) paths.insert(normalize_asset_path(*texture));
        }
    }
    for (const auto& path : paths) {
        auto texture = resolve_asset(resolver, path);
        if (!texture.found()) {
            result.diagnostics.push_back({ContentIssue::MissingAsset, path,
                                          "Texture dependency of " + result.source.asset_path});
        }
        result.textures.push_back(std::move(texture));
    }
    return result;
}

PreparedAnimation prepare_animation(const sunder::AssetResolver& resolver,
                                    std::string_view animation_path) {
    PreparedAnimation result;
    if (!normalize_asset_path(animation_path).ends_with(".kf")) {
        result.diagnostics.push_back({ContentIssue::UnsupportedFormat, std::string(animation_path),
                                      "Animation preparation requires a KF file"});
        return result;
    }
    result.source = resolve_asset(resolver, animation_path);
    if (!result.source.found()) {
        result.diagnostics.push_back({ContentIssue::MissingAsset, std::string(animation_path),
                                      "Animation is absent from mounted archives and loose files"});
        return result;
    }
    std::vector<std::uint8_t> bytes;
    if (!resolver.read(result.source.asset_path, bytes)) {
        result.diagnostics.push_back({ContentIssue::AssetReadFailed, result.source.asset_path,
                                      "Cannot read " + result.source.source()->path.string()});
        return result;
    }
    sunder::KFConverter converter;
    result.decoded = converter.parse(bytes, result.animation);
    if (!result.decoded) {
        result.diagnostics.push_back({ContentIssue::DecodeFailed, result.source.asset_path,
                                      converter.last_error()});
    }
    return result;
}

std::vector<AnimationBinding> bind_animation(const sunder::scene::Scene& scene,
                                             const PreparedAnimation& animation,
                                             std::vector<ContentDiagnostic>& diagnostics) {
    std::vector<AnimationBinding> bindings;
    if (!animation.decoded) {
        diagnostics.insert(diagnostics.end(), animation.diagnostics.begin(), animation.diagnostics.end());
        return bindings;
    }
    const auto canonical = [](std::string_view value) {
        std::string result(value);
        std::transform(result.begin(), result.end(), result.begin(), [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        });
        return result;
    };
    const auto bind_channels = [&](const std::vector<sunder::KFChannel>& channels,
                                   std::size_t animation_index) {
        for (std::size_t channel_index = 0; channel_index < channels.size(); ++channel_index) {
            const auto& channel = channels[channel_index];
            const std::string wanted = canonical(channel.target_name);
            const auto node = std::find_if(scene.nodes.begin(), scene.nodes.end(), [&](const sunder::scene::Node& candidate) {
                return canonical(candidate.name) == wanted;
            });
            if (node == scene.nodes.end()) {
                diagnostics.push_back({ContentIssue::MissingAnimationTarget, channel.target_name,
                                       "KF animation channel has no matching node in the NIF scene"});
                continue;
            }
            bindings.push_back({animation_index, channel_index,
                                static_cast<std::int32_t>(node - scene.nodes.begin())});
        }
    };
    const auto bind_spline_tracks = [&](const std::vector<sunder::KFSplineTrack>& tracks,
                                        std::size_t animation_index) {
        for (std::size_t track_index = 0; track_index < tracks.size(); ++track_index) {
            const auto& track = tracks[track_index];
            const std::string wanted = canonical(track.target_name);
            const auto node = std::find_if(scene.nodes.begin(), scene.nodes.end(), [&](const sunder::scene::Node& candidate) {
                return canonical(candidate.name) == wanted;
            });
            if (node == scene.nodes.end()) {
                diagnostics.push_back({ContentIssue::MissingAnimationTarget, track.target_name,
                                       "KF B-spline track has no matching node in the NIF scene"});
                continue;
            }
            AnimationBinding binding;
            binding.animation_index = animation_index;
            binding.target_node = static_cast<std::int32_t>(node - scene.nodes.begin());
            binding.spline_track = true;
            binding.spline_track_index = track_index;
            bindings.push_back(binding);
        }
    };
    if (animation.animation.animations.empty()) {
        bind_channels(animation.animation.channels, 0);
        bind_spline_tracks(animation.animation.spline_tracks, 0);
    } else {
        for (std::size_t animation_index = 0;
             animation_index < animation.animation.animations.size(); ++animation_index) {
            bind_channels(animation.animation.animations[animation_index].channels, animation_index);
            bind_spline_tracks(animation.animation.animations[animation_index].spline_tracks,
                               animation_index);
        }
    }
    return bindings;
}

} // namespace wraithguard
