#pragma once

/** @file
 * @brief Asset indexing and source-resolution interfaces for the Vivec workspace.
 */

#include <string>
#include <vector>
#include <filesystem>

namespace vivec {

namespace fs = std::filesystem;

struct IndexedAssetSource {
    std::string kind; // loose | bsa
    std::string path; // absolute loose path or BSA path
    std::string archive; // BSA filename when kind == "bsa"
};

struct IndexedAsset {
    std::string path;       // normalized Data Files-relative path
    std::string category;   // meshes, textures, icons, bookart, sounds, videos, animations, other
    std::string record_type;
    std::string record_id;
    std::string subrecord;
    std::vector<IndexedAssetSource> sources;
    std::string resolved_source; // preferred source path used for conversion
    std::string resolved_archive; // BSA filename when resolved_source is a BSA
};

struct AssetIndexResult {
    std::string plugin;
    std::string data_files;
    std::vector<IndexedAsset> assets;
    std::vector<std::string> bsas_scanned;
    size_t records_scanned = 0;
    size_t references_scanned = 0;
    size_t loose_files_scanned = 0;
    std::string error;
};

/** Build a reference-driven asset index for a TES3 plugin.
 *
 * The index scans the selected plugin and its declared masters, follows CELL
 * NAME links to object records, and resolves sources BSA-first with loose files
 * as fallback. It does not copy arbitrary loose assets.
 */
class AssetIndexer {
public:
    AssetIndexResult build(const fs::path& plugin_path,
                           const fs::path& data_files_root) const;

    static bool write_json(const AssetIndexResult& result, const fs::path& path);
};

} // namespace vivec
