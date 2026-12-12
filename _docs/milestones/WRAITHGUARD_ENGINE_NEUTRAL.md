# WRAITHGUARD ENGINE NEUTRAL

All items are initially unchecked. Mark complete only with implementation and verification evidence.

## Build

- [x] Standalone core without Godot
- [x] Independent Keening and Sunder
- [x] Optional Godot adapter
- [ ] Portable Vivec
- [ ] Install and downstream consumer tests

## Content

- [x] Reuse portable Sunder types
- [x] Keening record and override integration
- [ ] Asset dependency resolution and provenance
- [ ] Coordinate conventions
- [ ] Terrain, lighting, collision and audio descriptions
- [ ] Missing content diagnostics
- [ ] Shared streaming, baking and hybrid interpretation

## Integration

- [ ] Preserve GDExtension APIs
- [ ] Preserve world loading and collision
- [ ] Isolate exporters
- [ ] Naming conventions and Doxygen
- [x] Document modularization boundaries

## Verification log

| Commit | Build/test evidence | Status or blocker |
|---|---|---|
| `00fafac` + local changes | Portable TES3 and TES4 builds and CTest runs recorded in [Platform Support](PLATFORM_SUPPORT.md). | Wraithguard core builds with Godot disabled. |
