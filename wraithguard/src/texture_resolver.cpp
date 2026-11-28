/**
 * @file wraithguard/src/texture_resolver.cpp
 * @brief texture resolver.
 */

// wraithguard/src/texture_resolver.cpp
#include "wraithguard/texture_resolver.hpp"

#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include <algorithm>
#include <cctype>

namespace wraithguard {

struct TextureResolver::Impl {
    godot::String texture_root;
    godot::String default_texture = "res://textures/default.png";
    std::map<std::string, godot::String> cache;
    bool godot_initialized = false;
    
    Impl() {
        // Check if Godot is initialized
        godot_initialized = godot::ResourceLoader::get_singleton() != nullptr;
    }
    
    godot::String normalize_path(const std::string& path) {
        std::string result = path;
        std::replace(result.begin(), result.end(), '\\', '/');
        std::transform(result.begin(), result.end(), result.begin(),
                       [](unsigned char c) { return std::tolower(c); });
        if (result.compare(0, 9, "textures/") == 0) {
            result.erase(0, 9);
        }
        while (!result.empty() && result[0] == '/') {
            result.erase(0, 1);
        }
        return godot::String(result.c_str());
    }
    
    godot::String build_path(const godot::String& normalized) {
        if (!godot_initialized) {
            return default_texture;
        }
        
        godot::String ext = ".png";
        godot::String candidate = texture_root.path_join(normalized + ext);
        
        auto* loader = godot::ResourceLoader::get_singleton();
        if (loader && loader->exists(candidate)) {
            return candidate;
        }
        return default_texture;
    }
};

TextureResolver::TextureResolver() : m_impl(std::make_unique<Impl>()) {}
TextureResolver::~TextureResolver() = default;

void TextureResolver::set_texture_root(const godot::String& path) {
    m_impl->texture_root = path;
}

void TextureResolver::set_default_texture(const godot::String& path) {
    m_impl->default_texture = path;
}

godot::String TextureResolver::resolve(const std::string& nif_texture_path) {
    auto it = m_impl->cache.find(nif_texture_path);
    if (it != m_impl->cache.end()) {
        return it->second;
    }
    
    godot::String normalized = m_impl->normalize_path(nif_texture_path);
    godot::String resolved = m_impl->build_path(normalized);
    
    auto* loader = godot::ResourceLoader::get_singleton();
    if (loader && !loader->exists(resolved)) {
        godot::UtilityFunctions::push_warning("Texture not found: ", nif_texture_path.c_str());
        resolved = m_impl->default_texture;
    }
    
    m_impl->cache[nif_texture_path] = resolved;
    return resolved;
}

bool TextureResolver::texture_exists(const std::string& nif_texture_path) {
    if (!m_impl->godot_initialized) {
        return false;
    }
    
    godot::String normalized = m_impl->normalize_path(nif_texture_path);
    godot::String resolved = m_impl->build_path(normalized);
    
    auto* loader = godot::ResourceLoader::get_singleton();
    return loader && loader->exists(resolved);
}

godot::Dictionary TextureResolver::get_texture_manifest() const {
    godot::Dictionary manifest;
    for (const auto& [nif_path, godot_path] : m_impl->cache) {
        manifest[godot::String(nif_path.c_str())] = godot_path;
    }
    return manifest;
}

} // namespace wraithguard