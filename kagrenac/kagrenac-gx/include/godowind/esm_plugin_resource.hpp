/**
 * @file godowind/esm_plugin_resource.hpp
 * @brief Godot Resource for a plugin header and its typed record resources.
 */
#pragma once

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string.hpp>

#include <keening/esm_reader.hpp>
#include <keening/tes3/world_data.hpp>

namespace godowind {

/**
 * Plugin-level resource (HEDR + master list + links to per-type .tres files).
 * Saved below the selected game data directory using the plugin name.
 */
class EsmPluginResource : public godot::Resource {
    GDCLASS(EsmPluginResource, godot::Resource)

public:
    EsmPluginResource();
    ~EsmPluginResource() override;

    godot::Error load_header(const godot::String& absolute_path);
    /** Load selected record types from the plugin at @p absolute_path. */
    godot::Error load_types(const godot::String& absolute_path, const godot::PackedStringArray& types);
    /** Load the header and all supported records from @p absolute_path. */
    godot::Error load_all(const godot::String& absolute_path);
    /** Save the resource tree under a TES game data directory. */
    godot::Error save_standardized(const godot::String& game_data_dir);
    /** Save the resource tree under a game-id directory. */
    godot::Error save_for_game(const godot::String& game_id);
    /** Return records of the requested four-character record type. */
    godot::Array records_of_type(const godot::String& type) const;
    godot::String get_last_error() const { return m_last_error; }

    // Property getters/setters
    void set_plugin_name(const godot::String& value) { m_plugin_name = value; }
    godot::String get_plugin_name() const { return m_plugin_name; }
    void set_file_path(const godot::String& value) { m_file_path = value; }
    godot::String get_file_path() const { return m_file_path; }
    void set_version(double value) { m_version = value; }
    double get_version() const { return m_version; }
    void set_author(const godot::String& value) { m_author = value; }
    godot::String get_author() const { return m_author; }
    void set_description(const godot::String& value) { m_description = value; }
    godot::String get_description() const { return m_description; }
    void set_num_records(int32_t value) { m_num_records = value; }
    int32_t get_num_records() const { return m_num_records; }
    void set_is_master(bool value) { m_is_master = value; }
    bool get_is_master() const { return m_is_master; }
    void set_masters(const godot::Array& value) { m_masters = value; }
    godot::Array get_masters() const { return m_masters; }
    void set_type_counts(const godot::Dictionary& value) { m_type_counts = value; }
    godot::Dictionary get_type_counts() const { return m_type_counts; }
    void set_record_paths(const godot::Dictionary& value) { m_record_paths = value; }
    godot::Dictionary get_record_paths() const { return m_record_paths; }
    void set_records(const godot::Array& value) { m_records = value; }
    godot::Array get_records() const { return m_records; }

protected:
    static void _bind_methods();

private:
    godot::String m_plugin_name;
    godot::String m_file_path;
    double m_version = 0.0;
    godot::String m_author;
    godot::String m_description;
    int32_t m_num_records = 0;
    bool m_is_master = false;
    godot::Array m_masters;
    godot::Dictionary m_type_counts;
    godot::Dictionary m_record_paths;
    godot::Array m_records;
    godot::String m_last_error;

    void fill_from_reader(keening::ESMReader& reader, const godot::String& absolute_path, bool include_records);
};

} // namespace godowind
