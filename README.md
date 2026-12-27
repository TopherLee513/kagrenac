# Kagrenac

![Godowind running in the Godot editor](_docs/Screenshot_0.png)

Kagrenac is a C++20 toolkit for reading Bethesda plugin data, resolving game
assets, preparing portable content, and consuming it through target adapters.
Morrowind/TES3 is the primary supported game. Godowind is the Godot runtime and
editor shell.

## Components

| Component | Responsibility |
|---|---|
| [Keening](kagrenac/keening/README.md) | ESM/ESP records, plugin metadata, load order, overrides, save inspection, and serialization |
| [Sunder](kagrenac/sunder/README.md) | BSA/loose assets, NIF/KF and media decoding/conversion, provenance |
| [Wraithguard](kagrenac/wraithguard/README.md) | Portable game/world reconstruction from Keening and Sunder, plus an optional Godot realization adapter |
| [Godowind](godowind/README.md) | Godot project/runtime and UI, backed by a planned minimal GDExtension bridge |
| [Workshop](kagrenac/workshop/README.md) | CLI/TUI and optional desktop GUI orchestration |

Start with the [documentation index](_docs/README.md). The planned
`dev-v0.1.5` architecture makes Wraithguard the reusable reconstruction layer,
the Wraithguard-Godot adapter the Godot realization boundary, and the
GDExtension a minimal bridge. This is a plan, not a completed refactor. See
the [architecture](_docs/ARCHITECTURE.md) and [v0.1.5 plan](_docs/milestones/DEV_V0.1.5.md).
`dev-v0.1.5-alpha4` is the branch to build and test. The following beta branch
moves these C++ modules under `kagrenac/` and splits Keening and Sunder into
subprojects that still produce the same static libraries. Current namespaces
are in the [namespace map](_docs/NAMESPACE_MAP.md).

The index also links to the [build guide](_docs/BUILD.md),
[release plan](_docs/RELEASING.md), current [roadmap](_docs/milestones/ROADMAP.md),
and component checklists. Milestones distinguish code present from behavior
verified on a real game install or device.

## Content modes

- **Stream:** read the selected game install through Keening and Sunder at
  runtime.
- **Bake:** use Wraithguard's portable interpretation and target adapter to
  generate project resources.
- **Hybrid:** prefer baked content and resolve missing content from the install.

Supported extent varies by game and asset format. These modes do not imply
complete Morrowind format coverage or TES4/Fallout runtime support.

## Build and export

Configure/build presets place CMake scratch under `_build/<platform>/<preset>`
and install Keening, Sunder, Wraithguard, godot-cpp, and FFmpeg under
`_build/<platform>/` (`lib/`, `include/`, `bin/`). Godot packages go under
`_app/godot-desktop`, `_app/godot-android`, or `_app/godot-web`.

```sh
cmake --preset godowind-export-linux
cmake --build --preset godowind-export-linux --parallel 2
```

Android requires `ANDROID_NDK_ROOT`, the Android SDK/export templates, and the
bundled FFmpeg tree documented in [_docs/BUILD.md](_docs/BUILD.md). Web requires
an activated EMSDK and matching Godot Web templates. Use `cmake --list-presets`
to see available platform configurations. A target being defined is not proof
that its toolchain, package, or hardware runtime has passed. See
[_docs/RELEASING.md](_docs/RELEASING.md) for the candidate → `dev` Debug →
`main` Release promotion gates.

## Development policy

Feature work stays on temporary branches until the relevant build and tests
pass. `dev` is for debug integration; `main` is reserved for accepted release
builds. Never push feature work directly to `main`. See the [branch gate](_docs/milestones/FEATURE_BRANCH_GATE.md)
and [changelog](CHANGELOG.md).

No Bethesda game data is included. Review third-party licenses and provenance
before distributing builds; see [_docs/PROVENANCE.md](_docs/PROVENANCE.md).

## Screenshots

![Godowind world view](_docs/Screenshot_1.png)
![Godowind launcher view](_docs/Screenshot_2.png)
