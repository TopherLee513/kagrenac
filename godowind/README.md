# Godowind

Godowind is the Godot project, editor tooling, and runtime shell. The native
GDExtension bridges Godot to Keening, Sunder, and Wraithguard; game-record
interpretation and asset decoding remain in those libraries. The optional
Wraithguard Godot adapter owns portable-to-Godot conversion and baking.

## Build and export

CMake configure presets use `_build/<platform>/<preset>`, libraries install to
`_prefix/<platform>`, and exported projects go under `_app/<export-platform>`.

```sh
cmake --preset godot-desktop
cmake --build --preset godot-desktop --parallel 4
cmake --build --preset godot-export-linux --parallel 2
```

`godot-termux` configures and stages the Android arm64 extension from a
Termux shell. It uses Godot 4.3 `godot-cpp` and stages the editor project in
`_godot` for opening with the Android Godot Editor. Run:

```sh
cmake --preset godot-termux
cmake --build --preset godot-termux --parallel 2
```

Use `godot-android` with `ANDROID_NDK_ROOT` for the arm64 extension and
`godot-export-android` for the APK. Use `godot-web`/`godot-export-web` with an
activated Emscripten SDK. See [`_docs/BUILD.md`](../_docs/BUILD.md) for required
dependencies and packaging details.

## Boundaries and current scope

- Streaming loads original game data through Keening, Sunder, and Wraithguard.
- Baking and hybrid project generation use Wraithguard's shared content
  pipeline; Godot resource creation is target-specific.
- TES3 is the active runtime target. Oblivion selection exists, but TES4 world
  streaming is not implemented. Fallout 3 and New Vegas are not supported games.
- The runtime has CELL/terrain loading, placed-object realization, collision,
  lights, sound references, doors, debug markers, and basic environment effects.
  Device visuals and audible output still require target testing.
- NPC presentation, full weather/environment fidelity, save restoration, BIK
  playback on Android, asynchronous scene realization, and LOD remain incomplete.

Detailed acceptance criteria live in the [project roadmap](../_docs/milestones/ROADMAP.md),
[Morrowind checklist](../_docs/milestones/MORROWIND.md),
[EditorPlugin checklist](../_docs/milestones/GODOWIND_EDITOR.md), and
[NPC rendering checklist](../_docs/milestones/TES3_NPC_RENDERING_ANIMATION.md).
