# Kagrenac

![Godowind running in the Godot editor](_docs/Screenshot_0.png)

Kagrenac is a C++20 toolkit for reading Bethesda plugin data, resolving game
assets, preparing portable content, and consuming it through target adapters.
Morrowind/TES3 is the primary supported game. Godowind is the Godot runtime and
editor shell.

## Components

| Component | Responsibility |
|---|---|
| [Keening](keening/README.md) | ESM/ESP records, plugin metadata, load order, overrides, save inspection, and serialization |
| [Sunder](sunder/README.md) | BSA/loose assets, NIF/KF and media decoding/conversion, provenance |
| [Wraithguard](wraithguard/README.md) | Engine-neutral game-content interpretation and optional Godot resource adapter |
| [Godowind](godowind/README.md) | Godot GDExtension, editor integration, and Morrowind runtime |
| [Vivec](vivec/README.md) | CLI/TUI and optional desktop GUI orchestration |

See the [architecture](_docs/ARCHITECTURE.md), [documentation index](_docs/README.md),
and [active milestones](_docs/milestones/ROADMAP.md) for boundaries and next
steps. The milestone files distinguish code present from features actually
verified.

## Content modes

- **Stream:** read the selected game install through Keening and Sunder at
  runtime.
- **Bake:** use Wraithguard's portable interpretation and target adapter to
  generate project resources.
- **Hybrid:** prefer baked content and resolve missing content from the install.

Supported extent varies by game and asset format. These modes do not imply
complete Morrowind format coverage or TES4/Fallout runtime support.

## Build and export

Configure/build presets place outputs under `_build/<platform>/<preset>` and
install libraries under `_prefix/<platform>`. Godot packages go under
`_app/godot-desktop`, `_app/godot-android`, or `_app/godot-web`.

```sh
./scripts/build.sh --preset godot-desktop
ctest --preset godot-desktop
cmake --build --preset godot-export-linux
```

Android requires `ANDROID_NDK_ROOT`, the Android SDK/export templates, and the
bundled FFmpeg tree documented in [_docs/BUILD.md](_docs/BUILD.md). Web requires
an activated EMSDK and matching Godot Web templates. Use `cmake --list-presets`
to see available platform configurations. A target being defined is not proof
that its toolchain, package, or hardware runtime has passed.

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
