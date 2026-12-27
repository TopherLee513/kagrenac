/**
 * @file kagrenac/workshop/src/asset_indexer.cpp
 * @brief asset indexer.
 */

#include <vivec/asset_indexer.hpp>
#include <vivec/utils.hpp>

#include <keening/plugin.hpp>
#include <sunder/bsa_reader.hpp>
#include <sunder/asset_resolver.hpp>
#include <sunder/nif_converter.hpp>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <functional>
#include <map>
#include <unordered_map>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <vector>

namespace vivec {
namespace {
using json = nlohmann::json;

std::string lower(std::string s) {
    for (char& c : s) {
        if (c == '\\') c = '/';
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

std::string trim_nul(std::string s) {
    while (!s.empty() && s.back() == '\0') s.pop_back();
    return s;
}

std::string category_for(const std::string& path, const std::string& sub_type) {
    const std::string p = lower(path);
    const auto ext = fs::path(p).extension().string();
    if (ext == ".nif") return "meshes";
    if (ext == ".kf") return "animations";
    if (ext == ".dds" || ext == ".tga" || ext == ".bmp" || ext == ".png" ||
        ext == ".jpg" || ext == ".jpeg") {
        if (p.rfind("icons/", 0) == 0 || sub_type == "ITEX") return "icons";
        if (p.rfind("bookart/", 0) == 0) return "bookart";
        return "textures";
    }
    if (ext == ".wav" || ext == ".mp3" || ext == ".ogg") return "sounds";
    if (ext == ".bik" || ext == ".avi" || ext == ".mp4" || ext == ".ogv") return "videos";
    return {};
}

bool looks_asset_path(const std::string& raw) {
    if (raw.empty() || raw.size() > 1024) return false;
    const std::string p = lower(trim_nul(raw));
    // Several TES4 record fields are binary payloads. A coincidental `.nif`
    // byte sequence in one of them must not become a filesystem partition
    // name when the manifest is written.
    for (const unsigned char byte : p) {
        if (byte < 0x20 || byte == 0x7f) return false;
    }
    return !category_for(p, {}).empty();
}

std::string record_id(const keening::ESMRecord& r) {
    const auto* name = r.find("NAME");
    return name ? trim_nul(name->as_string()) : std::string{};
}

} // namespace

AssetIndexResult AssetIndexer::build(const fs::path& plugin_path,
                                     const fs::path& data_files_root) const {
    AssetIndexResult result;
    result.plugin = plugin_path.filename().string();
    result.data_files = fs::absolute(data_files_root).string();

    // Build one dependency-aware resolver from the plugin's declared masters.
    std::vector<std::string> load_order = resolve_plugin_load_order(plugin_path);
    if (load_order.empty()) load_order.push_back(plugin_path.filename().string());

    std::vector<keening::PluginDocument> documents;
    documents.reserve(load_order.size());
    std::vector<const keening::ESMRecord*> records;
    const fs::path data_root = fs::absolute(data_files_root);
    for (const auto& name : load_order) {
        fs::path source = plugin_path;
        std::string wanted = lower(fs::path(name).filename().string());
        if (wanted != lower(plugin_path.filename().string())) {
            source = data_root / fs::path(name).filename();
            std::error_code ec;
            if (!fs::is_regular_file(source, ec)) {
                for (const auto& entry : fs::directory_iterator(data_root, ec)) {
                    if (ec) break;
                    if (entry.is_regular_file(ec) &&
                        lower(entry.path().filename().string()) == wanted) {
                        source = entry.path();
                        break;
                    }
                }
            }
        }
        documents.emplace_back();
        auto& document = documents.back();
        if (!document.load(source.string())) {
            result.error = "Cannot load plugin in active load order " + name + ": " + document.error();
            return result;
        }
        for (const auto& record : document.records()) records.push_back(&record);
    }

    sunder::AssetResolver resolver;
    if (!resolver.build(data_files_root, load_order)) {
        result.error = resolver.error();
        return result;
    }
    for (const auto& info : resolver.archives())
        result.bsas_scanned.push_back(fs::path(info.path).filename().string());
    result.loose_files_scanned = 0;
    for (const auto& path : resolver.paths()) {
        // This is intentionally a metadata count; the resolver does not read
        // loose asset contents while building the index.
        (void)path; ++result.loose_files_scanned;
    }

    std::unordered_map<std::string, const keening::ESMRecord*> objects;
    for (const auto* record : records) {
        const auto& r = *record;
        ++result.records_scanned;
        const std::string id = lower(record_id(r));
        if (!id.empty()) objects[id] = &r;
    }

    // Asset key -> index. Keep provenance from every record that references it.
    std::map<std::string, size_t> asset_indices;

    std::function<void(const std::string&, const keening::ESMRecord&, const std::string&)> add_asset;
    add_asset = [&](const std::string& raw,
                    const keening::ESMRecord& rec,
                    const std::string& sub_type) {
        std::string path = lower(trim_nul(raw));
        while (!path.empty() && path.front() == '/') path.erase(path.begin());
        if (path.rfind("data files/", 0) == 0) path.erase(0, 11);
        while (path.rfind("./", 0) == 0) path.erase(0, 2);

        const std::string category = category_for(path, sub_type);
        if (category.empty()) return;

        const std::string key = category + "\n" + path;

        size_t index = 0;
        const auto ai = asset_indices.find(key);
        if (ai == asset_indices.end()) {
            index = result.assets.size();
            asset_indices.emplace(key, index);
            result.assets.push_back(
                {path, category, rec.type, record_id(rec), sub_type, {}, {}, {}});
        } else {
            index = ai->second;
        }

        auto& asset = result.assets[index];

        const sunder::AssetResolution resolved = resolver.resolve(path);
        for (const auto& source : resolved.sources) {
            IndexedAssetSource candidate;
            candidate.kind = source.kind == sunder::AssetSource::Kind::Loose ? "loose" : "bsa";
            candidate.path = source.path.string();
            candidate.archive = source.archive;
            const bool exists = std::any_of(asset.sources.begin(), asset.sources.end(),
                [&](const auto& existing) {
                    return existing.kind == candidate.kind &&
                           lower(existing.path) == lower(candidate.path);
                });
            if (!exists) asset.sources.push_back(std::move(candidate));
        }
        if (const auto* source = resolved.source()) {
            asset.resolved_source = source->path.string();
            asset.resolved_archive = source->archive;
        }
    };

    std::function<void(const keening::ESMRecord&)> scan_record;
    scan_record = [&](const keening::ESMRecord& rec) {
        for (const auto& sub : rec.subrecords) {
            const std::string value = trim_nul(sub.as_string());
            if (looks_asset_path(value))
                add_asset(value, rec, sub.type);
        }
    };

    for (const auto* record : records) scan_record(*record);

    // NIFs can reference textures that never occur as plugin subrecord strings.
    // Parse only NIFs already referenced by the plugin.
    const auto mesh_assets_snapshot = result.assets;
    for (const auto& asset : mesh_assets_snapshot) {
        if (asset.category != "meshes") continue;

        std::vector<uint8_t> data;
        bool loaded = false;

        for (const auto& source : asset.sources) {
            if (source.kind == "loose") {
                std::ifstream in(source.path, std::ios::binary);
                if (!in) continue;

                data.assign(std::istreambuf_iterator<char>(in), {});
                if (!data.empty()) {
                    loaded = true;
                    break;
                }
            } else if (source.kind == "bsa") {
                data = sunder::BSAScanner::extract(source.path, asset.path);
                if (!data.empty()) {
                    loaded = true;
                    break;
                }
            }
        }

        if (!loaded) continue;

        sunder::NIFConverter nif;
        sunder::NIFInfo info;
        if (!nif.parse(data, info)) continue;

        const keening::ESMRecord* origin = nullptr;
        for (const auto* record : records) {
            const auto& r = *record;
            if (r.type == asset.record_type &&
                record_id(r) == asset.record_id) {
                origin = &r;
                break;
            }
        }
        if (!origin) continue;

        for (const auto& texture : info.texture_lookup) {
            const std::string texture_path =
                texture.second.empty() ? texture.first : texture.second;
            if (!texture_path.empty())
                add_asset(texture_path, *origin, "NIF_TEXTURE");
        }
    }

    // CELL references point to object records by NAME. Pull in the object's
    // model/icon/texture data without importing unrelated loose files.
    for (const auto* cell : records) {
        if (cell->type != "CELL") continue;
        for (const auto& sub : cell->subrecords) {
            if (sub.type != "NAME") continue;

            const std::string id = lower(trim_nul(sub.as_string()));
            ++result.references_scanned;

            const auto it = objects.find(id);
            if (it != objects.end()) scan_record(*it->second);
        }
    }

    std::sort(result.assets.begin(), result.assets.end(),
              [](const auto& a, const auto& b) {
                  if (a.category != b.category)
                      return a.category < b.category;
                  return a.path < b.path;
              });

    return result;
}

bool AssetIndexer::write_json(const AssetIndexResult& result, const fs::path& path) {
    // Keep the human-readable manifest small. Asset records are partitioned by
    // their Data Files top-level folder and semantic category so mobile tools
    // never need to open a multi-megabyte monolithic JSON document.
    json manifest;
    manifest["game"] = result.plugin;
    manifest["plugin"] = result.plugin;
    manifest["data_files"] = result.data_files;
    manifest["stats"] = {
        {"records_scanned", result.records_scanned},
        {"cell_references_scanned", result.references_scanned},
        {"loose_files_scanned", result.loose_files_scanned},
        {"bsas_scanned", result.bsas_scanned.size()},
        {"assets", result.assets.size()}
    };
    manifest["bsas_scanned"] = result.bsas_scanned;
    manifest["format"] = "kagrenac.asset-index.v2";
    manifest["partitions"] = json::array();

    std::map<std::string, std::map<std::string, std::vector<const IndexedAsset*>>> partitions;
    for (const auto& asset : result.assets) {
        fs::path ap(asset.path);
        std::string folder = ap.begin() != ap.end() ? ap.begin()->string() : "root";
        std::string category = asset.category.empty() ? "other" : asset.category;
        partitions[folder][category].push_back(&asset);
    }

    const fs::path base = path.parent_path() / path.stem();
    std::error_code ec;
    fs::create_directories(base, ec);
    if (ec) return false;

    for (const auto& [folder, categories] : partitions) {
        const fs::path folder_dir = base / folder;
        fs::create_directories(folder_dir, ec);
        if (ec) return false;
        for (const auto& [category, assets] : categories) {
            json chunk;
            chunk["format"] = "kagrenac.asset-index.v2.part";
            chunk["folder"] = folder;
            chunk["category"] = category;
            chunk["count"] = assets.size();
            chunk["assets"] = json::array();
            for (const auto* a : assets) {
                json x;
                x["path"] = a->path;
                x["category"] = a->category;
                x["record_type"] = a->record_type;
                x["record_id"] = a->record_id;
                x["subrecord"] = a->subrecord;
                x["resolved_source"] = a->resolved_source;
                x["resolved_archive"] = a->resolved_archive;
                x["sources"] = json::array();
                for (const auto& source : a->sources)
                    x["sources"].push_back({{"kind", source.kind}, {"path", source.path}, {"archive", source.archive}});
                chunk["assets"].push_back(std::move(x));
            }
            const fs::path out = folder_dir / (category + ".json");
            std::ofstream f(out);
            if (!f) return false;
            f << chunk.dump(2) << '\n';
            if (!f) return false;
            manifest["partitions"].push_back({
                {"folder", folder}, {"category", category},
                {"count", assets.size()},
                {"file", (fs::path(path.stem()) / folder / (category + ".json")).generic_string()}
            });
        }
    }

    std::ofstream out(path);
    if (!out) return false;
    out << manifest.dump(2) << '\n';
    return static_cast<bool>(out);
}

} // namespace vivec
