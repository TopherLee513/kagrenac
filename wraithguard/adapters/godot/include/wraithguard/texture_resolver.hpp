/**
 * @file wraithguard/include/wraithguard/texture_resolver.hpp
 * @brief texture resolver.
 */

// wraithguard/include/wraithguard/texture_resolver.hpp
#pragma once

#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/dictionary.hpp>

#include <string>
#include <map>
#include <memory>

namespace wraithguard {

/**
 * TextureResolver - Maps NIF texture paths to converted Godot textures.
 */
class TextureResolver {
public:
    TextureResolver();
    ~TextureResolver();

    void set_texture_root(const godot::String& path);
    void set_default_texture(const godot::String& path);

    godot::String resolve(const std::string& nif_texture_path);
    bool texture_exists(const std::string& nif_texture_path);
    godot::Dictionary get_texture_manifest() const;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace wraithguard