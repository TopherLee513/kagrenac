# Kagrenac-GX GDExtension API (Godowind compatibility ABI)

This document describes the current public bridge and its planned narrowing for
`dev-v0.1.5`. The GDExtension should expose Godot-facing APIs and delegate
portable reconstruction to Wraithguard core and Godot resource work to the
Wraithguard-Godot adapter. It should not become the owner of Morrowind world
construction. See [`ARCHITECTURE.md`](ARCHITECTURE.md) and
[`milestones/DEV_V0.1.5.md`](milestones/DEV_V0.1.5.md).

Kagrenac-GX exposes native functionality to Godot 4 via **godot-cpp** and a
single shared library (`godowind`), not via a full engine module.

## Load path

| File | Role |
|------|------|
| `kagrenac/kagrenac-gx/src/register_types.cpp` | Init / ClassDB registration |
| `kagrenac/godowind/addons/godowind/godowind.gdextension.in` | Canonical library map template |
| `kagrenac/godowind/addons/godowind/` | Installable addon sources and native library target |

```ini
[configuration]
entry_symbol = "godowind_init"
compatibility_minimum = "4.3"
```

Godot loads the native library, calls `godowind_init`, which registers
initializer/terminator at `MODULE_INITIALIZATION_LEVEL_SCENE`.

## Registration pattern

```cpp
void initialize_godowind_module(ModuleInitializationLevel p_level) {
    if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) return;

    // Optional native bridge setup
    godowind::initialize_kagrenac_bridge();

    ClassDB::register_class<godowind::EsmPluginResource>();
    ClassDB::register_class<godowind::EsmRecordListResource>();
    ClassDB::register_class<godowind::ExportLayout>();
    ClassDB::register_class<godowind::GodowindRuntime>();
    ClassDB::register_class<wraithguard::AssetBuilder>();
}

extern "C" {
GDExtensionBool GDE_EXPORT godowind_init(
    GDExtensionInterfaceGetProcAddress p_get_proc_address,
    GDExtensionClassLibraryPtr p_library,
    GDExtensionInitialization *r_initialization) {
    godot::GDExtensionBinding::InitObject init_obj(
        p_get_proc_address, p_library, r_initialization);
    init_obj.register_initializer(initialize_godowind_module);
    init_obj.register_terminator(uninitialize_godowind_module);
    init_obj.set_minimum_library_initialization_level(
        MODULE_INITIALIZATION_LEVEL_SCENE);
    return init_obj.init();
}
}
```

## Class requirements (godot-cpp)

1. Inherit a Godot type (`RefCounted`, `Node`, `Resource`, …).
2. Use `GDCLASS(MyClass, Parent)`.
3. Implement `static void _bind_methods()` and bind with `ClassDB::bind_method` /
   `bind_static_method` / properties.
4. Register with `ClassDB::register_class<MyClass>()` (or `GDREGISTER_CLASS`).

## Registered types (current)

| Class | Namespace | Intended role |
|-------|-----------|----------------|
| `EsmPluginResource` | godowind | Plugin document as Resource |
| `EsmRecordListResource` | godowind | Record list resource |
| `ExportLayout` | godowind | Export path helpers |
| `GodowindRuntime` | godowind | Current facade for game loading, asset access, cell/terrain realization, and runtime queries. Its portable reconstruction responsibilities are planned to migrate into Wraithguard services. |
| `AssetBuilder` | wraithguard | Current Godot resource builder for supported NIF/scene data; belongs to the optional Wraithguard-Godot adapter surface. |

Keening and Sunder stay **engine-agnostic**. Wraithguard core combines their
outputs into portable reconstructed content without a Godot dependency. The
optional Wraithguard-Godot adapter converts that content into Godot resources
and scenes. The GDExtension validates and marshals Godot calls, invokes the
adapter, loads/returns resources, manages Godot object lifetimes, and reports
errors. Godowind registers and consumes the bridge for the editor and exported
games.

## Target responsibility

Keep the GDExtension implementation to the minimum needed at the Godot ABI
boundary: argument conversion, stable script-facing APIs, adapter invocation,
Godot resource loading/return, signals or structured errors, and Godot object
lifetime. Plugin semantics, asset precedence, CELL/actor/world reconstruction,
and portable caches belong in Wraithguard core. Godot resource/node construction
and Godot serialization belong in the Wraithguard-Godot adapter. UI, input,
high-level presentation, and Godowind-specific scheduling remain in the Godot
project.

This is the `dev-v0.1.5` target, not a claim that current `GodowindRuntime`
already follows it. Move operations only after portable replacement APIs and
parity checks exist; retain compatibility for script-facing methods during the
migration.

## Editor vs runtime

Same GDExtension binary:

- **Editor plugin** (`addons/godowind/*.gd`) — bake/import UX.
- **Exported game** — stream or load baked resources via the same classes.

## Platform libraries

The canonical addon template maps `linux` / `windows` / `macos` /
`android.arm64` to binaries under `res://addons/godowind/bin/`. CMake generates
the configured descriptor and stages the complete addon. Android builds output
`libgodowind.android.arm64.so` (see `kagrenac/kagrenac-gx/CMakeLists.txt`).

## Build

```bash
cmake --preset godot-desktop   # or godot-android with ANDROID_NDK_ROOT set
cmake --build --preset godot-desktop
# Wraithguard/Vivec install the staged addon and native library into
# <project>/addons/godowind/bin/ for Godot 4.3+
```

Uses `godot-cpp` from the configured dependency directory by default, pinned to `godot-4.3-stable`. Set `GODOT_CPP_TAG` and `KAGRENAC_GODOT_COMPATIBILITY_MINIMUM` together when targeting another minor version; an existing checkout can be supplied with `-DGODOT_CPP_PATH=...`.
