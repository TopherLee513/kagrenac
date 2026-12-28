# Sunder feature-complete checklist

Sunder owns archive and loose-file access, source provenance, binary asset decoding, and non-engine conversion. It does not interpret ESM/ESP records, choose gameplay meaning, or create Godot resources. Checkboxes describe implemented/tested capability, not universal compatibility.

For the planned `dev-v0.1.5` handoff, provide decoded/provenanced asset values
to Wraithguard; keep reusable world reconstruction out of Godowind's extension
and keep Godot resource creation in the optional adapter. See
[architecture](../ARCHITECTURE.md).

The `dev-v0.1.5-beta` move puts Sunder under `kagrenac/sunder/`. Sunder now
builds by handler object targets and also produces build-tree component
archives, while retaining `libsunder.a` as the compatibility aggregate.
Planned
subprojects: `sunder-archive` (`.bsa` and loose files), `sunder-mesh-core`,
`sunder-mesh-tes3`, and `sunder-mesh-tes4plus` (project-owned compiled NIF
profiles and typed decoders; see
[`NIF_COLLISION_AND_SCHEMA_PLAN.md`](../NIF_COLLISION_AND_SCHEMA_PLAN.md)),
`sunder-image` (stb), `sunder-video` (FFmpeg), and `sunder-audio` (likely the
same FFmpeg backend). Each handler detects container, format, and version from
the input header. Keening does not supply the expected game or format. Fallout
3 and New Vegas append verified differences to the TES4-plus path. Skyrim/TES5
comes after TES4-family support, with Fallout 4/76 appended to that version
family. See
[v0.1.5 source layout](DEV_V0.1.5.md#v015-source-layout).

## Current verified baseline

- [x] Read/index supported BSA variants, stream and extract entries, and report archive errors.
- [x] Validate TES4 v103/v104 indexing against the installed Oblivion and Fallout 3 GOTY archives: all 17 Oblivion and 16 FO3 BSAs parse; sampled extraction succeeds for 444/444 Oblivion and 321/321 FO3 files. The sample includes a full 127/127 extraction of `Fallout - Misc.bsa`; its `menus/s.txt` entry omits the Adler-32 trailer but has a complete raw DEFLATE stream. Extraction verifies stream end, complete input consumption, and declared output length. This is not full archive or flag coverage.
- [x] Resolve asset paths across loose files and archives while retaining source provenance.
- [x] Read supported TES3 and selected later Gamebryo NIF data through bounded reader/document/scene layers.
- [x] Decode conditional Bethesda stream-header fields and expose the secondary stream version in synthetic Oblivion `20.0.0.5` and FO3/FNV `20.2.0.7` NIF headers (`sunder_nif_schema`). This verifies header layout only, not full scene decoding.
- [x] Preserve modern NIF header string tables and resolve string-table references in scene strings; decode Bethesda `NiAVObject` flags as 32-bit values when the stream version is above 26, and honor FO3 material field conditions. Synthetic FO3 fixtures and 15/15 selected retail Fallout 3 marker NIF conversions pass.
- [x] Consume Oblivion 10.1 per-block Group IDs, versioned `NiSkinPartition` presence fields, TES4 `TexDesc` flags, and FO3 string-table-backed `NiControllerSequence` / `NiFloatExtraDataController` fields. Synthetic alignment fixtures pass; deterministic retail conversions cover a 300-file Oblivion sample, 1,000 Fallout 3 NIFs, and all 14,881 NIF entries in the installed New Vegas `Fallout - Meshes.bsa`. This does not establish visual or collision fidelity, KF coverage, or conversion of meshes stored in other DLC archives.
- [x] Preserve the NIF attached-collision-object link as portable scene metadata, keep it distinct from decoded collision geometry, and round-trip it through scene JSON (`sunder_nif_schema_test`). This records collision presence only; it does not decode Havok shapes or establish collision behavior.
- [x] Decode TES4 BSA v103/v104 header and table integers explicitly as little-endian values; cover synthetic Oblivion and FO3 archives in `sunder_bsa_audio`. Host big-endian execution remains unverified.
- [x] Convert supported NIF scene geometry to glTF using TinyGLTF-backed writing.
- [ ] Preserve attached Havok collision bodies and decode exact Oblivion/FO3/FNV physics shapes. The Godot runtime currently uses a bounded AABB box proxy when the NIF has a collision-object link but no decoded shape; this is approximate and not checked as collision support.
- [x] Keep TES3 KF parsing on its own version-specific path; add a separate TES4+ Gamebryo path for controller sequences, string-palette target names, text keys, and standard transform tracks. Synthetic Oblivion 20.0.0.4 coverage passes.
- [x] Audit and parse every installed TES4+ KF file across Oblivion, Fallout 3, and New Vegas base/DLC BSAs; retain every `NiControllerSequence` as a separate animation and export multi-sequence files as multi-animation glTF. The audit covers 2,457 Oblivion files / 2,465 clips, 3,572 FO3 files / 3,608 clips, and 5,014 FNV files / 5,059 clips. Constant keys export with glTF `STEP`; no retail file failed structural parsing. Proprietary files and extracted output remain outside the repository.
- [ ] Complete TES4+ KF channel support: all 11,043 installed base/DLC KF files parse across Oblivion, FO3, and FNV. The retail audit retains 257,472 of 257,559 channel entries as 241,564 B-spline transform, 10,298 scalar, 3,477 boolean, 740 point-vector, 868 compressed B-spline scalar, and 525 compressed B-spline point-vector tracks. It also preserves base/key data for 76 `BSRotAccumTransfInterpolator` channels, retaining their source class and marking their accumulated-rotation behavior as not sampled. Of the splines, 3,065 transform, 239 compressed scalar, and 138 compressed point-vector tracks lack basis references and are recorded as incomplete. Ten valid channels use `BSTreadTransfInterpolator`; one compressed scalar channel has non-finite numeric data and is classified as invalid. Basis evaluation, spline sampling, applying scalar/bool/point curves to properties, tread-transform decoding, accumulated-rotation playback, skeleton binding, and runtime playback remain open. Structural parsing does not establish animation fidelity.
- [x] Decode supported DDS and TGA inputs and convert supported images to PNG.
- [x] Convert an installed Morrowind Bink rev.i file (`mw_logo.bik`) to a valid Ogg/Theora file on Linux with the system FFmpeg backend. This verifies that sample and backend only; Android embedded FFmpeg and other BIK revisions still need device/fixture coverage.
- [x] Move BIK decode/conversion into the physical `sunder-video` subproject and expose `Kagrenac::sunder_video` / `libsunder-video.a` while preserving `libsunder.a`. The video source consumes the shared `ByteStream` API and keeps FFmpeg dependencies out of core/archive callers unless they link video.
- [x] Move shared NIF/document/scene/glTF sources and TES3/TES4-plus NIF/KF decoders into the physical `sunder-mesh` CMake subproject; move DDS/TGA/STB decode and conversion sources into `sunder-image`. Preserve the object-group targets, build-tree archives, public headers, and `libsunder.a` compatibility aggregate.
- [x] Decode timestamped BIK frames to RGBA, decode audio to interleaved float PCM, and seek through `VideoStream`; keep `next_frame_rgba()` as a compatibility wrapper. Linux CLI test decodes the installed Morrowind logo BIK, checks frame dimensions/timestamps and audio samples, seeks, and verifies OGV output. This is sample coverage, not every Bink codec revision.
- [x] Connect Godowind's title logo, menu loop, intro, and credits to a bounded worker-thread Sunder stream queue and Godot `ImageTexture`/`AudioStreamGenerator` playback. Keep OGV conversion as an asynchronous fallback and explicit Android export. The focused GX video component compiles and Godot 4.3 script parsing passes; full extension linking and in-engine playback remain to verify.
- [ ] Verify the embedded FFmpeg decode and audio path on Android hardware, including startup/menu playback, thermal/memory behavior, and BIK variants. Confirm exported OGV playback as fallback on the Godot Android export.
- [ ] Port/build the FFmpeg `sunder-video` backend for Wii U, PS3, and other console SDK toolchains and run target-device playback/conversion tests. A portable API and desktop build do not establish console codec availability or redistribution permission.
- [x] Detect BIKf/BIKb/BIKi signatures and identify NIF files by their NetImmerse header for asset routing (`sunder_format_detection`). This does not establish full decode/conversion coverage for every variant.
- [x] Export supplied TES3 terrain data; Keening remains owner of LAND/LTEX semantics.
- [x] Keep Sunder terrain vertices and NIF-derived geometry in source-space units by default. Generic glTF export can apply a caller-selected `unit_scale`; the Godot adapter owns TES3-to-meter conversion. This keeps engine choice out of Sunder's public API and implementation.
- [x] Exercise BSA/audio, NIF schema, and KF converter paths with synthetic tests.

Evidence: `sunder_bsa_audio`, `sunder_nif_schema`, `sunder_kf_converter`, `sunder_source_units`, Wraithguard content fixtures, a CLI-only Sunder build with `ENABLE_GODOT=OFF`, and the Godot desktop adapter build. Supported versions and unimplemented block behavior are described in `../kagrenac/sunder/README.md`.

## Archives and resolution

- [ ] Move BSA parsing and loose Data Files lookup into `kagrenac/sunder/sunder-archive` during the beta layout. That subproject returns bytes and provenance through the same `sunder` API and `libsunder.a`. Decoding stays in the mesh, image, video, and audio subprojects.
- [ ] Complete BSA version/flag coverage for Morrowind, Oblivion, FO3, and FNV independently.
- [x] Test TES4-family v104 embedded-name extraction: matching length-prefixed paths are stripped before decompressing compressed payloads, and uncompressed/empty entries work; mismatched embedded paths are rejected (`sunder_bsa_audio`). Synthetic FO3-style archive only; retail archive compatibility and remaining flags stay open.
- [x] Permit zero-length TES4 BSA entries to share a payload offset with the next nonempty entry, while checking nonempty extents for overlap. Synthetic alias fixture passes; this also allows the installed Oblivion `Voices2.bsa` archive to index.
- [ ] Verify case folding, path normalization, duplicate names, compression variants, malformed offsets, empty entries, and large archives.
- [ ] Specify one resolver precedence policy for loose files, plugin/master archives, and archive conflicts; share it between runtime and tools.
- [ ] Make archive handles' thread-safety and lifetime contract explicit; add bounded streaming, cancellation, and concurrent-read tests.
- [ ] Provide safe extraction that rejects absolute paths and traversal and preserves a provenance manifest.
- [ ] Deduplicate identical source reads and expose cache/IO metrics without duplicating resolver logic in consumers.

## NIF, KF, and glTF

- [ ] Replace or resolve the tracked NifTools-derived XML/generated declaration licensing risk before release distribution.
- [ ] Maintain an independently authored format/version support matrix and parser fixtures.
- [x] Carry TES3 `NiSkinData` transforms and per-bone weights plus `NiSkinInstance` skeleton/bone links into the portable scene API and JSON v2 serializer. Synthetic end-to-end Morrowind NIF fixture and JSON round-trip pass; skin partition variants, full NIF coverage, glTF skin export, and Godot rig realization remain open.
- [ ] Complete needed TES3 NIF block coverage, material/texture semantics, skinning, controllers, collision, and animation.
- [ ] Validate selected Oblivion/FO3/FNV variants and report per-block unsupported diagnostics.
- [ ] Expand Oblivion retail coverage beyond the 300-file stratified sample and resolve known unsupported blocks, including the endgame `battle.nif` failure after Havok collision data.
- [x] Convert every NIF entry in the installed Fallout: New Vegas `Fallout - Meshes.bsa` to glTF (14,881/14,881; zero parser/export failures). This covers that mesh archive only, not every DLC BSA, KF animation, Havok shape, material fidelity, or Godot runtime scene.
- [ ] Complete glTF export for transforms, material slots, textures, skinning, animation, coordinate systems, and embedded/external asset policy.
- [ ] Add deterministic round-trip and geometry/image golden tests from synthetic, independently created fixtures.

## Images, audio, and video

- [x] Move DDS/TGA image decode and conversion into the physical `kagrenac/sunder/sunder-image` CMake subproject. Preserve the portable API and `libsunder.a` aggregate; format/version coverage beyond existing decoder paths remains open.
- [ ] Inventory image formats and variants used from Morrowind through Starfield; support each documented format/version and relevant palette, alpha, color-space, mip, and normal-map cases, with reproducible fixtures and a compatibility matrix.
- [ ] Define JPEG quality, metadata, color-space, alpha-loss, and output-path behavior.
- [ ] Add sound decoding/transcoding as a Sunder capability where it is reusable; gameplay sound selection/playback stays in Wraithguard/Godowind.
- [x] Move BIK decode and conversion into the physical `kagrenac/sunder/sunder-video` CMake subproject and keep FFmpeg dependencies isolated to video callers. Broader OGV/MP4/AVI/MKV decode dispatch remains open.
- [ ] Define per-container video/audio codec coverage and validate BIK variants plus FFmpeg-backed decode/convert behavior against licensed or independently created fixtures; one retail Morrowind BIK now verifies Linux frame/audio decode, seeking, and OGV conversion. Other BIK revisions, Android hardware, and console toolchains remain open.
- [ ] Add MP4, AVI, and MKV support only with documented codec/backend configuration, redistribution obligations, and verified fixtures; container recognition alone is not decode support.
- [ ] Keep optional format backends isolated so portable builds do not inherit desktop-only or ABI-incompatible libraries.

## Modular library layout — `dev-v0.1.5-beta`

- [x] Compile TES3 NIF block decoding, Morrowind KF conversion, and TES3 asset conversion in `sunder_tes3_mesh_obj`; compile the TES4+ Bethesda NIF and KF decoders in `sunder_tes4plus_mesh_obj`; keep the shared NIF document, schema, scene contract, and glTF writer in `sunder_mesh_obj`. All object groups still fold into `libsunder.a`.
- [x] Produce build-tree static component archives (`libsunder-core.a`, `libsunder-archive.a`, `libsunder-mesh.a`, `libsunder-tes3-mesh.a`, `libsunder-tes4plus-mesh.a`, `libsunder-image.a`, and `libsunder-video.a`) from those same object groups, with explicit lower-layer links and `Kagrenac::sunder_*` aliases. Keep `libsunder.a` as the unchanged compatibility aggregate. Verified by configuring the CLI desktop tree and building image, TES4+, and aggregate targets; the component archive step linked existing objects without recompiling the handlers. These implementation archives are not installed as stable public ABI yet.
- [x] Keep the BSA and video tests linked to their focused component boundaries; link mesh/KF integration tests to `libsunder.a` because the shared scene dispatcher references both TES3 and TES4-plus decoders and TinyGLTF uses the image implementation. The first focused link attempt exposed these cross-archive references; the compatibility aggregate passed all seven Linux Sunder tests before the physical source move. Android Sunder-video archive and Godowind video-component compile pass with NDK r30; final APK and device playback remain open.
- [ ] Complete the TES4-plus decoder from verified Oblivion layouts, then append FO3 and FNV deltas. Add Skyrim/TES5 after TES4-family coverage, then FO4/76 deltas. The decoder target boundary is established; semantic, retail, and independent fixture coverage is not complete.
- [ ] Replace the XML-driven field reader and generated NIF declarations with project-owned compiled version profiles and decoders before removing the current GPL-provenance inputs; keep profile selection based on the file's version and stream fields, not a product/game ID.
- [ ] Move BSA parsing and shared asset resolver/path-index sources into physical `sunder-archive`; keep audio decode/stream/path helpers in `sunder-audio`. Image, mesh, and video are physically split; the archive/path ownership and audio module boundaries remain pending. Keep `libsunder.a` as the compatibility link target.
- [ ] Give each component library its own focused tests that can build without unrelated handlers. Preserve shared byte-stream and provenance primitives in a small common layer. Keep component archives build-tree-only until their APIs and ABI policy are defined.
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
| `dev-v0.1.6-alpha` working tree (2026-12-28) | `godowind` builds and all 39 desktop CTests pass. The installed Oblivion retail `meshes/creatures/bear/forward.kf` exports three separate glTF animations. Full BSA audit: 11,043/11,043 KF files parse across Oblivion, FO3, and FNV base/DLC archives. The audit classifies 257,472 channel entries into 241,564 spline-transform, 10,298 scalar, 3,477 boolean, 740 point-vector, 868 compressed spline-scalar, and 525 compressed spline-point3 tracks. An additional 76 `BSRotAccumTransfInterpolator` channels preserve inherited transform keys and type metadata but are not sampled with Bethesda's accumulation behavior. Of the splines, 3,065 transform, 239 compressed scalar, and 138 compressed point3 tracks lack basis references. Ten `BSTreadTransfInterpolator` channels remain undecoded; one compressed scalar channel contains non-finite values and is reported invalid. FNV `2hrunequip.kf` retains its 51 spline tracks and one scalar track in glTF extras. | Transform/spline/property playback, accumulated rotation, tread transforms, spline basis evaluation, skeleton binding, and in-game actor validation remain open. No proprietary files are committed. |
| `dev-v0.1.5-alpha2` working tree | `vivec scan-assets` indexed all 17 installed Oblivion base-game and official DLC BSA archives (147,629 entries); a direct Sunder extraction probe decoded five sampled NIF payloads from `Oblivion - Meshes.bsa`. Synthetic v103/v104 regression fixtures also pass. | Retail Oblivion indexing and sampled extraction only; FO3 remains synthetic-only, and archive flags, complete extraction, and mesh conversion coverage remain open. |
| `dev-v0.1.0` baseline | Desktop CTest suite: 14/14 passed before candidate-specific parser work | NIF full fidelity, broad game/version coverage, MP4, safe extraction manifest, and device/console validation remain open |
| `dev-v0.1.5-alpha2` working tree | `sunder_bsa_audio` passed TES3 and TES4-family fixtures, including Oblivion-style v103 uncompressed data and a Fallout 3-style v104 fixture covering default zlib compression, a per-file uncompressed override, and a zero-byte entry at end-of-archive. | Synthetic fixtures only; retail Oblivion/FO3 archives, remaining flags, malformed-input coverage, and broad BSA compatibility remain open. |
| `dev-v0.1.5-alpha2` working tree | `sunder_nif_schema` verifies Bethesda stream-version-aware schema selection, Oblivion `NiTexturingProperty`, FO3/Oblivion Havok material alternatives, and a synthetic Oblivion `NiTriStripsData` scene. A retail Oblivion BSA sample converted 178/200 selected NIF scenes. | Historical alpha2 result. Superseded for parse count by the alpha4 row. |
| `dev-v0.1.5-alpha4` working tree | `sunder_nif_schema` passes, including 20.0.0.4 stencil/material, manager-controlled blend interpolator, 10.0.1.2 padded NiNode, and 10.0.1.2 `bhkNiTriStripsShape` fixtures. The same 200-mesh retail sample parses 200/200 through `Document::parse` and `Scene::parse`. | Parse only. glTF export of that sample was not run. Full Oblivion/FO3/FNV block coverage, animation, textures, and retail FO3 meshes remain open. |
| `dev-v0.1.5-alpha4` working tree | `sunder_source_units` passes source-unit terrain and unit-scale default checks; CLI-only Sunder configuration/build succeeds with Godot disabled. The Godot desktop build also succeeds with scale conversion selected by Wraithguard's Godot adapter. Full CTest passes 23/23. | Build/test integration evidence only; does not increase NIF/BSA format coverage. Android and console builds remain unverified. |
| `dev-v0.1.5-alpha4` working tree | `sunder_nif_schema` passes FO3 string-table, 32-bit BS stream flags, and conditional `NiMaterialProperty` fixtures. `vivec convert-nif-batch --bsa ... --game fo3 --no-recursive` converted all 15 top-level NIFs from the installed `Fallout - Meshes.bsa` to temporary glTF output. | Selected marker meshes only, not a full FO3 archive audit. Oblivion's comparable 27-entry top-level marker batch converted 13/27; other NIF variants and full archive conversion remain open. Proprietary assets/output are outside the repository. |
| `dev-v0.1.5-beta` working tree | Godot 4.3 headless initialized the staged Godowind extension; a runtime smoke script started the persistent BIK worker and converted the installed Morrowind `bethesda logo.bik` to a valid OGV cache path with `progress=1`, `done=true`, and no error. Desktop Godowind target builds, and all 24 CTest cases pass. | Conversion worker and extension initialization verified; interactive Video-tab playback and UI responsiveness are not proven by headless conversion. |
| `dev-v0.1.5-beta` working tree | TES3 and TES4+ NIF block decoders now compile as separate Sunder object targets. The desktop Godowind target and Vivec relink, `sunder_nif_schema` passes against the split implementation, and all 24 CTest cases pass. Re-running the three installed Oblivion regression assets reproduces their documented failures in `battle.nif`, `restoration.nif`, and `obminetrap01.nif`. | Build-family boundary verified; those three Oblivion layout failures and broad FO3 retail NIF/KF coverage remain open. Proprietary test assets stayed outside the repository. |
| `dev-v0.1.5-beta` working tree | Sunder now routes KF by header/version: TES3 keeps its 4.0.0.2 reader, while a separate TES4+ decoder reads `NiControllerSequence`, controlled blocks, palettes, text keys, and regular transform interpolators. The synthetic 20.0.0.4 sequence fixture passes. Five KF files sampled from each installed Oblivion and FO3 mesh BSA all parse; Oblivion samples expose 67–76 standard tracks, FO3 samples 1–56, and unsupported channel counts remain visible in `KFInfo`. | Samples only, not archive-wide coverage. FO3 spline channels, multiple sequences, remaining interpolation variants, skeleton binding, glTF consumer validation, and playback are still open. Proprietary assets remained outside the repository. |
| Current working tree | Preserve TES4+ quadratic forward/back tangents and TBC values for translation/scale tracks; glTF writes those channels as CUBICSPLINE. The synthetic 20.0.0.4 fixture asserts parsed interpolation payloads and the exported interpolation mode. | This does not resolve the eight unsupported Oblivion sample channels, rotation spline interpolation, FO3 compressed spline tracks, multiple sequences, skeleton binding, target-engine validation, or playback. The five-per-game retail sample remains the only corpus evidence. |
| `dev-v0.1.5-beta` working tree | The installed-retail `sunder_oblivion_nif_retail_test` now converts `restoration.nif` and `obminetrap01.nif`. The trap mesh exposed an off-by-one recovery gate: the nearby-boundary check requires one following block, not three. The parser now attempts recovery for that near-end block and confirms its successor before accepting the boundary. | `battle.nif` still fails after Havok collision blocks at a `NiNode` with an invalid string length. This three-asset regression is local evidence only; the unrelated stratified 300-mesh failures and complete Oblivion/FO3 coverage remain open. |
| Current working tree (2026-12-26) | Extended the bounded generic 10.0.1.0 NIF candidate search to accept the 18-byte string/count prefix present in `meshes/creatures/minotaur/hornleftd.nif`. The synthetic schema regression now uses that prefix. The deterministic 300-file sample from the installed Oblivion mesh archive converts 300/300 to glTF. | One deterministic stratified sample only; complete archive coverage, `battle.nif`, FO3/FNV coverage, animation fidelity, collision fidelity, and visual validation remain open. Proprietary input and generated glTF stayed outside the repository. |
| Current working tree (2026-12-26) | FO3 `20.2.0.7` `NiGeometryData` uses `BSGeometryDataFlags`: bit 0 signals one UV set, while bits 1–5 are reserved. The prior generic mask misread `0x0003` as three sets and failed on retail `meshes/dungeons/office/rubblepiles/offrubblechunka01.nif`. Added a synthetic regression for that flag value, fixed the parser, and converted deterministic samples from the installed `Fallout - Meshes.bsa`: 1,000/10,989 NIFs pass; the 500-file run that exposed the bug passes 500/500. | Stratified samples only; all remaining archive entries, Havok collision shape decoding, FO3 animations, FNV retail variants, and visual/runtime validation remain open. Proprietary input and generated glTF stayed outside the repository. |
| Current working tree (2026-12-27) | The installed Oblivion mesh archive's deterministic 1,000-file stratified audit converts 997/1,000 on the current parser. `firetorchlarge.nif` passes; three remaining failures (`firearcanemedium01.nif`, `frostshield.nif`, and `oblivionwargateani02.nif`) are detailed in `OBLIVION.md`. Video, mesh, and image now have physical Sunder CMake subprojects while preserving `libsunder.a`; all seven focused Linux Sunder tests pass after the source move, including NIF/KF regressions and the BIK stream test. | This does not establish complete Oblivion NIF coverage. Collision shape decoding, particle layouts, full KF support, and visual/runtime integration remain open. Archive/audio source boundaries, stable installed component libraries, and proprietary asset separation remain open. |
| Current working tree (2026-12-27) | Improved the installed-retail NIF test failure report to print block records around the first failing block. A complete audit of the installed New Vegas `Fallout - Meshes.bsa` converts all 14,881 NIF entries to glTF with zero parser/export failures. | This is complete coverage of one archive only. DLC archive NIFs, Havok collision reconstruction, KF coverage, materials/textures, and Godot scene integration remain open. Proprietary input/output stayed outside the repository. |
| `dev-v0.1.6-alpha` working tree (2026-12-27) | Oblivion's installed `Oblivion - Meshes.bsa` was audited in bounded ranges: 8,031/8,032 NIFs completed parse-only; 7,984 parsed, 47 failed, and `meshes/oblivion/gate/obliviongate_forming.nif` exceeded a 45-second limit. The retail test now accepts `--range FIRST COUNT` and prints each active path before parsing. Boundary recovery reuses a scratch scene across candidate probes. | The audit does not convert those 8,031 entries to glTF. Forty-seven parser failures, one slow entry, DLC coverage, collision fidelity, and Godot scene output remain open; see `OBLIVION.md`. |
