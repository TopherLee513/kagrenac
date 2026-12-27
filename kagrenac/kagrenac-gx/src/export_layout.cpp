// kagrenac/kagrenac-gx/src/export_layout.cpp
#include "godowind/export_layout.hpp"
#include <godot_cpp/core/class_db.hpp>

namespace godowind {

void ExportLayout::_bind_methods() {
    using godot::ClassDB;
    using godot::D_METHOD;
    using godot::PropertyInfo;
    using godot::Variant;

    ClassDB::bind_method(D_METHOD("set_game", "value"), &ExportLayout::set_game);
    ClassDB::bind_method(D_METHOD("get_game"), &ExportLayout::get_game);
    ClassDB::bind_method(D_METHOD("set_project_root", "value"), &ExportLayout::set_project_root);
    ClassDB::bind_method(D_METHOD("get_project_root"), &ExportLayout::get_project_root);
    
    ClassDB::bind_method(D_METHOD("game_root"), &ExportLayout::game_root);
    ClassDB::bind_method(D_METHOD("data_root"), &ExportLayout::data_root);
    ClassDB::bind_method(D_METHOD("assets_root"), &ExportLayout::assets_root);
    ClassDB::bind_method(D_METHOD("plugin_tres", "plugin_name"), &ExportLayout::plugin_tres);
    ClassDB::bind_method(D_METHOD("plugin_dir", "plugin_name"), &ExportLayout::plugin_dir);
    ClassDB::bind_method(D_METHOD("record_type_tres", "plugin_name", "type"), &ExportLayout::record_type_tres);
    ClassDB::bind_method(D_METHOD("bsa_assets_dir", "bsa_name"), &ExportLayout::bsa_assets_dir);
    ClassDB::bind_method(D_METHOD("res_plugin_tres", "plugin_name"), &ExportLayout::res_plugin_tres);
    ClassDB::bind_method(D_METHOD("res_record_type_tres", "plugin_name", "type"), &ExportLayout::res_record_type_tres);
    ClassDB::bind_method(D_METHOD("res_bsa_prefix", "bsa_name"), &ExportLayout::res_bsa_prefix);

    ADD_PROPERTY(PropertyInfo(Variant::STRING, "game"), "set_game", "get_game");
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "project_root"), "set_project_root", "get_project_root");
}

godot::String ExportLayout::game_root() const {
    return m_project_root.path_join(m_game);
}

godot::String ExportLayout::data_root() const {
    return game_root().path_join("data");
}

godot::String ExportLayout::assets_root() const {
    return game_root().path_join("assets");
}

godot::String ExportLayout::plugin_tres(const godot::String& plugin_name) const {
    return data_root().path_join(plugin_name + godot::String(".tres"));
}

godot::String ExportLayout::plugin_dir(const godot::String& plugin_name) const {
    return data_root().path_join(plugin_name);
}

godot::String ExportLayout::record_type_tres(const godot::String& plugin_name, const godot::String& type) const {
    return plugin_dir(plugin_name).path_join(type + godot::String(".tres"));
}

godot::String ExportLayout::bsa_assets_dir(const godot::String& bsa_name) const {
    godot::String name = bsa_name;
    if (name.to_lower().ends_with(".bsa"))
        name = name.substr(0, name.length() - 4);
    return assets_root().path_join(name);
}

godot::String ExportLayout::res_plugin_tres(const godot::String& plugin_name) const {
    return godot::String("res://").path_join(m_game).path_join("data").path_join(plugin_name + godot::String(".tres"));
}

godot::String ExportLayout::res_record_type_tres(const godot::String& plugin_name, const godot::String& type) const {
    return godot::String("res://")
        .path_join(m_game)
        .path_join("data")
        .path_join(plugin_name)
        .path_join(type + godot::String(".tres"));
}

godot::String ExportLayout::res_bsa_prefix(const godot::String& bsa_name) const {
    godot::String name = bsa_name;
    if (name.to_lower().ends_with(".bsa"))
        name = name.substr(0, name.length() - 4);
    return godot::String("res://").path_join(m_game).path_join("assets").path_join(name);
}

} // namespace godowind
