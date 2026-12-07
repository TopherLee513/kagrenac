# Kagrenac Documentation

This directory contains repository-level documentation for supported builds,
module boundaries, data formats, and the TES3 Godot adapter.

## Architecture and builds

- [ARCHITECTURE_AUDIT.md](ARCHITECTURE_AUDIT.md) - end-to-end responsibility audit and prioritized implementation plan.
- [CODEX_FULL_PIPELINE_AUDIT_PROMPT.md](CODEX_FULL_PIPELINE_AUDIT_PROMPT.md) - reusable full-pass prompt.
- [architecture/kagrenac-pipeline.svg](architecture/kagrenac-pipeline.svg) - current and planned data-flow image.

- [ARCHITECTURE.md](ARCHITECTURE.md) - component boundaries and dependency flow.
- [WRAITHGUARD_TYPES.md](milestones/WRAITHGUARD_TYPES.md) - portable value types and adapter conversion boundaries.
- [OBJECT_LOADING_REGRESSION_AUDIT.md](milestones/OBJECT_LOADING_REGRESSION_AUDIT.md) - history-based collision and exterior-cell loading findings.
- [BUILD.md](BUILD.md) - supported presets and developer setup.
- [PROJECT_GOALS.md](PROJECT_GOALS.md) - current project scope and target direction.

## TES3 data and assets

- [ASSET_PIPELINE.md](ASSET_PIPELINE.md) - asset resolution, scanning, and export behavior.
- [EXPORT_LAYOUT.md](EXPORT_LAYOUT.md) - generated file and directory layout.
- [FORMAT_NAMING.md](FORMAT_NAMING.md) - Kagrenac file extensions.
- [KEENING_READER_WRITER.md](KEENING_READER_WRITER.md) - plugin reader and writer behavior.
- [GOTY_BUILD_PIPELINE.md](GOTY_BUILD_PIPELINE.md) - GOTY plugin and asset layering.
- [NIF_PIPELINE.md](NIF_PIPELINE.md) - engine-neutral NIF and KF conversion.

## Vivec and Godot

- [PLUGIN_COMMANDS.md](PLUGIN_COMMANDS.md) - plugin loading and export commands.
- [TUI.md](TUI.md) - terminal interface structure.
- [GODOWIND_STREAMING.md](GODOWIND_STREAMING.md) - runtime stream and baked modes.
- [GDEXTENSION_API.md](GDEXTENSION_API.md) - GDExtension classes and build integration.
- [DOXYGEN.md](DOXYGEN.md) - generated API reference setup.
