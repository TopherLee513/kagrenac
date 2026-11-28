/**
 * @file godowind/esm_record_list_resource.hpp
 * @brief Godot Resource containing the m_records of one plugin record type.
 */
#pragma once

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/string.hpp>

namespace godowind {

/**
 * One .tres file holding all stored m_records of a single type (e.g. CELL.tres).
 */
class EsmRecordListResource : public godot::Resource {
    GDCLASS(EsmRecordListResource, godot::Resource)

public:
    EsmRecordListResource() = default;
    ~EsmRecordListResource() override = default;

    void set_record_type(const godot::String& value) { m_record_type = value; }
    godot::String get_record_type() const { return m_record_type; }
    void set_plugin_name(const godot::String& value) { m_plugin_name = value; }
    godot::String get_plugin_name() const { return m_plugin_name; }
    void set_records(const godot::Array& value) { m_records = value; }
    godot::Array get_records() const { return m_records; }
    int32_t get_count() const { return static_cast<int32_t>(m_records.size()); }

protected:
    static void _bind_methods();

private:
    godot::String m_record_type;
    godot::String m_plugin_name;
    godot::Array m_records;
};

} // namespace godowind
