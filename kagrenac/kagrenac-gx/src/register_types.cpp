// kagrenac/kagrenac-gx/src/register_types.cpp
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/defs.hpp>
#include <godot_cpp/godot.hpp>

#include "godowind/esm_plugin_resource.hpp"
#include "godowind/esm_record_list_resource.hpp"
#include "godowind/export_layout.hpp"
#include "godowind/kagrenac_bridge.hpp"
#include "godowind/runtime.hpp"
#include <wraithguard/asset_builder.hpp>

using namespace godot;

void initialize_godowind_module(ModuleInitializationLevel p_level) {
    if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
        return;
    }
    
    godowind::initialize_kagrenac_bridge();
    
    ClassDB::register_class<godowind::EsmPluginResource>();
    ClassDB::register_class<godowind::EsmRecordListResource>();
    ClassDB::register_class<godowind::ExportLayout>();
    ClassDB::register_class<godowind::GodowindRuntime>();
    ClassDB::register_class<wraithguard::AssetBuilder>();
}

void uninitialize_godowind_module(ModuleInitializationLevel p_level) {
    if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
        return;
    }
}

extern "C" {
GDExtensionBool GDE_EXPORT godowind_init(GDExtensionInterfaceGetProcAddress p_get_proc_address, 
                                          GDExtensionClassLibraryPtr p_library, 
                                          GDExtensionInitialization *r_initialization) {
    godot::GDExtensionBinding::InitObject init_obj(p_get_proc_address, p_library, r_initialization);

    init_obj.register_initializer(initialize_godowind_module);
    init_obj.register_terminator(uninitialize_godowind_module);
    init_obj.set_minimum_library_initialization_level(MODULE_INITIALIZATION_LEVEL_SCENE);

    return init_obj.init();
}
}
