// godowind/src/esm_plugin_resource.cpp
#include "godowind/esm_plugin_resource.hpp"
#include "godowind/esm_record_list_resource.hpp"
#include "godowind/kagrenac_bridge.hpp"

#include <keening/esm_reader.hpp>
#include <keening/tes3/world_data.hpp>

#include <godot_cpp/classes/dir_access.hpp>
#include <godot_cpp/classes/project_settings.hpp>
#include <godot_cpp/classes/resource_saver.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

namespace godowind {

void EsmPluginResource::_bind_methods() {
    using godot::ClassDB;
    using godot::D_METHOD;
    using godot::PropertyInfo;
    using godot::Variant;

    ClassDB::bind_method(D_METHOD("load_header", "absolute_path"), &EsmPluginResource::load_header);
    ClassDB::bind_method(D_METHOD("load_types", "absolute_path", "types"), &EsmPluginResource::load_types);
    ClassDB::bind_method(D_METHOD("load_all", "absolute_path"), &EsmPluginResource::load_all);
    ClassDB::bind_method(D_METHOD("save_standardized", "game_data_dir"), &EsmPluginResource::save_standardized);
    ClassDB::bind_method(D_METHOD("save_for_game", "game_id"), &EsmPluginResource::save_for_game);
    ClassDB::bind_method(D_METHOD("records_of_type", "type"), &EsmPluginResource::records_of_type);

    ClassDB::bind_method(D_METHOD("set_plugin_name", "value"), &EsmPluginResource::set_plugin_name);
    ClassDB::bind_method(D_METHOD("get_plugin_name"), &EsmPluginResource::get_plugin_name);
    ClassDB::bind_method(D_METHOD("set_file_path", "value"), &EsmPluginResource::set_file_path);
    ClassDB::bind_method(D_METHOD("get_file_path"), &EsmPluginResource::get_file_path);
    ClassDB::bind_method(D_METHOD("set_version", "value"), &EsmPluginResource::set_version);
    ClassDB::bind_method(D_METHOD("get_version"), &EsmPluginResource::get_version);
    ClassDB::bind_method(D_METHOD("set_author", "value"), &EsmPluginResource::set_author);
    ClassDB::bind_method(D_METHOD("get_author"), &EsmPluginResource::get_author);
    ClassDB::bind_method(D_METHOD("set_description", "value"), &EsmPluginResource::set_description);
    ClassDB::bind_method(D_METHOD("get_description"), &EsmPluginResource::get_description);
    ClassDB::bind_method(D_METHOD("set_num_records", "value"), &EsmPluginResource::set_num_records);
    ClassDB::bind_method(D_METHOD("get_num_records"), &EsmPluginResource::get_num_records);
    ClassDB::bind_method(D_METHOD("set_is_master", "value"), &EsmPluginResource::set_is_master);
    ClassDB::bind_method(D_METHOD("get_is_master"), &EsmPluginResource::get_is_master);
    ClassDB::bind_method(D_METHOD("set_masters", "value"), &EsmPluginResource::set_masters);
    ClassDB::bind_method(D_METHOD("get_masters"), &EsmPluginResource::get_masters);
    ClassDB::bind_method(D_METHOD("set_type_counts", "value"), &EsmPluginResource::set_type_counts);
    ClassDB::bind_method(D_METHOD("get_type_counts"), &EsmPluginResource::get_type_counts);
    ClassDB::bind_method(D_METHOD("set_record_paths", "value"), &EsmPluginResource::set_record_paths);
    ClassDB::bind_method(D_METHOD("get_record_paths"), &EsmPluginResource::get_record_paths);
    ClassDB::bind_method(D_METHOD("set_records", "value"), &EsmPluginResource::set_records);
    ClassDB::bind_method(D_METHOD("get_records"), &EsmPluginResource::get_records);
    ClassDB::bind_method(D_METHOD("get_last_error"), &EsmPluginResource::get_last_error);

    ADD_PROPERTY(PropertyInfo(Variant::STRING, "plugin_name"), "set_plugin_name", "get_plugin_name");
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "file_path"), "set_file_path", "get_file_path");
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "version"), "set_version", "get_version");
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "author"), "set_author", "get_author");
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "description"), "set_description", "get_description");
    ADD_PROPERTY(PropertyInfo(Variant::INT, "num_records"), "set_num_records", "get_num_records");
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "is_master"), "set_is_master", "get_is_master");
    ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "masters"), "set_masters", "get_masters");
    ADD_PROPERTY(PropertyInfo(Variant::DICTIONARY, "type_counts"), "set_type_counts", "get_type_counts");
    ADD_PROPERTY(PropertyInfo(Variant::DICTIONARY, "record_paths"), "set_record_paths", "get_record_paths");
    ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "records"), "set_records", "get_records");
}

EsmPluginResource::EsmPluginResource() = default;
EsmPluginResource::~EsmPluginResource() = default;

void EsmPluginResource::fill_from_reader(keening::ESMReader& reader, const godot::String& absolute_path, bool include_records) {
    m_plugin_name = godot::String(reader.get_plugin_name().c_str());
    m_file_path = absolute_path;
    m_version = reader.get_hedr().m_version;
    m_author = godot::String(reader.get_hedr().m_author.c_str());
    m_description = godot::String(reader.get_hedr().m_description.c_str());
    m_num_records = static_cast<int32_t>(reader.get_hedr().m_num_records);
    m_is_master = reader.m_is_master();
    m_masters = masters_to_array(reader.get_hedr());
    m_type_counts = type_counts_to_dict(reader.get_type_counts());
    if (include_records)
        m_records = records_to_array(reader.get_records());
    else
        m_records = godot::Array();
    m_last_error = "";
}

godot::Error EsmPluginResource::load_header(const godot::String& absolute_path) {
    keening::ESMReader reader;
    const std::string path(absolute_path.utf8().get_data());
    if (!reader.load_header_only(path)) {
        m_last_error = godot::String(reader.m_last_error().c_str());
        godot::UtilityFunctions::printerr("EsmPluginResource: ", m_last_error);
        return godot::ERR_FILE_CANT_OPEN;
    }
    fill_from_reader(reader, absolute_path, false);
    return godot::OK;
}

godot::Error EsmPluginResource::load_types(const godot::String& absolute_path, const godot::PackedStringArray& types) {
    keening::ESMReader reader;
    const std::string path(absolute_path.utf8().get_data());
    auto type_set = packed_types_to_set(types);
    if (!reader.load_types(path, type_set)) {
        m_last_error = godot::String(reader.m_last_error().c_str());
        godot::UtilityFunctions::printerr("EsmPluginResource: ", m_last_error);
        return godot::ERR_FILE_CANT_OPEN;
    }
    fill_from_reader(reader, absolute_path, true);
    return godot::OK;
}

godot::Error EsmPluginResource::load_all(const godot::String& absolute_path) {
    keening::ESMReader reader;
    const std::string path(absolute_path.utf8().get_data());
    if (!reader.load(path)) {
        m_last_error = godot::String(reader.m_last_error().c_str());
        godot::UtilityFunctions::printerr("EsmPluginResource: ", m_last_error);
        return godot::ERR_FILE_CANT_OPEN;
    }
    fill_from_reader(reader, absolute_path, true);
    return godot::OK;
}

godot::Array EsmPluginResource::records_of_type(const godot::String& type) const {
    godot::Array out;
    for (int i = 0; i < m_records.size(); ++i) {
        godot::Dictionary d = m_records[i];
        if (d.has("type") && godot::String(d["type"]) == type)
            out.push_back(d);
    }
    return out;
}

godot::Error EsmPluginResource::save_standardized(const godot::String& game_data_dir) {
    if (m_plugin_name.is_empty()) {
        m_last_error = "plugin_name is empty; load a plugin first";
        return godot::ERR_INVALID_DATA;
    }

    {
        const godot::Error derr = godot::DirAccess::make_dir_recursive_absolute(game_data_dir.path_join(m_plugin_name));
        if (derr != godot::OK) {
            godot::UtilityFunctions::print("make_dir_recursive: ", derr, " (ok if directory already exists)");
        }
    }

    godot::Dictionary by_type;
    for (int i = 0; i < m_records.size(); ++i) {
        godot::Dictionary d = m_records[i];
        godot::String t = d.get("type", "");
        if (t.is_empty()) continue;
        if (!by_type.has(t))
            by_type[t] = godot::Array();
        godot::Array arr = by_type[t];
        arr.push_back(d);
        by_type[t] = arr;
    }

    godot::Dictionary paths;
    const godot::Array types = by_type.keys();
    for (int i = 0; i < types.size(); ++i) {
        const godot::String t = types[i];
        const godot::String out_path = game_data_dir.path_join(m_plugin_name).path_join(t + godot::String(".tres"));

        godot::Ref<EsmRecordListResource> list;
        list.instantiate();
        list->set_record_type(t);
        list->set_plugin_name(m_plugin_name);
        list->set_records(by_type[t]);

        const godot::Error se = godot::ResourceSaver::get_singleton()->save(list, out_path);
        if (se != godot::OK) {
            m_last_error = "Failed saving " + out_path + " err=" + godot::String::num_int64(se);
            godot::UtilityFunctions::printerr(m_last_error);
            return se;
        }
        paths[t] = out_path;
        godot::UtilityFunctions::print("Wrote ", out_path, " (", list->get_count(), " m_records)");
    }

    m_record_paths = paths;
    m_records = godot::Array();

    const godot::String header_path = game_data_dir.path_join(m_plugin_name + godot::String(".tres"));
    godot::Ref<EsmPluginResource> self(this);
    const godot::Error he = godot::ResourceSaver::get_singleton()->save(self, header_path);
    if (he != godot::OK) {
        m_last_error = "Failed saving header " + header_path;
        return he;
    }
    godot::UtilityFunctions::print("Wrote header ", header_path);
    m_last_error = "";
    return godot::OK;
}

godot::Error EsmPluginResource::save_for_game(const godot::String& game_id) {
    if (game_id.is_empty()) {
        m_last_error = "game_id is empty (use \"tes3\", \"tes4\", \"fo3\", ...)";
        return godot::ERR_INVALID_PARAMETER;
    }
    const godot::String res_data = godot::String("res://").path_join(game_id).path_join("data");
    auto* ps = godot::ProjectSettings::get_singleton();
    if (!ps) {
        m_last_error = "ProjectSettings unavailable";
        return godot::ERR_UNAVAILABLE;
    }
    const godot::String abs_data = ps->globalize_path(res_data);
    godot::DirAccess::make_dir_recursive_absolute(abs_data);
    godot::UtilityFunctions::print("Saving under ", res_data, " → ", abs_data);
    return save_standardized(abs_data);
}

} // namespace godowind
