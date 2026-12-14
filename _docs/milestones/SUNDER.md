# Sunder feature-complete checklist

Sunder owns archive and loose-file access, source provenance, binary asset decoding, and non-engine conversion. It does not interpret ESM/ESP records, choose gameplay meaning, or create Godot resources. Checkboxes describe implemented/tested capability, not universal compatibility.

For the planned `dev-v0.1.5` handoff, provide decoded/provenanced asset values
to Wraithguard; keep reusable world reconstruction out of Godowind's extension
and keep Godot resource creation in the optional adapter. See
[architecture](../ARCHITECTURE.md).

## Current verified baseline

- [x] Read/index supported BSA variants, stream and extract entries, and report archive errors.
- [x] Resolve asset paths across loose files and archives while retaining source provenance.
- [x] Read supported TES3 and selected later Gamebryo NIF data through bounded reader/document/scene layers.
- [x] Convert supported NIF scene geometry to glTF using TinyGLTF-backed writing.
- [x] Parse supported KF animation data and provide conversion/export paths.
- [x] Decode supported DDS and TGA inputs and convert supported images to PNG.
- [x] Convert BIK video to OGV when the configured FFmpeg backend is available.
- [x] Detect BIKf/BIKb/BIKi signatures and identify NIF files by their NetImmerse header for asset routing (`sunder_format_detection`). This does not establish full decode/conversion coverage for every variant.
- [x] Export supplied TES3 terrain data; Keening remains owner of LAND/LTEX semantics.
- [x] Exercise BSA/audio, NIF schema, and KF converter paths with synthetic tests.

Evidence: `sunder_bsa_audio`, `sunder_nif_schema`, `sunder_kf_converter`, Wraithguard content fixtures, plus desktop build. Supported versions and unimplemented block behavior are described in `sunder/README.md`.

## Archives and resolution

- [ ] Complete BSA version/flag coverage for Morrowind, Oblivion, FO3, and FNV independently.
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

- [ ] Support all image formats actually found in target games, including palette/alpha/color-space/normal-map cases; emit PNG/JPEG as requested.
- [ ] Define JPEG quality, metadata, color-space, alpha-loss, and output-path behavior.
- [ ] Add sound decoding/transcoding as a Sunder capability where it is reusable; gameplay sound selection/playback stays in Wraithguard/Godowind.
- [ ] Verify BIK variants and FFmpeg pixel/audio behavior against known fixtures; OGV is currently the evidenced target.
- [ ] Add MP4 only when FFmpeg configuration and redistribution obligations are documented and tested.
- [ ] Keep optional format backends isolated so portable builds do not inherit desktop-only or ABI-incompatible libraries.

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
| `dev-v0.1.0` baseline | Desktop CTest suite: 14/14 passed before candidate-specific parser work | NIF full fidelity, broad game/version coverage, MP4, safe extraction manifest, and device/console validation remain open |
