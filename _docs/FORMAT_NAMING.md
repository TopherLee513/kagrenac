/**
 * @file _docs/FORMAT_NAMING.md
 * @brief Kagrenac engine-facing file naming conventions.
 */

# Kagrenac file extensions

- `.km` — complete master export (source `.esm`), or a merged `KAGR` world
  container when created with `vivec export-bin --merged`.
- `.kp` — complete plugin export (source `.esp` or other plugin format).
- `.ka` — reserved for a future Kagrenac packed asset archive.
- `.ks` — reserved for a future Kagrenac save-game format.

Single-plugin `.km`/`.kp` files contain the complete record stream exposed by Keening's
`ESMReader`, including the plugin header, masters, and every loaded record and
subrecord. They are not a replacement for the original Bethesda file format;
they are an engine-neutral compiled representation for Kagrenac/Godowind.

The merged `KAGR` version 3 container uses fixed-width little-endian integers
and IEEE-754 binary32 floats, with no pointers or native `size_t` fields. This
makes its bytes stable across host architectures for a cross-target bake
pipeline. Console SDK/runtime loading is not implemented yet; console builds
can consume the format once their bake adapter uses the Keening reader.

Spatial files such as `land.bin`, `refs.bin`, and `pathgrid.bin` remain derived
world indexes and are not the complete plugin representation. Merged `KAGR`
containers retain multiple source plugin layers and merged semantic records.
