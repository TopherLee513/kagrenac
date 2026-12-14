# Plugin and asset loading review

## Reusable review prompt

For the full requirements covering ownership, optimizations, licensing, branches, and proof standards, use the [full pipeline audit prompt](CODEX_FULL_PIPELINE_AUDIT_PROMPT.md). The shorter prompt below remains useful for a focused cell/door trace.

> Trace one exterior CELL and one interior door transition from launcher selection through plugin/master ordering, Keening records, Sunder archive and loose-file reads, Wraithguard resolution, and Godowind rendering and physics. Follow the actual CLI, editor and exported-game entry points. Record the owning file and function at each boundary. Identify duplicate reads, path normalization, decompression, copies, caches, and blocking work on the render thread. Check missing masters, mixed-case paths, conflicting overrides, deleted references, numbered IDs, missing assets, and switching installs. For LAND/LTEX, meshes, collisions, animations, lights, markers, and sounds, distinguish missing source data from a conversion error or deliberately hidden object.
>
> Measure cold and warm cell loads on the same fixture. Report bytes read, elapsed time, peak memory and cache invalidation behavior when measurements are available. Fix demonstrated regressions at the owning layer and verify downstream behavior through normal entry points. Use synthetic fixtures in Git and privately installed game files for local checks. Verify library-desktop and library-wasm first, then exercise Godot desktop, Android and Web packaging. Identify device-only checks explicitly. Use OpenMW, NifSkope and NifTools only to check format behavior. Write independent implementations and record the provenance of dependencies. Return findings sorted by severity with reproductions, changes, test results and remaining gaps.

## Ownership and planned consumers

| Owner | Input | Output and callers |
|---|---|---|
| Keening | ESM/ESP byte streams and record/subrecord layouts | Typed plugin data and overrides for Wraithguard and Vivec |
| Sunder | Loose files and BSA entries | Asset bytes, decoded meshes, textures, audio and conversion results |
| Wraithguard core | Keening world records and Sunder asset resolution | Cell content, model lookup, and reusable content operations for frontends |
| Wraithguard-Godot adapter | Portable reconstructed content | Godot resources/scenes, resource realization and Godot project baking |
| Godowind GDExtension | Godot-facing API calls | Planned: validate/marshal requests, invoke adapter, load/return resources, and report diagnostics |
| Godowind project | User actions and prepared content | UI, input, presentation, and high-level runtime orchestration |
| Vivec | User commands | Inspection and batch conversion using the relevant libraries |

Keep player movement in the existing player controller. The loading screen now owns its layout, image rotation and hints. Scene transitions and streaming still share runtime state in the main controller. Moving archive reads to a worker requires defining ownership of the archive handle, handling cancellation when cells change, and dispatching scene creation back to the Godot main thread.

The table describes the target ownership for `dev-v0.1.5`; current native
runtime code still performs some plugin/asset/world reconstruction. Migrate
that work operation-by-operation into Wraithguard and its Godot adapter, with
parity checks before removing the current path. The extension should not become
the durable owner of reusable world construction.

The current exterior worker prefetches model and actor-body-part assets for the target region and destination-door neighborhoods. It now skips NIF meshes already decoded into the runtime mesh cache and includes uncached LAND texture bytes so the terrain loader can consume prefetched data instead of reopening archives. This removes repeat reads for neighboring regions. The current call path still awaits prefetch and then constructs terrain meshes, Godot resources, physics and scene nodes synchronously on the main thread; it does not yet guarantee seamless walking. Measure asset bytes, cache-hit ratio, peak memory and frame-time hitches on the same interior/exterior route before deciding whether to add batched scene realization or a bounded persistent neighborhood cache.

## Kagrenac-GUI roadmap

1. Build a desktop reference browser against Wraithguard core. Browse entries, read a mesh and its textures in memory, and preview the result before extraction. Use the same portable fixtures with the desktop and Wasm libraries.
2. Add selected extraction and glTF/PNG export. Preserve relative archive or loose-file paths under the chosen destination’s `tes3/data_files/` directory. Reject absolute paths and traversal outside the destination. Keep Godot resource baking an optional adapter.
3. Add record inspection and conflict reports before merge or cleaning operations. Preview changes against a copy of the plugin, and test load-order equivalence before writing output.
4. Add game-specific format readers for Oblivion and Fallout 3/New Vegas as fixtures become available. Share archive browsing and presentation across games. Keep game-specific semantics in Keening and Sunder.
5. Evaluate SDL2, Raylib and ImGui with a small desktop viewer before selecting a console backend. Prototype Android input and storage access separately. Check each SDK’s C++20 support, portlibs, zlib and renderer. Evaluate SDL_image, SDL_mixer, and FFmpeg against the formats actually required. Console presets currently produce library archives and have no windowing dependency.
