// kagrenac/kagrenac-gx/src/esm_record_list_resource.cpp
#include "godowind/esm_record_list_resource.hpp"
#include <godot_cpp/core/class_db.hpp>

namespace godowind {

void EsmRecordListResource::_bind_methods() {
    using godot::ClassDB;
    using godot::D_METHOD;
    using godot::PropertyInfo;
    using godot::Variant;

    ClassDB::bind_method(D_METHOD("set_record_type", "type"), &EsmRecordListResource::set_record_type);
    ClassDB::bind_method(D_METHOD("get_record_type"), &EsmRecordListResource::get_record_type);
    ClassDB::bind_method(D_METHOD("set_plugin_name", "name"), &EsmRecordListResource::set_plugin_name);
    ClassDB::bind_method(D_METHOD("get_plugin_name"), &EsmRecordListResource::get_plugin_name);
    ClassDB::bind_method(D_METHOD("set_records", "records"), &EsmRecordListResource::set_records);
    ClassDB::bind_method(D_METHOD("get_records"), &EsmRecordListResource::get_records);
    ClassDB::bind_method(D_METHOD("get_count"), &EsmRecordListResource::get_count);

    ADD_PROPERTY(PropertyInfo(Variant::STRING, "record_type"), "set_record_type", "get_record_type");
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "plugin_name"), "set_plugin_name", "get_plugin_name");
    ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "records"), "set_records", "get_records");
}

} // namespace godowind
