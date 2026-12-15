# Sunder feature-complete checklist

Sunder owns archive and loose-file access, source provenance, binary asset decoding, and non-engine conversion. It does not interpret ESM/ESP records, choose gameplay meaning, or create Godot resources. Checkboxes describe implemented/tested capability, not universal compatibility.

For the planned `dev-v0.1.5` handoff, provide decoded/provenanced asset values
to Wraithguard; keep reusable world reconstruction out of Godowind's extension
and keep Godot resource creation in the optional adapter. See
[architecture](../ARCHITECTURE.md).

During the v0.1.5 repository reorganization, split format handling into focused,
independently buildable Sunder libraries (initially mesh/NIF/KF, images,
archives/BSA, and video). Each handler detects its own container/format and
version from the input header; Keening does not supply the expected game or
format. Keep Sunder's portable values and public API independent of Godot.
Focused targets should let developers build and validate one handler without
rebuilding unrelated handlers, subject to normal toolchain and ABI rebuilds.

## Current verified baseline

- [x] Read/index supported BSA variants, stream and extract entries, and report archive errors.
- [x] Resolve asset paths across loose files and archives while retaining source provenance.
- [x] Read supported TES3 and selected later Gamebryo NIF data through bounded reader/document/scene layers.
- [x] Decode conditional Bethesda stream-header fields and expose the secondary stream version in synthetic Oblivion `20.0.0.5` and FO3/FNV `20.2.0.7` NIF headers (`sunder_nif_schema`). This verifies header layout only, not full scene decoding.
- [x] Decode TES4 BSA v103/v104 header and table integers explicitly as little-endian values; cover synthetic Oblivion and FO3 archives in `sunder_bsa_audio`. Host big-endian execution remains unverified.
- [x] Convert supported NIF scene geometry to glTF using TinyGLTF-backed writing.
- [x] Parse supported KF animation data and provide conversion/export paths.
- [x] Decode supported DDS and TGA inputs and convert supported images to PNG.
- [x] Convert BIK video to OGV when the configured FFmpeg backend is available.
- [x] Detect BIKf/BIKb/BIKi signatures and identify NIF files by their NetImmerse header for asset routing (`sunder_format_detection`). This does not establish full decode/conversion coverage for every variant.
- [x] Export supplied TES3 terrain data; Keening remains owner of LAND/LTEX semantics.
- [x] Exercise BSA/audio, NIF schema, and KF converter paths with synthetic tests.

Evidence: `sunder_bsa_audio`, `sunder_nif_schema`, `sunder_kf_converter`, Wraithguard content fixtures, plus desktop build. Supported versions and unimplemented block behavior are described in `sunder/README.md`.

## Archives and resolution

- [ ] Extract archive parsing/streaming into an independently buildable `sunder_archive` library; keep BSA version detection in this module and return source provenance through the shared Sunder API.
- [ ] Complete BSA version/flag coverage for Morrowind, Oblivion, FO3, and FNV independently.
- [x] Test TES4-family v104 embedded-name extraction: matching length-prefixed paths are stripped before decompressing compressed payloads, and uncompressed/empty entries work; mismatched embedded paths are rejected (`sunder_bsa_audio`). Synthetic FO3-style archive only; retail archive compatibility and remaining flags stay open.
- [ ] Verify case folding, path normalization, duplicate names, compression variants, malformed offsets, empty entries, and large archives.
- [ ] Specify one resolver precedence policy for loose files, plugin/master archives, and archive conflicts; share it between runtime and tools.
- [ ] Make archive handles' thread-safety and lifetime contract explicit; add bounded streaming, cancellation, and concurrent-read tests.
- [ ] Provide safe extraction that rejects absolute paths and traversal and preserves a provenance manifest.
- [ ] Deduplicate identical source reads and expose cache/IO metrics without duplicating resolver logic in consumers.

## NIF, KF, and glTF

- [ ] Replace or resolve the tracked NifTools-derived XML/generated declaration licensing risk before release distribution.
- [ ] Maintain an independently authored format/version support matrix and parser fixtures.
- [ ] Complete needed TES3 NIF block coverage, material/texture semantics, skinning, controllers, collision, and animation.
- [ ] Validate selected Oblivion/FO3/FNV variants and report per-block unsupported diagnostics.
- [ ] Complete glTF export for transforms, material slots, textures, skinning, animation, coordinate systems, and embedded/external asset policy.
- [ ] Add deterministic round-trip and geometry/image golden tests from synthetic, independently created fixtures.

## Images, audio, and video

- [ ] Extract image decoding/conversion into an independently buildable `sunder_image` library with header/version autodetection and a documented portable pixel/image API.
- [ ] Inventory image formats and variants used from Morrowind through Starfield; support each documented format/version and relevant palette, alpha, color-space, mip, and normal-map cases, with reproducible fixtures and a compatibility matrix.
- [ ] Define JPEG quality, metadata, color-space, alpha-loss, and output-path behavior.
- [ ] Add sound decoding/transcoding as a Sunder capability where it is reusable; gameplay sound selection/playback stays in Wraithguard/Godowind.
- [ ] Extract video/container dispatch into an independently buildable `sunder_video` library; detect BIK, OGV, MP4, AVI, and MKV from signatures/container headers and report version/codec support without a Keening game ID.
- [ ] Define per-container video/audio codec coverage and validate BIK variants plus FFmpeg-backed decode/convert behavior against licensed or independently created fixtures; OGV is currently the evidenced conversion target.
- [ ] Add MP4, AVI, and MKV support only with documented codec/backend configuration, redistribution obligations, and verified fixtures; container recognition alone is not decode support.
- [ ] Keep optional format backends isolated so portable builds do not inherit desktop-only or ABI-incompatible libraries.

## Modular library layout — `dev-v0.1.5`

- [ ] Extract NIF/KF mesh reading and conversion into an independently buildable mesh library with its own API, dependencies, tests, and format/version matrix.
- [ ] Extract image reading/conversion, BSA/archive handling, and video reading into separate Sunder libraries; keep the umbrella target convenient for consumers that want all modules.
- [ ] Ensure each focused target configures and builds without unrelated module dependencies; preserve shared byte-stream/provenance primitives in a small common layer.
- [ ] Record stable API/ABI policy, versioning, dependency licenses, optional codec backends, supported platforms, and what forces a rebuild.
- [ ] Define a completion record per module: supported-format matrix, positive/negative fixtures, malformed-input/fuzz coverage, deterministic output checks, performance limits, and platform/build evidence.
- [ ] Keep proprietary Bethesda game files and assets out of source distributions, build products, test fixtures, and release artifacts. Use synthetic or independently licensed fixtures for validation.

## Export and platform support

| Source | Current output | Dependency / limit |
|---|---|---|
| BSA entry | bytes or extracted original file | Sunder; no Godot dependency |
| NIF scene | glTF for supported geometry | TinyGLTF; coverage varies by NIF block/version |
| KF | supported converted animation data | Sunder converter; full animation coverage open |
| DDS/TGA | PNG for supported inputs | Sunder decoders |
| BIK | OGV | FFmpeg CLI or configured FFmpeg library; not enabled in current Wasm preset |
| LAND-derived terrain | glTF/mesh output from caller-supplied arrays | Keening supplies semantics; Godot adapter may instead create Godot mesh resources |

- [ ] Build/test desktop, Android, Wasm, Wii U, PS3, and Xbox candidates separately; mark unsupported until toolchain/link/runtime evidence exists.
- [ ] Do not add SDL_image/SDL_mixer/FFmpeg to portable core by default; assess platform backends at the frontend boundary.
- [ ] Publish dependency versions, licenses, optional build switches, and binary redistribution notes.

## Release gate

- [ ] Archive and decoder tests pass per format/version and under malformed-input/fuzz tests.
- [ ] Export outputs are deterministic, path-safe, and validated by independent consumers.
- [ ] Source archive/path provenance survives conversion and is available to Kagrenac-GUI.
- [ ] No Sunder public header depends on Keening, Godot, or UI types.
- [ ] Every bundled decoder/library has a recorded version, license, and platform ABI check.

## Verification log

| Candidate / commit | Evidence | Remaining limits |
|---|---|---|
| `dev-v0.1.5-alpha2` working tree | `vivec scan-assets` indexed all 17 installed Oblivion base-game and official DLC BSA archives (147,629 entries); a direct Sunder extraction probe decoded five sampled NIF payloads from `Oblivion - Meshes.bsa`. Synthetic v103/v104 regression fixtures also pass. | Retail Oblivion indexing and sampled extraction only; FO3 remains synthetic-only, and archive flags, complete extraction, and mesh conversion coverage remain open. |
| `dev-v0.1.0` baseline | Desktop CTest suite: 14/14 passed before candidate-specific parser work | NIF full fidelity, broad game/version coverage, MP4, safe extraction manifest, and device/console validation remain open |
| `dev-v0.1.5-alpha2` working tree | `sunder_bsa_audio` passed TES3 and TES4-family fixtures, including Oblivion-style v103 uncompressed data and a Fallout 3-style v104 fixture covering default zlib compression, a per-file uncompressed override, and a zero-byte entry at end-of-archive. | Synthetic fixtures only; retail Oblivion/FO3 archives, remaining flags, malformed-input coverage, and broad BSA compatibility remain open. |
| `dev-v0.1.5-alpha2` working tree | `sunder_nif_schema` verifies Bethesda stream-version-aware schema selection, Oblivion `NiTexturingProperty`, FO3/Oblivion Havok material alternatives, and a synthetic Oblivion `NiTriStripsData` scene. A retail Oblivion BSA sample converted 178/200 selected NIF scenes. | Selected-sample evidence only; full Oblivion/FO3/FNV block coverage, old 10.0.1.0 layouts, animation, textures, and retail FO3 validation remain open. |
