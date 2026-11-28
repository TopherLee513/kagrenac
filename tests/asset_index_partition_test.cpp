#include <vivec/asset_indexer.hpp>
#include <cassert>
#include <filesystem>
#include <fstream>
#include <string>

int main() {
    namespace fs = std::filesystem;
    const fs::path root = fs::temp_directory_path() / "kagrenac_asset_index_partition_test";
    std::error_code ec; fs::remove_all(root, ec); fs::create_directories(root, ec);
    vivec::AssetIndexResult r;
    r.plugin = "Test.esm";
    r.data_files = "/data";
    r.assets.push_back({"Meshes/a.nif", "meshes", "STAT", "a", "MODL", {}, "/data/Morrowind.bsa", "Morrowind.bsa"});
    r.assets.push_back({"Textures/a.dds", "textures", "STAT", "a", "MODL", {}, "/data/Morrowind.bsa", "Morrowind.bsa"});
    const fs::path manifest = root / "Test.assets.json";
    assert(vivec::AssetIndexer::write_json(r, manifest));
    assert(fs::file_size(manifest) < 4096);
    assert(fs::is_regular_file(root / "Test.assets" / "Meshes" / "meshes.json"));
    assert(fs::is_regular_file(root / "Test.assets" / "Textures" / "textures.json"));
    fs::remove_all(root, ec);
    return 0;
}
