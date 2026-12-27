/**
 * @file godowind/export_layout.hpp
 * @brief Computes standard Godot resource paths for m_game and plugin exports.
 */
#pragma once

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/variant/string.hpp>

namespace godowind {

/** @brief Computes stable project-relative and filesystem export locations. */
class ExportLayout : public godot::Resource {
    GDCLASS(ExportLayout, godot::Resource)

public:
    ExportLayout() = default;
    ~ExportLayout() override = default;

    void set_game(const godot::String& value) { m_game = value; }
    godot::String get_game() const { return m_game; }
    void set_project_root(const godot::String& value) { m_project_root = value; }
    godot::String get_project_root() const { return m_project_root; }

    /** Return the game-specific root under the configured project. */
    godot::String game_root() const;
    /** Return the game Data Files resource directory. */
    godot::String data_root() const;
    /** Return the game assets resource directory. */
    godot::String assets_root() const;
    /** Return filesystem path for a plugin's root resource. */
    godot::String plugin_tres(const godot::String& plugin_name) const;
    godot::String plugin_dir(const godot::String& plugin_name) const;
    godot::String record_type_tres(const godot::String& plugin_name, const godot::String& type) const;
    godot::String bsa_assets_dir(const godot::String& bsa_name) const;
    godot::String res_plugin_tres(const godot::String& plugin_name) const;
    godot::String res_record_type_tres(const godot::String& plugin_name, const godot::String& type) const;
    godot::String res_bsa_prefix(const godot::String& bsa_name) const;

protected:
    static void _bind_methods();

private:
    godot::String m_game;
    godot::String m_project_root;
};

} // namespace godowind
