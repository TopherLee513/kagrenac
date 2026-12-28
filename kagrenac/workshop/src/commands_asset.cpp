/**
 * @file kagrenac/workshop/src/commands_asset.cpp
 * @brief commands asset.
 */

// kagrenac/workshop/src/commands_asset.cpp
#include <vivec/commands.hpp>
#include <vivec/asset_indexer.hpp>
#include "vivec/utils.hpp"
#include <sunder/bsa_reader.hpp>
#include <sunder/asset_resolver.hpp>
#include <keening/plugin.hpp>
#include <sunder/asset_exporter.hpp>
#include <sunder/nif_converter.hpp>
#include <sunder/image_converter.hpp>
#include <sunder/bik_converter.hpp>
#include <sunder/kf_converter.hpp>
#include <cctype>
#include <algorithm>
#include <fstream>
#include <iostream>
#include <filesystem>
#include <sstream>
#include <map>
#include <set>
#include <vector>

namespace fs = std::filesystem;

namespace vivec {

namespace {
/** @brief Resolve an optional BSA argument against the active workspace. */
fs::path resolve_bsa_or_die(const CommandArgs& args, size_t optional_index, std::string& err);
} // namespace

/** @brief Build and write the reference-driven asset index for the working plugin. */
int cmd_index_assets(const CommandArgs& args) {
    auto& settings = get_settings();
    settings.load();
    const fs::path data_root = args.get_value("--data-files", settings.data_files_path);
    const fs::path plugin = args.size() > 0 ? resolve_plugin(args[0]) : default_plugin();
    if (data_root.empty() || plugin.empty()) {
        std::cerr << "Usage: vivec index-assets [plugin] --data-files <Data Files>\n";
        return 1;
    }
    AssetIndexer indexer;
    const AssetIndexResult result = indexer.build(plugin, data_root);
    if (!result.error.empty()) {
        std::cerr << "Asset index failed: " << result.error << "\n";
        return 1;
    }
    fs::path out = args.get_value("--output", settings.export_path);
    if (out.empty()) out = fs::path("./data_files");
    out /= settings.game_id.empty() ? "tes3" : settings.game_id;
    out /= plugin.filename();
    out /= "json";
    fs::create_directories(out);
    out /= (plugin.filename().string() + ".assets.json");
    if (!AssetIndexer::write_json(result, out)) {
        std::cerr << "Cannot write asset index: " << out << "\n";
        return 1;
    }
    std::cout << "Asset index written: " << out << "\n"
              << "  Records: " << result.records_scanned << "\n"
              << "  References: " << result.references_scanned << "\n"
              << "  Assets: " << result.assets.size() << "\n";
    return 0;
}


namespace {

/** @brief Return a stable human-readable asset category from a relative path. */
std::string asset_category_for_path(const fs::path& path) {
    std::string folder = path.begin() != path.end() ? path.begin()->string() : "";
    std::string ext = path.extension().string();
    for (char& c : folder) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));

    if (folder == "meshes" || ext == ".nif") return "Meshes";
    if (folder == "textures" || folder == "icons" || folder == "bookart" ||
        ext == ".dds" || ext == ".tga" || ext == ".bmp" || ext == ".png" ||
        ext == ".jpg" || ext == ".jpeg") return "Images";
    if (folder == "music") return "Music";
    if (folder == "sound" || folder == "sounds") return "Sound";
    if (ext == ".wav" || ext == ".mp3" || ext == ".ogg" || ext == ".flac") return "Audio";
    if (folder == "video" || ext == ".bik" || ext == ".avi" || ext == ".mp4" ||
        ext == ".ogv") return "Video";
    if (folder == "splash") return "Splash";
    if (folder == "fonts" || ext == ".fnt" || ext == ".tex" || ext == ".ttf") return "Fonts";
    if (ext == ".kf") return "Animations";
    return "Other";
}

/** @brief Normalize a Data Files-relative path for display and matching. */
std::string display_asset_path(std::string path) {
    for (char& c : path) if (c == '\\') c = '/';
    while (!path.empty() && path.front() == '/') path.erase(path.begin());
    return path;
}

/** @brief Increment folder/type statistics for one asset path. */
void count_asset_path(const std::string& path,
                      std::map<std::string, std::map<std::string, std::size_t>>& counts) {
    const fs::path p(display_asset_path(path));
    const std::string folder = p.begin() != p.end() ? p.begin()->string() : "<root>";
    counts[folder][asset_category_for_path(p)]++;
}

/** @brief Print the folder/type statistics collected by scan-assets. */
void print_asset_scan_counts(
    const std::map<std::string, std::map<std::string, std::size_t>>& counts) {
    std::size_t total = 0;
    for (const auto& [folder, types] : counts) {
        std::size_t folder_total = 0;
        for (const auto& [type, count] : types) folder_total += count;
        total += folder_total;
        std::cout << "  " << folder << "/  " << folder_total << " file(s)\n";
        for (const auto& [type, count] : types)
            std::cout << "      " << type << ": " << count << "\n";
    }
    std::cout << "  Total: " << total << " file(s)\n";
}

/** @brief Copy one loose asset directory while preserving its relative tree. */
std::pair<std::size_t, std::size_t> copy_loose_asset_folder(
    const fs::path& source, const fs::path& destination) {
    std::size_t copied = 0;
    std::size_t failed = 0;
    if (!fs::is_directory(source)) return {0, 0};
    for (const auto& entry : fs::recursive_directory_iterator(source)) {
        if (!entry.is_regular_file()) continue;
        const fs::path rel = fs::relative(entry.path(), source);
        const fs::path out = destination / rel;
        std::error_code ec;
        fs::create_directories(out.parent_path(), ec);
        if (ec) { ++failed; continue; }
        fs::copy_file(entry.path(), out, fs::copy_options::overwrite_existing, ec);
        if (ec) ++failed;
        else ++copied;
    }
    return {copied, failed};
}

/** @brief Copy matching BSA entries directly to an asset namespace, never raw/. */
std::pair<std::size_t, std::size_t> copy_bsa_folder_to_assets(
    const fs::path& bsa, const std::string& folder, const fs::path& destination) {
    const sunder::BSAInfo info = sunder::BSAScanner::scan(bsa.string());
    if (info.files.empty()) return {0, 0};
    std::size_t copied = 0;
    std::size_t failed = 0;
    std::string wanted = folder;
    for (char& c : wanted) { if (c == '\\') c = '/'; c = static_cast<char>(std::tolower(static_cast<unsigned char>(c))); }
    while (!wanted.empty() && wanted.back() == '/') wanted.pop_back();
    if (!wanted.empty() && wanted.back() != '/') wanted.push_back('/');
    for (const auto& entry : info.files) {
        const std::string rel = display_asset_path(entry.name);
        std::string low = rel;
        for (char& c : low) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (!wanted.empty() && low.rfind(wanted, 0) != 0) continue;
        std::string relative = rel;
        if (!wanted.empty()) relative = rel.substr(std::min(wanted.size(), rel.size()));
        while (!relative.empty() && relative.front() == '/') relative.erase(relative.begin());
        const fs::path out = destination / fs::path(relative);
        const auto data = sunder::BSAScanner::extract(bsa.string(), entry.name);
        if (data.empty() && entry.size != 0) { ++failed; continue; }
        std::error_code ec;
        fs::create_directories(out.parent_path(), ec);
        if (ec) { ++failed; continue; }
        std::ofstream file(out, std::ios::binary);
        if (!file) { ++failed; continue; }
        if (!data.empty()) file.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
        if (!file) ++failed;
        else ++copied;
    }
    return {copied, failed};
}

} // namespace

/** @brief Scan loose Data Files assets and/or a BSA without extracting or converting them. */
int cmd_scan_assets(const CommandArgs& args) {
    auto& settings = get_settings();
    settings.load();
    fs::path data_root = settings.data_files_path;
    if (args.has_flag("--data-files")) data_root = args.get_value("--data-files", "");
    if (data_root.empty() || !fs::is_directory(data_root)) {
        std::cerr << "Data Files directory not set or not found.\n"
                  << "Usage: vivec scan-assets [Optional.bsa] [--data-files <path>]\n";
        return 1;
    }

    fs::path requested;
    if (args.size() > 0 && !args[0].empty() && args[0][0] != '-') {
        requested = fs::path(args[0]);
        if (!fs::exists(requested)) requested = data_root / requested;
        if (!fs::is_regular_file(requested)) {
            std::cerr << "BSA not found: " << args[0] << "\n";
            return 1;
        }
    }

    std::cout << "=== Asset Scan ===\n";
    std::cout << "Data Files: " << fs::absolute(data_root) << "\n\n";

    if (requested.empty()) {
        std::map<std::string, std::map<std::string, std::size_t>> counts;
        std::size_t files = 0;
        std::error_code ec;
        for (const auto& entry : fs::recursive_directory_iterator(data_root, ec)) {
            if (ec) break;
            if (!entry.is_regular_file(ec) || ec) continue;
            const auto rel = fs::relative(entry.path(), data_root, ec);
            if (ec) continue;
            const std::string rels = display_asset_path(rel.generic_string());
            const std::string ext = entry.path().extension().string();
            std::string lower_ext = ext;
            for (char& c : lower_ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            // Data Files archives/plugins are not loose assets.
            if (lower_ext == ".bsa" || lower_ext == ".esm" || lower_ext == ".esp") continue;
            count_asset_path(rels, counts);
            ++files;
        }
        std::cout << "Loose assets: " << files << "\n";
        print_asset_scan_counts(counts);
        std::cout << "\nBSA archives discovered:\n";
        std::error_code scan_ec;
        std::vector<fs::path> bsas;
        for (const auto& entry : fs::directory_iterator(data_root, scan_ec)) {
            if (scan_ec) break;
            if (!entry.is_regular_file(scan_ec) || scan_ec) continue;
            std::string ext = entry.path().extension().string();
            for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (ext == ".bsa") bsas.push_back(entry.path());
        }
        std::sort(bsas.begin(), bsas.end());
        for (const auto& bsa : bsas) {
            const auto info = sunder::BSAScanner::scan(bsa.string());
            if (info.files.empty()) {
                std::cout << "  " << bsa.filename().string() << ": unreadable";
                if (!info.error.empty()) std::cout << " (" << info.error << ")";
                std::cout << "\n";
                continue;
            }
            std::map<std::string, std::map<std::string, std::size_t>> bsa_counts;
            for (const auto& file : info.files) count_asset_path(file.name, bsa_counts);
            std::cout << "\n[" << bsa.filename().string() << "] " << info.files.size() << " archive entries\n";
            print_asset_scan_counts(bsa_counts);
        }
        return 0;
    }

    const auto info = sunder::BSAScanner::scan(requested.string());
    if (info.files.empty()) {
        std::cerr << "Unable to scan BSA: " << requested << "\n" << info.error << "\n";
        return 1;
    }
    std::map<std::string, std::map<std::string, std::size_t>> counts;
    for (const auto& file : info.files) count_asset_path(file.name, counts);
    std::cout << "BSA: " << requested.filename().string() << "\n";
    std::cout << "Archive entries: " << info.files.size() << "\n";
    print_asset_scan_counts(counts);
    return 0;
}

// ─── Export BSA ──────────────────────────────────────────────────

int cmd_export_bsa(const CommandArgs& args) {
    // Workspace-aware: export-bsa [Optional.bsa] [output]
    // Prefer: vivec extract-all / extract-meshes (no paths needed).
    auto& settings = get_settings();
    settings.load();
    std::string game_id = args.get_value("--game", settings.game_id.empty() ? "tes3" : settings.game_id);

    fs::path bsa_path;
    std::string output_root;
    size_t idx = 0;

    if (args.size() == 0) {
        bsa_path = default_bsa();
    } else {
        size_t consumed = 0;
        bsa_path = join_path_args(args.args, 0, consumed, true);
        if (bsa_path.empty()) {
            // treat first token as BSA name under data_files_path
            bsa_path = default_bsa(args[0]);
            consumed = bsa_path.empty() ? 0 : 1;
        }
        idx = consumed;
        if (idx < args.size())
            output_root = args[idx];
    }

    if (bsa_path.empty()) {
        std::cerr << "Usage: export-bsa [Optional.bsa] [output]\n"
                  << "  Uses data_files_path + working_plugin when BSA omitted.\n"
                  << "  Tip:  vivec extract-all\n"
                  << "        vivec extract-meshes\n";
        if (settings.data_files_path.empty())
            std::cerr << "No data_files_path set. Run: vivec use \"/path/to/Data Files\"\n";
        return 1;
    }

    if (output_root.empty()) {
        output_root = get_bsa_root(game_id, bsa_path.filename().string());
    }

    std::cout << "Exporting BSA: " << bsa_path << "\n";
    std::cout << "  Output: " << output_root << "\n";
    std::cout << "  Game: " << game_id << "\n";

    sunder::BSAInfo info = sunder::BSAScanner::scan(bsa_path.string());
    if (info.files.empty()) {
        std::cerr << "Failed to read BSA or no files found: " << bsa_path << "\n";
        if (!info.error.empty()) std::cerr << "  " << info.error << "\n";
        return 1;
    }

    std::cout << "  Files in BSA: " << info.files.size() << "\n";

    size_t extracted = 0;
    size_t total = info.files.size();
    size_t meshes = 0, textures = 0, videos = 0, audio = 0, others = 0;

    for (size_t i = 0; i < total; ++i) {
        const auto& file = info.files[i];
        if (i % 100 == 0)
            std::cout << "  Progress: " << i << "/" << total << "\r" << std::flush;

        auto data = sunder::BSAScanner::extract(bsa_path.string(), file.name);
        if (data.empty()) continue;

        std::string ext = fs::path(file.name).extension().string();
        for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));

        std::string rel = file.name;
        for (char& c : rel) if (c == '\\') c = '/';
        fs::path out_path = fs::path(output_root) / "raw" / rel;
        fs::create_directories(out_path.parent_path());

        std::ofstream out(out_path, std::ios::binary);
        out.write(reinterpret_cast<const char*>(data.data()),
                  static_cast<std::streamsize>(data.size()));
        extracted++;

        if (ext == ".nif" || ext == ".kf") meshes++;
        else if (ext == ".dds" || ext == ".tga" || ext == ".bmp" || ext == ".png" || ext == ".jpg") textures++;
        else if (ext == ".bik" || ext == ".avi" || ext == ".mp4") videos++;
        else if (ext == ".wav" || ext == ".mp3" || ext == ".ogg") audio++;
        else others++;
    }

    std::cout << "\n\nBSA exported.\n";
    std::cout << "  Total files: " << total << "\n";
    std::cout << "  Extracted: " << extracted << "\n";
    std::cout << "    Meshes: " << meshes << "\n";
    std::cout << "    Textures: " << textures << "\n";
    std::cout << "    Videos: " << videos << "\n";
    std::cout << "    Audio: " << audio << "\n";
    std::cout << "    Others: " << others << "\n";
    return 0;
}

// ─── Convert NIF ─────────────────────────────────────────────────

int cmd_convert_nif(const CommandArgs& args) {
    if (args.size() < 2) {
        std::cerr << "Usage: convert-nif <nif> <output>\n";
        return 1;
    }
    
    std::string nif_path = args[0];
    std::string output_path = args[1];
    
    std::cout << "Converting NIF: " << nif_path << "\n";
    std::cout << "  Output: " << output_path << "\n";
    
    sunder::NIFConverter converter;
    {
        // Resolve materials to lowercase textures/*.png under the working BSA export tree
        auto& settings = get_settings();
        const std::string game_id = settings.game_id.empty() ? "tes3" : settings.game_id;
        fs::path bsa_p = default_bsa();
        if (!bsa_p.empty()) {
            fs::path root = get_bsa_root(game_id, bsa_p.filename().string());
            converter.set_texture_search_paths({
                (root / "textures").string(),
                (root / "raw" / "textures").string(),
            });
        }
    }
    bool success = converter.to_gltf(nif_path, output_path);
    
    if (success) {
        std::cout << "✅ NIF converted successfully!\n";
        return 0;
    } else {
        std::cerr << "❌ Failed to convert NIF: " << converter.last_error() << "\n";
        return 1;
    }
}

// ─── Convert NIF Batch ───────────────────────────────────────────
// Default: <export>/<game>/data_files/<BSA>/raw/meshes → …/<BSA>/meshes (mirror tree)

static fs::path map_raw_mesh_to_converted(const fs::path& nif_path) {
    // Turn .../raw/meshes/a/b.nif  into  .../meshes/a/b.gltf
    std::string s = nif_path.generic_string();
    auto pos = s.find("/raw/meshes/");
    if (pos == std::string::npos)
        pos = s.find("\\raw\\meshes\\");
    if (pos != std::string::npos) {
        std::string out = s;
        // replace only the /raw/meshes/ segment with /meshes/
        if (s.find("/raw/meshes/") != std::string::npos)
            out.replace(pos, std::string("/raw/meshes/").size(), "/meshes/");
        else
            out.replace(pos, std::string("\\raw\\meshes\\").size(), "/meshes/");
        fs::path p(out);
        p.replace_extension(".gltf");
        return p;
    }
    // .../raw/foo.nif → .../meshes/foo.gltf (if under raw but not meshes)
    pos = s.find("/raw/");
    if (pos == std::string::npos)
        pos = s.find("\\raw\\");
    if (pos != std::string::npos) {
        std::string out = s;
        if (s.find("/raw/") != std::string::npos)
            out.replace(pos, std::string("/raw/").size(), "/meshes/");
        else
            out.replace(pos, std::string("\\raw\\").size(), "/meshes/");
        fs::path p(out);
        p.replace_extension(".gltf");
        return p;
    }
    return {};
}

static std::string normalized_asset_key(std::string path) {
    for (char& c : path) {
        if (c == '\\') c = '/';
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    while (path.rfind("./", 0) == 0) path.erase(0, 2);
    return path;
}

static fs::path find_child_directory(const fs::path& parent, const std::string& wanted_name) {
    std::error_code ec;
    std::string wanted = normalized_asset_key(wanted_name);
    for (const auto& entry : fs::directory_iterator(parent, ec)) {
        if (ec) break;
        if (!entry.is_directory(ec)) continue;
        if (normalized_asset_key(entry.path().filename().string()) == wanted)
            return entry.path();
    }
    return {};
}

static int convert_nif_batch_from_bsa(const fs::path& bsa,
                                      const fs::path& data_root,
                                      const fs::path& custom_output,
                                      bool recursive,
                                      const std::string& game_id) {
    const sunder::BSAInfo archive = sunder::BSAScanner::scan(bsa.string());
    if (archive.files.empty()) {
        std::cerr << "BSA is empty or unreadable: " << bsa << "\n";
        if (!archive.error.empty()) std::cerr << "  " << archive.error << "\n";
        return 1;
    }

    const fs::path archive_root = get_bsa_root(game_id, bsa.filename().string());
    const fs::path output_root = custom_output.empty() ? archive_root : custom_output;
    const fs::path data_meshes = find_child_directory(data_root, "Meshes");
    const fs::path data_anim = find_child_directory(data_root, "Anim");
    std::set<std::string> bsa_keys;
    size_t bsa_assets = 0;
    size_t loose_assets = 0;
    size_t converted = 0;
    size_t failed = 0;
    size_t shadowed_loose = 0;

    std::cout << "Resolved BSA: " << bsa << "\n"
              << "Loose fallback: " << data_root << " (Meshes, Anim)\n"
              << "Output: " << output_root << "/meshes\n";

    sunder::NIFConverter nif_converter;
    sunder::KFConverter kf_converter;
    const fs::path texture_root = archive_root / "textures";
    const fs::path raw_texture_root = archive_root / "raw" / "textures";
    nif_converter.set_texture_search_paths({texture_root.string(), raw_texture_root.string(),
                                             (data_root / "Textures").string()});

    auto convert = [&](const std::vector<uint8_t>& bytes,
                       const std::string& display_path,
                       const std::string& asset_key) -> bool {
        fs::path relative(display_path);
        for (const auto& component : relative) {
            std::string value = component.string();
            if (value == "." || value == "..") return false;
        }
        const bool is_kf = normalized_asset_key(relative.extension().string()) == ".kf";
        fs::path output = output_root / relative;
        if (is_kf) output.replace_extension(".anim.gltf");
        else output.replace_extension(".gltf");
        std::error_code ec;
        fs::create_directories(output.parent_path(), ec);
        if (ec) {
            std::cerr << "Cannot create output directory for " << display_path << ": " << ec.message() << "\n";
            return false;
        }
        bool ok = false;
        if (is_kf) {
            ok = kf_converter.convert_to_file(bytes, output.string());
            if (!ok) std::cerr << "KF failed " << display_path << ": " << kf_converter.last_error() << "\n";
        } else {
            sunder::NIFInfo info;
            if (nif_converter.parse(bytes, info) && nif_converter.to_gltf(info, output.string())) {
                ok = true;
            } else {
                std::cerr << "NIF failed " << display_path << ": " << nif_converter.last_error() << "\n";
            }
        }
        if (ok) {
            ++converted;
            std::cout << "  OK " << asset_key << " -> " << output << "\n";
        }
        return ok;
    };

    // Convert BSA entries first and keep their normalized paths to suppress
    // loose-file duplicates, regardless of path case or slash style.
    for (const auto& entry : archive.files) {
        std::string display = entry.name;
        std::replace(display.begin(), display.end(), '\\', '/');
        std::string key = normalized_asset_key(display);
        const std::string ext = normalized_asset_key(fs::path(display).extension().string());
        if (ext != ".nif" && ext != ".kf") continue;
        if (key.rfind("meshes/", 0) != 0 && key.rfind("anim/", 0) != 0)
            display = "meshes/" + display, key = "meshes/" + key;
        if (!recursive) {
            const std::string relative = key.rfind("meshes/", 0) == 0 ? key.substr(7) : key.substr(5);
            if (relative.find('/') != std::string::npos) continue;
        }
        if (!bsa_keys.insert(key).second) continue;
        const auto bytes = sunder::BSAScanner::extract(bsa.string(), entry.name);
        if (bytes.empty() && entry.size != 0) {
            ++failed;
            std::cerr << "Could not read BSA entry " << entry.name << "\n";
            continue;
        }
        ++bsa_assets;
        if (!convert(bytes, display, key)) ++failed;
    }

    auto process_loose_tree = [&](const fs::path& folder, const std::string& asset_prefix) {
        if (folder.empty() || !fs::is_directory(folder)) return;
        auto process_file = [&](const fs::directory_entry& entry) {
            if (!entry.is_regular_file()) return;
            const std::string ext = normalized_asset_key(entry.path().extension().string());
            if (ext != ".nif" && ext != ".kf") return;
            const fs::path relative = fs::relative(entry.path(), folder);
            if (!recursive && relative.has_parent_path()) return;
            const std::string rel = relative.generic_string();
            const std::string key = normalized_asset_key(asset_prefix + "/" + rel);
            if (bsa_keys.contains(key)) {
                ++shadowed_loose;
                return;
            }
            std::ifstream input(entry.path(), std::ios::binary);
            if (!input) { ++failed; return; }
            std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(input)), {});
            ++loose_assets;
            if (!convert(bytes, asset_prefix + "/" + rel, key)) ++failed;
        };
        std::error_code ec;
        if (recursive) {
            for (const auto& entry : fs::recursive_directory_iterator(folder, ec)) {
                if (ec) break;
                process_file(entry);
            }
        } else {
            for (const auto& entry : fs::directory_iterator(folder, ec)) {
                if (ec) break;
                process_file(entry);
            }
        }
    };

    process_loose_tree(data_meshes, "meshes");
    process_loose_tree(data_anim, "anim");

    std::cout << "Converted " << converted << " asset(s) (BSA=" << bsa_assets
              << ", loose=" << loose_assets << ", loose shadowed=" << shadowed_loose
              << ", failed=" << failed << ")\n";
    return failed ? 1 : 0;
}

int cmd_convert_nif_batch(const CommandArgs& args) {
    auto& settings = get_settings();
    settings.load();
    const std::string game_id = settings.game_id.empty() ? "tes3" : settings.game_id;

    // Allow direct archive audits/conversion for games whose plugin-to-BSA
    // ownership rules differ from TES3. The caller supplies game identity for
    // output organization; Sunder still detects and decodes the archive itself.
    if (args.has_flag("--bsa")) {
        const fs::path bsa = args.get_value("--bsa", "");
        if (bsa.empty() || !fs::is_regular_file(bsa)) {
            std::cerr << "BSA file not found. Usage: convert-nif-batch --bsa <archive.bsa>"
                         " [--game tes4|fo3|fnv] [--data-files <path>] [--output <dir>]"
                         " [--no-recursive]\n";
            return 1;
        }
        const fs::path data_root = args.has_flag("--data-files")
            ? fs::path(args.get_value("--data-files", ""))
            : fs::path(settings.data_files_path);
        return convert_nif_batch_from_bsa(bsa, data_root,
                                           args.get_value("--output", ""),
                                           !args.has_flag("--no-recursive"),
                                           args.get_value("--game", game_id));
    }

    std::string input_dir = args.get_value("--input", "");
    if (input_dir.empty() && args.size() == 0) {
        const fs::path bsa = default_bsa();
        if (bsa.empty()) {
            std::cerr << "No BSA for the working plugin. Set a workspace plugin or pass --input.\n";
            return 1;
        }
        return convert_nif_batch_from_bsa(bsa, settings.data_files_path,
                                           args.get_value("--output", ""),
                                           !args.has_flag("--no-recursive"), game_id);
    }

    // Explicit --input or positional input keeps the extracted-directory workflow.
    fs::path default_input;
    {
        fs::path bsa = default_bsa();
        if (!bsa.empty()) {
            std::cout << "Resolved BSA: " << bsa << "\n";
            default_input = fs::path(get_bsa_root(game_id, bsa.filename().string())) / "raw" / "meshes";
        }
    }

    std::string output_dir = args.get_value("--output", ""); // empty = mirror beside raw/
    bool recursive = args.has_flag("--recursive") || args.size() == 0 || !args.has_flag("--no-recursive");
    // positional: convert-nif-batch [input_dir]
    if (input_dir.empty() && args.size() >= 1 && args[0][0] != '-')
        input_dir = args[0];
    if (input_dir.empty())
        input_dir = default_input.string();

    fs::path input_path(input_dir);
    if (input_dir.empty() || !fs::exists(input_path) || !fs::is_directory(input_path)) {
        std::cerr << "Mesh input not found: " << (input_dir.empty() ? "(unset)" : input_dir) << "\n"
                  << "  Tip: vivec extract-meshes\n"
                  << "       vivec convert-nif-batch\n"
                  << "  Optional: convert-nif-batch [--input dir] [--output dir]\n"
                  << "            convert-nif-batch --bsa <archive.bsa> [--game tes4|fo3|fnv]\n";
        if (settings.data_files_path.empty())
            std::cerr << "No data_files_path. Run: vivec use \"/path/to/Data Files\"\n";
        return 1;
    }

    std::vector<fs::path> nif_files;
    if (recursive) {
        for (const auto& entry : fs::recursive_directory_iterator(input_path)) {
            if (!entry.is_regular_file()) continue;
            auto ext = entry.path().extension().string();
            for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (ext == ".nif") nif_files.push_back(entry.path());
        }
    } else {
        for (const auto& entry : fs::directory_iterator(input_path)) {
            if (!entry.is_regular_file()) continue;
            auto ext = entry.path().extension().string();
            for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (ext == ".nif") nif_files.push_back(entry.path());
        }
    }

    if (nif_files.empty()) {
        std::cout << "No NIF files found in " << input_path << "\n";
        return 0;
    }

    std::cout << "Found " << nif_files.size() << " NIF file(s)\n";
    std::cout << "Input:  " << fs::absolute(input_path) << "\n";
    if (!output_dir.empty())
        std::cout << "Output: " << output_dir << " (flat/custom)\n";
    else
        std::cout << "Output: <bsa>/meshes/... (mirrors raw/meshes/...)\n";

    sunder::NIFConverter converter;
    {
        fs::path bsa_p = default_bsa();
        if (!bsa_p.empty()) {
            fs::path root = get_bsa_root(game_id, bsa_p.filename().string());
            converter.set_texture_search_paths({
                (root / "textures").string(),
                (root / "raw" / "textures").string(),
            });
        }
    }
    size_t converted = 0, failed = 0;
    const size_t total = nif_files.size();

    for (size_t i = 0; i < total; ++i) {
        const auto& nif = nif_files[i];
        fs::path out;
        if (!output_dir.empty()) {
            // Custom output root: preserve path relative to input_dir
            fs::path rel = fs::relative(nif, input_path);
            out = fs::path(output_dir) / rel;
            out.replace_extension(".gltf");
        } else {
            out = map_raw_mesh_to_converted(nif);
            if (out.empty()) {
                // Fallback: sibling meshes/ next to input folder
                fs::path rel = fs::relative(nif, input_path);
                fs::path base = input_path;
                // if input ends with raw/meshes, go up to bsa root then meshes
                if (base.filename() == "meshes" && base.parent_path().filename() == "raw")
                    base = base.parent_path().parent_path() / "meshes";
                else
                    base = base.parent_path() / "meshes";
                out = base / rel;
                out.replace_extension(".gltf");
            }
        }

        std::error_code ec;
        fs::create_directories(out.parent_path(), ec);

        std::cout << "  [" << (i + 1) << "/" << total << "] " << nif.filename().string() << " ... ";
        std::cout.flush();

        if (converter.to_gltf(nif.string(), out.string())) {
            std::cout << "OK → " << out << "\n";
            converted++;
        } else {
            std::cout << "FAILED (" << converter.last_error() << ")\n";
            failed++;
        }
    }

    std::cout << "\nConverted: " << converted << "  Failed: " << failed << "\n";
    return failed > 0 ? 1 : 0;
}

// ─── Convert Textures ───────────────────────────────────────────

// Default: <export>/<game>/data_files/<BSA>/raw/textures → …/<BSA>/textures
static fs::path map_raw_texture_to_converted(const fs::path& tex_path) {
    std::string s = tex_path.generic_string();
    auto pos = s.find("/raw/textures/");
    if (pos == std::string::npos)
        pos = s.find("\\raw\\textures\\");
    if (pos != std::string::npos) {
        std::string out = s;
        if (s.find("/raw/textures/") != std::string::npos)
            out.replace(pos, std::string("/raw/textures/").size(), "/textures/");
        else
            out.replace(pos, std::string("\\raw\\textures\\").size(), "/textures/");
        fs::path p(out);
        auto ext = p.extension().string();
        for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (ext == ".dds" || ext == ".tga" || ext == ".bmp")
            p.replace_extension(".png");
        return p;
    }
    return {};
}

int cmd_convert_textures(const CommandArgs& args) {
    auto& settings = get_settings();
    settings.load();
    const std::string game_id = settings.game_id.empty() ? "tes3" : settings.game_id;

    // Workspace default: working BSA raw/textures → sibling textures/
    fs::path default_input;
    fs::path bsa = default_bsa();
    if (!bsa.empty()) {
        std::cout << "Resolved BSA: " << bsa << "\n";
        default_input = fs::path(get_bsa_root(game_id, bsa.filename().string())) / "raw" / "textures";
    }

    std::string input_dir = args.get_value("--input", "");
    std::string output_dir = args.get_value("--output", "");
    if (input_dir.empty() && args.size() >= 1 && !args[0].empty() && args[0][0] != '-')
        input_dir = args[0];
    if (output_dir.empty() && args.size() >= 2 && args[1][0] != '-')
        output_dir = args[1];
    if (input_dir.empty())
        input_dir = default_input.string();

    if (input_dir.empty() || !fs::exists(input_dir) || !fs::is_directory(input_dir)) {
        std::cerr << "Texture input not found: " << (input_dir.empty() ? "(unset)" : input_dir) << "\n"
                  << "  Tip: vivec extract-textures\n"
                  << "       vivec convert-textures\n"
                  << "  Optional: convert-textures [--input dir] [--output dir]\n";
        if (settings.data_files_path.empty())
            std::cerr << "No data_files_path. Run: vivec use \"/path/to/Data Files\"\n";
        else if (settings.working_plugin.empty() && bsa.empty())
            std::cerr << "No working plugin/BSA. Run: vivec use Morrowind.esm\n";
        return 1;
    }

    fs::path input_path(input_dir);
    std::cout << "Input:  " << fs::absolute(input_path) << "\n";
    if (!output_dir.empty())
        std::cout << "Output: " << output_dir << "\n";
    else
        std::cout << "Output: <bsa>/textures/... (mirrors raw/textures/...)\n";

    sunder::ImageConverter converter;
    size_t converted = 0, failed = 0, skipped = 0;
    const std::vector<std::string> exts = {".dds", ".tga", ".bmp", ".png", ".jpg", ".jpeg"};

    for (const auto& entry : fs::recursive_directory_iterator(input_path)) {
        if (!entry.is_regular_file()) continue;
        auto ext = entry.path().extension().string();
        for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        bool ok_ext = false;
        for (const auto& e : exts) if (ext == e) { ok_ext = true; break; }
        if (!ok_ext) continue;

        fs::path out;
        if (!output_dir.empty()) {
            fs::path rel = fs::relative(entry.path(), input_path);
            out = fs::path(output_dir) / rel;
            if (ext == ".dds" || ext == ".tga" || ext == ".bmp")
                out.replace_extension(".png");
        } else {
            out = map_raw_texture_to_converted(entry.path());
            if (out.empty()) {
                fs::path rel = fs::relative(entry.path(), input_path);
                fs::path base = input_path;
                if (base.filename() == "textures" && base.parent_path().filename() == "raw")
                    base = base.parent_path().parent_path() / "textures";
                else
                    base = base.parent_path() / "textures";
                out = base / rel;
                if (ext == ".dds" || ext == ".tga" || ext == ".bmp")
                    out.replace_extension(".png");
            }
        }

        // PNG already under output: skip re-encode
        if (ext == ".png" || ext == ".jpg" || ext == ".jpeg") {
            if (out == entry.path()) { ++skipped; continue; }
        }

        std::error_code ec;
        fs::create_directories(out.parent_path(), ec);
        if (converter.convert(entry.path().string(), out.string())) {
            ++converted;
        } else {
            ++failed;
            std::cerr << "  FAIL " << entry.path().filename().string() << "\n";
        }
    }

    std::cout << "Converted: " << converted;
    if (failed) std::cout << "  Failed: " << failed;
    if (skipped) std::cout << "  Skipped: " << skipped;
    std::cout << "\n";
    return failed > 0 ? 1 : 0;
}

// ─── Convert Video ──────────────────────────────────────────────

int cmd_convert_video(const CommandArgs& args) {
    // Single file: convert-video <video> <output> [--format ogv|mp4]
    // No args: same as convert-videos (batch from Data Files/Video)
    if (args.size() == 0)
        return cmd_convert_videos(args);

    if (args.size() < 2) {
        std::cerr << "Usage: convert-video <video> <output> [--format <ogv|mp4>]\n"
                  << "   or: convert-video          (batch from Data Files/Video)\n";
        return 1;
    }

    std::string video_path = args[0];
    std::string output_path = args[1];
    std::string format = args.get_value("--format", "ogv");

    std::cout << "Converting video: " << video_path << "\n";
    std::cout << "  Output: " << output_path << "\n";
    std::cout << "  Format: " << format << "\n";

    sunder::BikConverter converter;
    if (!converter.is_available()) {
        std::cerr << "FFmpeg not available. Set SUNDER_FFMPEG or install ffmpeg.\n";
        return 1;
    }

    sunder::VideoFormat fmt = sunder::VideoFormat::OGV;
    if (format == "mp4") fmt = sunder::VideoFormat::MP4;
    else if (format == "webm") fmt = sunder::VideoFormat::WEBM;

    if (converter.convert(video_path, output_path, fmt)) {
        std::cout << "Video converted successfully.\n";
        return 0;
    }
    std::cerr << "Failed to convert video\n";
    return 1;
}

int cmd_convert_videos(const CommandArgs& args) {
    auto& settings = get_settings();
    settings.load();
    const std::string game_id = settings.game_id.empty() ? "tes3" : settings.game_id;

    fs::path video_path;
    if (args.size() >= 1 && !args[0].empty() && args[0][0] != '-') {
        video_path = args[0];
    } else {
        if (settings.data_files_path.empty()) {
            std::cerr << "No data_files_path set. Run: vivec use \"/path/to/Data Files\"\n";
            return 1;
        }
        video_path = fs::path(settings.data_files_path) / "Video";
    }

    if (!fs::exists(video_path)) {
        std::cerr << "Video directory not found: " << video_path << "\n";
        return 1;
    }

    std::string out = args.get_value("--output", "");
    if (out.empty())
        out = get_assets_path(game_id, "video");
    fs::create_directories(out);

    sunder::BikConverter converter;
    if (!converter.is_available()) {
        std::cerr << "FFmpeg not available. Set SUNDER_FFMPEG or install ffmpeg.\n";
        return 1;
    }

    size_t converted = 0, failed = 0;
    for (const auto& entry : fs::recursive_directory_iterator(video_path)) {
        if (!entry.is_regular_file()) continue;
        if (!sunder::BikConverter::is_bik_file(entry.path().string()) &&
            !sunder::BikConverter::is_video_file(entry.path().string()))
            continue;
        fs::path rel = fs::relative(entry.path(), video_path);
        fs::path out_path = fs::path(out) / rel;
        out_path.replace_extension(".ogv");
        std::error_code ec;
        fs::create_directories(out_path.parent_path(), ec);
        std::cout << "  " << entry.path().filename().string() << " ... ";
        std::cout.flush();
        if (converter.convert_to_ogv(entry.path().string(), out_path.string())) {
            std::cout << "OK\n";
            ++converted;
        } else {
            std::cout << "FAILED\n";
            ++failed;
        }
    }
    std::cout << "Converted " << converted << " video(s) to " << out;
    if (failed) std::cout << " (" << failed << " failed)";
    std::cout << "\n";
    return failed && !converted ? 1 : 0;
}

int cmd_convert_splash(const CommandArgs& args) {
    auto& settings = get_settings();
    settings.load();
    const std::string game_id = settings.game_id.empty() ? "tes3" : settings.game_id;

    fs::path splash_path;
    if (args.size() >= 1 && !args[0].empty() && args[0][0] != '-') {
        splash_path = args[0];
    } else {
        if (settings.data_files_path.empty()) {
            std::cerr << "No data_files_path set. Run: vivec use \"/path/to/Data Files\"\n";
            return 1;
        }
        splash_path = fs::path(settings.data_files_path) / "Splash";
    }

    if (!fs::exists(splash_path)) {
        std::cerr << "Splash directory not found: " << splash_path << "\n";
        return 1;
    }

    std::string out = args.get_value("--output", "");
    if (out.empty())
        out = get_assets_path(game_id, "splash");
    fs::create_directories(out);

    sunder::ImageConverter converter;
    size_t converted = 0, failed = 0;
    for (const auto& entry : fs::recursive_directory_iterator(splash_path)) {
        if (!entry.is_regular_file()) continue;
        std::string ext = entry.path().extension().string();
        for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (ext != ".tga" && ext != ".dds" && ext != ".bmp" && ext != ".png") continue;

        fs::path rel = fs::relative(entry.path(), splash_path);
        fs::path out_path = fs::path(out) / rel;
        out_path.replace_extension(".png");
        std::error_code ec;
        fs::create_directories(out_path.parent_path(), ec);

        std::cout << "  " << entry.path().filename().string() << " ... ";
        std::cout.flush();
        if (converter.convert_to_png(entry.path().string(), out_path.string(), false)) {
            std::cout << "OK\n";
            ++converted;
        } else {
            std::cout << "FAILED\n";
            ++failed;
        }
    }
    std::cout << "Converted " << converted << " splash screen(s) to " << out;
    if (failed) std::cout << " (" << failed << " failed)";
    std::cout << "\n";
    return failed && !converted ? 1 : 0;
}

int cmd_copy_music(const CommandArgs& args) {
    auto& settings = get_settings();
    settings.load();
    const std::string game_id = settings.game_id.empty() ? "tes3" : settings.game_id;

    fs::path music_path;
    if (args.size() >= 1 && !args[0].empty() && args[0][0] != '-') {
        music_path = args[0];
    } else {
        if (settings.data_files_path.empty()) {
            std::cerr << "No data_files_path set. Run: vivec use \"/path/to/Data Files\"\n";
            return 1;
        }
        music_path = fs::path(settings.data_files_path) / "Music";
    }

    if (!fs::exists(music_path)) {
        std::cerr << "Music directory not found: " << music_path << "\n";
        return 1;
    }

    std::string out = args.get_value("--output", "");
    if (out.empty())
        out = get_assets_path(game_id, "music");
    fs::create_directories(out);

    size_t copied = 0, failed = 0;
    for (const auto& entry : fs::recursive_directory_iterator(music_path)) {
        if (!entry.is_regular_file()) continue;
        std::string ext = entry.path().extension().string();
        for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (ext != ".mp3" && ext != ".wav" && ext != ".ogg") continue;

        fs::path rel = fs::relative(entry.path(), music_path);
        fs::path out_path = fs::path(out) / rel;
        std::error_code ec;
        fs::create_directories(out_path.parent_path(), ec);
        fs::copy_file(entry.path(), out_path, fs::copy_options::overwrite_existing, ec);
        if (ec) {
            ++failed;
            continue;
        }
        ++copied;
    }
    std::cout << "Copied " << copied << " music file(s) to " << out;
    if (failed) std::cout << " (" << failed << " failed)";
    std::cout << "\n";
    return failed && !copied ? 1 : 0;
}



/** @brief Copy loose Data Files/Sound assets without converting them. */
int cmd_copy_sound(const CommandArgs& args) {
    auto& settings = get_settings();
    settings.load();
    const std::string game_id = settings.game_id.empty() ? "tes3" : settings.game_id;
    fs::path source = settings.data_files_path.empty() ? fs::path{} : fs::path(settings.data_files_path) / "Sound";
    if (args.size() > 0 && !args[0].empty() && args[0][0] != '-') source = args[0];
    if (!fs::is_directory(source)) {
        std::cerr << "Sound directory not found: " << source << "\n";
        return 1;
    }
    fs::path output = args.get_value("--output", "");
    if (output.empty()) output = get_assets_path(game_id, "sound");
    const auto [copied, failed] = copy_loose_asset_folder(source, output);
    std::cout << "Copied " << copied << " sound file(s) to " << output;
    if (failed) std::cout << " (" << failed << " failed)";
    std::cout << "\n";
    return failed && !copied ? 1 : 0;
}

/** @brief Copy Sound entries from a BSA directly to the converted asset tree. */
int cmd_get_sound(const CommandArgs& args) {
    auto& settings = get_settings();
    settings.load();
    const std::string game_id = settings.game_id.empty() ? "tes3" : settings.game_id;
    const fs::path data_root = args.has_flag("--data-files")
        ? fs::path(args.get_value("--data-files", ""))
        : fs::path(settings.data_files_path);
    fs::path bsa;
    if (args.size() > 0 && !args[0].empty() && args[0][0] != '-') {
        bsa = default_bsa(args[0]);
    } else if (args.has_flag("--data-files") && !data_root.empty() && !settings.working_plugin.empty()) {
        bsa = get_matching_bsa_path(data_root / settings.working_plugin);
    } else {
        bsa = default_bsa();
    }
    if (!fs::is_regular_file(bsa)) {
        std::cerr << "BSA not found. Usage: get-sound [Optional.bsa]\n";
        return 1;
    }
    std::cout << "BSA: " << bsa << "\n";
    const fs::path output = args.get_value("--output", get_bsa_root(game_id, bsa.filename().string()) + "/sound");
    const auto [copied, failed] = copy_bsa_folder_to_assets(bsa, "sound", output);
    std::cout << "Copied " << copied << " BSA sound file(s) from " << bsa.filename().string()
              << " to " << output;
    if (failed) std::cout << " (" << failed << " failed)";
    std::cout << "\n";
    if (copied == 0) std::cout << "No Sound/ entries were present in this BSA.\n";
    return failed && !copied ? 1 : 0;
}

/** @brief Copy all loose Music and Sound assets from a TES3 Data Files directory. */
int cmd_get_audio(const CommandArgs& args) {
    auto& settings = get_settings();
    settings.load();
    const std::string game_id = settings.game_id.empty() ? "tes3" : settings.game_id;
    const fs::path root = args.has_flag("--data-files")
        ? fs::path(args.get_value("--data-files", ""))
        : fs::path(settings.data_files_path);
    if (root.empty() || !fs::is_directory(root)) {
        std::cerr << "Data Files directory not set or not found.\n";
        return 1;
    }
    fs::path output = args.get_value("--output", (fs::path(get_data_files_root(game_id))).string());
    std::size_t copied = 0, failed = 0;
    for (const std::string folder : {"Music", "Sound"}) {
        const fs::path source = root / folder;
        const fs::path destination = output / (folder == "Music" ? "music" : "sound");
        const auto [c, f] = copy_loose_asset_folder(source, destination);
        copied += c; failed += f;
        if (!fs::is_directory(source))
            std::cout << "  " << folder << ": not present\n";
        else
            std::cout << "  " << folder << ": " << c << " copied\n";
    }
    std::cout << "Copied " << copied << " audio file(s) to " << output;
    if (failed) std::cout << " (" << failed << " failed)";
    std::cout << "\n";
    return failed && !copied ? 1 : 0;
}

int cmd_convert_auto(const CommandArgs& args) {
    if (args.size() < 2) {
        std::cerr << "Usage: convert <input> <output>\n";
        std::cerr << "  Supports: .nif, .dds, .tga, .bik, .wav\n";
        return 1;
    }
    
    std::string input = args[0];
    std::string output = args[1];
    
    if (!fs::exists(input)) {
        std::cerr << "Input file not found: " << input << "\n";
        return 1;
    }
    
    std::string ext = fs::path(input).extension().string();
    for (char& c : ext) c = std::tolower(static_cast<unsigned char>(c));
    
    if (ext == ".nif") {
        return cmd_convert_nif(args);
    } else if (ext == ".dds" || ext == ".tga") {
        sunder::ImageConverter converter;
        if (converter.convert_to_png(input, output, false)) {
            std::cout << "✅ Converted to: " << output << "\n";
            return 0;
        } else {
            std::cerr << "❌ Failed to convert: " << converter.last_error() << "\n";
            return 1;
        }
    } else if (ext == ".bik") {
        sunder::BikConverter converter;
        if (converter.convert_to_ogv(input, output)) {
            std::cout << "✅ Converted to: " << output << "\n";
            return 0;
        } else {
            std::cerr << "❌ Failed to convert\n";
            return 1;
        }
    } else {
        std::cerr << "Unknown format: " << ext << "\n";
        return 1;
    }
}

// ─── Simple BSA extract / list (workspace-aware) ───────────────────────────

namespace {

std::string normalize_bsa_folder(std::string folder) {
    if (folder.size() >= 2 &&
        ((folder.front() == '"' && folder.back() == '"') ||
         (folder.front() == '\'' && folder.back() == '\''))) {
        folder = folder.substr(1, folder.size() - 2);
    }
    for (char& c : folder) {
        if (c == '/') c = '\\';
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    while (!folder.empty() && (folder.back() == '\\' || folder.back() == '/'))
        folder.pop_back();
    return folder;
}

bool path_starts_with_folder(const std::string& path, const std::string& folder) {
    if (folder.empty()) return true;
    std::string p = path;
    for (char& c : p) {
        if (c == '/') c = '\\';
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    if (p.compare(0, folder.size(), folder) != 0) return false;
    if (p.size() == folder.size()) return true;
    return p[folder.size()] == '\\';
}

fs::path resolve_bsa_or_die(const CommandArgs& args, size_t optional_index, std::string& err) {
    fs::path bsa;
    if (optional_index < args.size()) {
        size_t consumed = 0;
        bsa = join_path_args(args.args, optional_index, consumed, true);
        if (bsa.empty())
            bsa = default_bsa(args[optional_index]);
    } else {
        bsa = default_bsa();
    }
    if (bsa.empty()) {
        auto& s = get_settings();
        s.load();
        if (s.data_files_path.empty())
            err = "No data_files_path set. Run: vivec use \"/path/to/Morrowind/Data Files\"";
        else if (optional_index < args.size())
            err = "BSA not found: " + args[optional_index] + " (looked under " + s.data_files_path + ")";
        else
            err = "No BSA found for working plugin under " + s.data_files_path +
                  ". Set working plugin or pass a .bsa name.";
        return {};
    }
    return bsa;
}

int extract_folder_from_bsa(const fs::path& bsa_path, const std::string& folder_filter) {
    auto& settings = get_settings();
    settings.load();
    const std::string game_id = settings.game_id.empty() ? "tes3" : settings.game_id;

    std::cout << "BSA: " << bsa_path << "\n";
    if (!folder_filter.empty())
        std::cout << "Folder filter: " << folder_filter << "\\\n";

    sunder::BSAInfo info = sunder::BSAScanner::scan(bsa_path.string());
    if (info.files.empty()) {
        std::cerr << "Failed to read BSA or it is empty: " << bsa_path << "\n";
        if (!info.error.empty()) std::cerr << "  " << info.error << "\n";
        return 1;
    }

    std::vector<const sunder::BSAFileEntry*> selected;
    selected.reserve(info.files.size());
    for (const auto& f : info.files) {
        if (path_starts_with_folder(f.name, folder_filter))
            selected.push_back(&f);
    }

    if (selected.empty()) {
        if (!folder_filter.empty())
            std::cerr << "Folder \"" << folder_filter << "\" not found (or empty) in "
                      << bsa_path.filename().string() << "\n";
        else
            std::cerr << "No files to extract.\n";
        return 1;
    }

    const std::string out_root = get_bsa_root(game_id, bsa_path.filename().string());
    std::cout << "Output: " << out_root << "\n";
    std::cout << "Extracting " << selected.size() << " file(s)...\n";

    size_t ok = 0, fail = 0;
    for (size_t i = 0; i < selected.size(); ++i) {
        const auto& f = *selected[i];
        auto data = sunder::BSAScanner::extract(bsa_path.string(), f.name);
        if (data.empty()) {
            ++fail;
            continue;
        }
        std::string rel = f.name;
        for (char& c : rel) if (c == '\\') c = '/';
        fs::path out_path = fs::path(out_root) / "raw" / rel;
        std::error_code ec;
        fs::create_directories(out_path.parent_path(), ec);
        std::ofstream out(out_path, std::ios::binary);
        if (!out) {
            ++fail;
            continue;
        }
        out.write(reinterpret_cast<const char*>(data.data()),
                  static_cast<std::streamsize>(data.size()));
        ++ok;
        if ((i + 1) % 200 == 0 || i + 1 == selected.size()) {
            std::cout << "  " << (i + 1) << "/" << selected.size() << "\r" << std::flush;
        }
    }
    std::cout << "\nDone. Extracted " << ok << " file(s)";
    if (fail) std::cout << ", failed " << fail;
    std::cout << ".\n";
    return fail && !ok ? 1 : 0;
}

int list_folder_from_bsa(const fs::path& bsa_path, const std::string& folder_filter) {
    sunder::BSAInfo info = sunder::BSAScanner::scan(bsa_path.string());
    if (info.files.empty()) {
        std::cerr << "Failed to read BSA or it is empty: " << bsa_path << "\n";
        return 1;
    }

    size_t count = 0;
    for (const auto& f : info.files) {
        if (!path_starts_with_folder(f.name, folder_filter)) continue;
        std::cout << f.name << "  (" << f.size << " bytes)\n";
        ++count;
    }
    if (count == 0) {
        if (!folder_filter.empty())
            std::cerr << "Folder \"" << folder_filter << "\" not found (or empty) in "
                      << bsa_path.filename().string() << "\n";
        else
            std::cout << "(no files)\n";
        return folder_filter.empty() ? 0 : 1;
    }
    std::cout << count << " file(s) in " << bsa_path.filename().string();
    if (!folder_filter.empty()) std::cout << " / " << folder_filter;
    std::cout << "\n";
    return 0;
}

} // namespace




// ─── Image pipelines: textures / icons / bookart ────────────────
// TES3 BSA (and loose Data Files) image roots:
//   textures/  world + UI textures (.dds primary, some .tga e.g. birthsigns)
//   icons/     inventory / spell icons (often .tga)
//   bookart/   book illustrations
// Splash lives under Data Files/Splash (loose) → convert-splash, not BSA.
// Fonts/Music/Sound/Video are not treated as BSA image folders by the engine.
//
// DDS vs TGA: ImageConverter sniffs magic (DDS header vs TGA), not only extension.
//
// Commands per category:
//   extract-<cat>  → raw/<cat>/
//   convert-<cat>  → <cat>/*.png from raw/<cat>/
//   get-<cat>      → stream BSA → <cat>/*.png (optional --extract-raw)
//   get-images     → textures + icons + bookart in one run

static bool is_bsa_image_name(std::string name) {
    for (char& c : name) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (c == '\\') c = '/';
    }
    auto dot = name.find_last_of('.');
    if (dot == std::string::npos) return false;
    std::string ext = name.substr(dot);
    return ext == ".dds" || ext == ".tga" || ext == ".bmp" ||
           ext == ".png" || ext == ".jpg" || ext == ".jpeg";
}

static std::string bsa_path_to_posix(std::string rel) {
    for (char& c : rel) if (c == '\\') c = '/';
    return rel;
}

// Stream-convert one or more BSA image folders → PNG under export tree.
static int stream_convert_image_folders(const fs::path& bsa,
                                        const std::vector<std::string>& folders,
                                        bool extract_raw) {
    auto& settings = get_settings();
    settings.load();
    const std::string game_id = settings.game_id.empty() ? "tes3" : settings.game_id;

    sunder::BSAInfo info = sunder::BSAScanner::scan(bsa.string());
    if (info.files.empty()) {
        std::cerr << "Failed to read BSA or it is empty: " << bsa << "\n";
        if (!info.error.empty()) std::cerr << "  " << info.error << "\n";
        return 1;
    }

    const fs::path out_root = get_bsa_root(game_id, bsa.filename().string());
    std::cout << "BSA:    " << bsa << "\n";
    std::cout << "Output: " << out_root << "/{";
    for (size_t i = 0; i < folders.size(); ++i) {
        if (i) std::cout << ",";
        std::cout << folders[i];
    }
    std::cout << "}/…/*.png\n";
    if (extract_raw) std::cout << "Also writing originals under raw/\n";

    sunder::ImageConverter converter;
    size_t converted = 0, failed = 0, skipped = 0, raw_ok = 0;
    size_t n_dds = 0, n_tga = 0, n_other = 0;

    for (const auto& f : info.files) {
        std::string rel = bsa_path_to_posix(f.name);
        std::string rel_l = rel;
        for (char& c : rel_l)
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));

        bool in_folder = false;
        for (const auto& folder : folders) {
            if (path_starts_with_folder(rel_l, folder)) {
                in_folder = true;
                break;
            }
        }
        if (!in_folder) continue;
        if (!is_bsa_image_name(rel_l)) {
            ++skipped;
            continue;
        }

        auto data = sunder::BSAScanner::extract(bsa.string(), f.name);
        if (data.empty()) {
            ++failed;
            continue;
        }

        if (extract_raw) {
            fs::path raw_path = out_root / "raw" / rel;
            std::error_code ec;
            fs::create_directories(raw_path.parent_path(), ec);
            std::ofstream out(raw_path, std::ios::binary);
            if (out) {
                out.write(reinterpret_cast<const char*>(data.data()),
                          static_cast<std::streamsize>(data.size()));
                ++raw_ok;
            }
        }

        fs::path out_png = out_root / rel;
        out_png.replace_extension(".png");
        std::error_code ec;
        fs::create_directories(out_png.parent_path(), ec);

        auto ext = fs::path(rel_l).extension().string();
        bool ok = false;
        if (ext == ".png") {
            std::ofstream out(out_png, std::ios::binary);
            if (out) {
                out.write(reinterpret_cast<const char*>(data.data()),
                          static_cast<std::streamsize>(data.size()));
                ok = static_cast<bool>(out);
            }
            ++n_other;
        } else {
            // Magic-based decode: DDS vs TGA (extension can lie or be mixed)
            ok = converter.convert_to_png(data, out_png.string());
            if (sunder::ImageConverter::is_dds_file(rel_l) ||
                (data.size() >= 4 && data[0]=='D' && data[1]=='D' && data[2]=='S' && data[3]==' '))
                ++n_dds;
            else if (ext == ".tga")
                ++n_tga;
            else
                ++n_other;
        }
        if (ok) ++converted;
        else {
            ++failed;
            if (converted + failed <= 12)
                std::cerr << "  FAIL " << rel
                          << " (" << converter.last_error() << ")\n";
        }
    }

    std::cout << "Images converted: " << converted
              << "  (dds≈" << n_dds << " tga≈" << n_tga << " other≈" << n_other << ")";
    if (failed) std::cout << "  failed: " << failed;
    if (skipped) std::cout << "  non-image skipped: " << skipped;
    if (extract_raw) std::cout << "  raw written: " << raw_ok;
    std::cout << "\n";
    return (converted == 0 && failed > 0) ? 1 : 0;
}

static int cmd_get_image_category(const CommandArgs& args,
                                  const std::vector<std::string>& default_folders,
                                  const char* usage_name) {
    std::string err;
    fs::path bsa = resolve_bsa_or_die(args, 0, err);
    if (bsa.empty()) {
        bsa = default_bsa();
        if (bsa.empty()) {
            std::cerr << err << "\n"
                      << "Usage: " << usage_name << " [Optional.bsa] [--extract-raw]\n";
            return 1;
        }
    }
    bool extract_raw = args.has_flag("--extract-raw") || args.has_flag("--extract_raw") ||
                       args.has_flag("--keep-raw") || args.has_flag("--keep_raw");
    return stream_convert_image_folders(bsa, default_folders, extract_raw);
}

int cmd_get_images(const CommandArgs& args) {
    // Optional --folders overrides the default trio
    std::string folders_arg = args.get_value("--folders", "");
    std::vector<std::string> folders;
    if (!folders_arg.empty()) {
        std::stringstream ss(folders_arg);
        std::string item;
        while (std::getline(ss, item, ',')) {
            item = normalize_bsa_folder(item);
            if (!item.empty()) folders.push_back(item);
        }
    }
    if (folders.empty())
        folders = {"textures", "icons", "bookart"};

    std::string err;
    fs::path bsa = resolve_bsa_or_die(args, 0, err);
    if (bsa.empty()) {
        bsa = default_bsa();
        if (bsa.empty()) {
            std::cerr << err << "\n"
                      << "Usage: get-images [Optional.bsa] [--extract-raw]\n"
                      << "                 [--folders textures,icons,bookart]\n";
            return 1;
        }
    }
    bool extract_raw = args.has_flag("--extract-raw") || args.has_flag("--extract_raw") ||
                       args.has_flag("--keep-raw") || args.has_flag("--keep_raw");
    return stream_convert_image_folders(bsa, folders, extract_raw);
}

int cmd_get_textures(const CommandArgs& args) {
    return cmd_get_image_category(args, {"textures"}, "get-textures");
}
int cmd_get_icons(const CommandArgs& args) {
    return cmd_get_image_category(args, {"icons"}, "get-icons");
}
int cmd_get_bookart(const CommandArgs& args) {
    return cmd_get_image_category(args, {"bookart"}, "get-bookart");
}

// convert-<cat>: from raw/<cat>/ → <cat>/ (workspace defaults)
static int convert_raw_image_folder(const CommandArgs& args, const std::string& folder) {
    auto& settings = get_settings();
    settings.load();
    const std::string game_id = settings.game_id.empty() ? "tes3" : settings.game_id;

    fs::path bsa = default_bsa();
    if (args.size() >= 1 && !args[0].empty() && args[0][0] != '-' &&
        (args[0].find(".bsa") != std::string::npos || args[0].find(".BSA") != std::string::npos))
        bsa = default_bsa(args[0]);

    fs::path input;
    std::string input_dir = args.get_value("--input", "");
    if (!input_dir.empty())
        input = input_dir;
    else if (!bsa.empty())
        input = fs::path(get_bsa_root(game_id, bsa.filename().string())) / "raw" / folder;
    else {
        std::cerr << "No BSA/workspace. Run: vivec use \"…/Data Files\" && vivec use <plugin>\n"
                  << "Then: extract-" << folder << " && convert-" << folder << "\n"
                  << "Or prefer: get-" << folder << " (stream, no extract)\n";
        return 1;
    }

    if (!fs::exists(input) || !fs::is_directory(input)) {
        std::cerr << "Input not found: " << input << "\n"
                  << "  Tip: vivec extract-" << folder << "\n"
                  << "       vivec convert-" << folder << "\n"
                  << "  Or:  vivec get-" << folder << "\n";
        return 1;
    }

    fs::path out_root;
    std::string output_dir = args.get_value("--output", "");
    if (!output_dir.empty())
        out_root = output_dir;
    else if (!bsa.empty())
        out_root = fs::path(get_bsa_root(game_id, bsa.filename().string())) / folder;
    else
        out_root = input.parent_path().parent_path() / folder; // raw/X → sibling X

    std::cout << "Input:  " << fs::absolute(input) << "\n";
    std::cout << "Output: " << fs::absolute(out_root) << "\n";

    sunder::ImageConverter converter;
    size_t converted = 0, failed = 0;
    for (const auto& entry : fs::recursive_directory_iterator(input)) {
        if (!entry.is_regular_file()) continue;
        if (!sunder::ImageConverter::is_image_file(entry.path().string())) continue;
        fs::path rel = fs::relative(entry.path(), input);
        fs::path out = out_root / rel;
        out.replace_extension(".png");
        std::error_code ec;
        fs::create_directories(out.parent_path(), ec);
        if (converter.convert(entry.path().string(), out.string()))
            ++converted;
        else {
            ++failed;
            if (failed <= 8)
                std::cerr << "  FAIL " << rel.string() << " (" << converter.last_error() << ")\n";
        }
    }
    std::cout << "Converted: " << converted;
    if (failed) std::cout << "  Failed: " << failed;
    std::cout << "\n";
    return failed && !converted ? 1 : 0;
}

int cmd_convert_icons(const CommandArgs& args) {
    return convert_raw_image_folder(args, "icons");
}
int cmd_convert_bookart(const CommandArgs& args) {
    return convert_raw_image_folder(args, "bookart");
}

// ─── Clean extracted (raw) after conversion ─────────────────────
// Removes <bsa>/raw/meshes and/or raw/textures so Godot packs only converted assets.
// Does not delete converted meshes/ textures/. Use --dry-run to list.

int cmd_clean_raw(const CommandArgs& args) {
    auto& settings = get_settings();
    settings.load();
    const std::string game_id = settings.game_id.empty() ? "tes3" : settings.game_id;

    fs::path bsa = default_bsa();
    if (args.size() >= 1 && !args[0].empty() && args[0][0] != '-' &&
        (args[0].find(".bsa") != std::string::npos || args[0].find(".BSA") != std::string::npos)) {
        bsa = default_bsa(args[0]);
    }
    if (bsa.empty()) {
        std::cerr << "Usage: clean-raw [Optional.bsa] [--meshes] [--textures] [--all] [--dry-run]\n"
                  << "  Deletes extracted raw/ trees under the working BSA export folder.\n"
                  << "  Default: --all (meshes + textures). Converted outputs are kept.\n";
        return 1;
    }

    bool dry = args.has_flag("--dry-run") || args.has_flag("--dry_run");
    bool do_meshes = args.has_flag("--meshes");
    bool do_tex = args.has_flag("--textures");
    bool do_all = args.has_flag("--all") || (!do_meshes && !do_tex);
    if (do_all) { do_meshes = true; do_tex = true; }

    fs::path root = get_bsa_root(game_id, bsa.filename().string());
    bool do_images = args.has_flag("--images") || do_tex;
    // --textures implies image folders used by get-images
    std::vector<fs::path> targets;
    if (do_meshes) targets.push_back(root / "raw" / "meshes");
    if (do_tex || do_images) {
        targets.push_back(root / "raw" / "textures");
        targets.push_back(root / "raw" / "icons");
        targets.push_back(root / "raw" / "bookart");
    }

    size_t removed = 0;
    for (const auto& dir : targets) {
        if (!fs::exists(dir)) {
            std::cout << "  (missing) " << dir << "\n";
            continue;
        }
        if (dry) {
            std::cout << "  [dry-run] would remove " << dir << "\n";
            ++removed;
            continue;
        }
        std::error_code ec;
        auto n = fs::remove_all(dir, ec);
        if (ec) {
            std::cerr << "  FAIL " << dir << ": " << ec.message() << "\n";
            return 1;
        }
        std::cout << "  removed " << dir << " (" << n << " entries)\n";
        ++removed;
    }
    std::cout << (dry ? "Dry-run targets: " : "Cleaned: ") << removed << "\n";
    return 0;
}


// ─── get-meshes: BSA meshes → glTF / GLB ────────────────────────
// Streams NIF bytes from working BSA (no raw/ required).
// Writes: <export>/…/<BSA>/meshes/…/*.gltf  (+ optional .col.gltf)
// Texture URIs resolved against <BSA>/textures/ when present.
//
// Flags:
//   --glb              write .glb (binary glTF) instead of .gltf
//   --no-collision     skip separate collision exports
//   --collision-combined  put collision in same file as render mesh
//   --extract-raw      also write original .nif under raw/meshes/

int cmd_get_meshes(const CommandArgs& args) {
    auto& settings = get_settings();
    settings.load();
    const std::string game_id = settings.game_id.empty() ? "tes3" : settings.game_id;

    std::string err;
    fs::path bsa = resolve_bsa_or_die(args, 0, err);
    if (bsa.empty()) {
        bsa = default_bsa();
        if (bsa.empty()) {
            std::cerr << err << "\n"
                      << "Usage: get-meshes [Optional.bsa] [--glb] [--no-collision]\n"
                      << "                  [--collision-combined] [--extract-raw]\n";
            return 1;
        }
    }

    const bool want_glb = args.has_flag("--glb");
    const bool no_col = args.has_flag("--no-collision") || args.has_flag("--no_collision");
    const bool col_combined = args.has_flag("--collision-combined") || args.has_flag("--collision_combined");
    const bool extract_raw = args.has_flag("--extract-raw") || args.has_flag("--extract_raw");

    sunder::BSAInfo info = sunder::BSAScanner::scan(bsa.string());
    if (info.files.empty()) {
        std::cerr << "Failed to read BSA or it is empty: " << bsa << "\n";
        return 1;
    }

    const fs::path out_root = get_bsa_root(game_id, bsa.filename().string());
    const fs::path tex_root = out_root / "textures";
    std::cout << "BSA:    " << bsa << "\n";
    std::cout << "Output: " << (out_root / "meshes") << "/…/*." << (want_glb ? "glb" : "gltf") << "\n";
    if (fs::exists(tex_root))
        std::cout << "Textures search: " << tex_root << "\n";
    else
        std::cout << "Note: run get-textures first so materials can reference PNGs under textures/\n";

    sunder::NIFConverter converter;
    converter.set_texture_search_paths({
        tex_root.string(),
        (out_root / "textures").string(),
        (out_root / "raw" / "textures").string(),
    });
    // Map Morrowind-style paths (textures\\Foo.BMP) → textures/foo.png (data_files-relative)
    // NIFConverter::resolve_texture also normalizes; this accelerates lookup under tex_root.
    converter.set_texture_converter([&](const std::string& tex) -> std::string {
        std::string s = tex;
        for (char& c : s) {
            if (c == '\\') c = '/';
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
        const std::string prefix = "textures/";
        if (s.compare(0, prefix.size(), prefix) == 0)
            s = s.substr(prefix.size());
        fs::path rel = s;
        rel.replace_extension(".png");
        fs::path on_disk = tex_root / rel;
        if (fs::exists(on_disk))
            return std::string("textures/") + rel.generic_string();
        fs::path try2 = tex_root / rel.filename();
        if (fs::exists(try2))
            return std::string("textures/") + rel.filename().generic_string();
        return std::string("textures/") + rel.generic_string();
    });

    sunder::NIFConversionOptions opts;
    opts.export_collision_separate = !no_col && !col_combined;
    opts.export_collision_combined = col_combined;
    if (no_col) {
        opts.export_collision_separate = false;
        opts.export_collision_combined = false;
    }

    size_t nifs_seen = 0, parsed_ok = 0, raw_ok = 0;
    size_t gltf_written = 0, col_written = 0, json_written = 0;
    size_t effects_only = 0; // meshless FX → JSON only
    size_t skipped = 0, failed = 0;
    std::vector<std::string> fail_lines;
    std::vector<std::string> skip_lines;
    const std::string out_ext = want_glb ? ".glb" : ".gltf";

    for (const auto& f : info.files) {
        std::string rel = f.name;
        for (char& c : rel) if (c == '\\') c = '/';
        std::string rel_l = rel;
        for (char& c : rel_l)
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (rel_l.compare(0, 7, "meshes/") != 0) continue;
        if (rel_l.size() < 4 || rel_l.substr(rel_l.size() - 4) != ".nif") {
            ++skipped;
            if (skip_lines.size() < 50)
                skip_lines.push_back(rel + " (not a .nif under meshes/)");
            continue;
        }
        ++nifs_seen;

        auto data = sunder::BSAScanner::extract(bsa.string(), f.name);
        if (data.empty()) {
            ++failed;
            fail_lines.push_back("FAIL extract " + rel + " (empty BSA entry)");
            continue;
        }

        if (extract_raw) {
            fs::path raw_path = out_root / "raw" / rel;
            std::error_code ec;
            fs::create_directories(raw_path.parent_path(), ec);
            std::ofstream out(raw_path, std::ios::binary);
            if (out) {
                out.write(reinterpret_cast<const char*>(data.data()),
                          static_cast<std::streamsize>(data.size()));
                ++raw_ok;
            }
        }

        fs::path out_mesh = out_root / rel;
        out_mesh.replace_extension(out_ext);
        fs::path out_col = out_root / rel;
        out_col.replace_extension("");
        out_col = fs::path(out_col.string() + ".col" + out_ext);
        fs::path out_json = out_root / rel;
        out_json.replace_extension(".effects.json");

        std::error_code ec;
        fs::create_directories(out_mesh.parent_path(), ec);

        sunder::NIFInfo ninfo;
        if (!converter.parse(data, ninfo)) {
            ++failed;
            fail_lines.push_back("FAIL parse " + rel + " (" + converter.last_error() + ")");
            continue;
        }
        ++parsed_ok;

        if (!converter.to_gltf(ninfo, out_mesh.string(), nullptr, opts)) {
            ++failed;
            fail_lines.push_back("FAIL write " + rel + " (" + converter.last_error() + ")");
            continue;
        }

        // Count on-disk outputs (gltf may be absent for meshless FX)
        const bool has_gltf = fs::exists(out_mesh);
        const bool has_col = fs::exists(out_col);
        const bool has_json = fs::exists(out_json);
        if (has_gltf) ++gltf_written;
        if (has_col) ++col_written;
        if (has_json) ++json_written;
        if (!has_gltf && has_json) ++effects_only;
        if (!has_gltf && !has_json) {
            ++failed;
            fail_lines.push_back("FAIL write " + rel + " (no glTF and no .effects.json produced)");
            continue;
        }
    }

    // ── Summary (quiet during run; details only for failures/skips) ──
    std::cout << "\n══ convert-meshes summary ══\n";
    std::cout << "  NIF entries seen:     " << nifs_seen << "\n";
    std::cout << "  Parsed OK:            " << parsed_ok << "\n";
    std::cout << "  .gltf/.glb written:   " << gltf_written << "\n";
    std::cout << "  collision meshes:     " << col_written << "\n";
    std::cout << "  .effects.json:        " << json_written << "\n";
    std::cout << "  effects-only (no mesh): " << effects_only << "\n";
    if (extract_raw)
        std::cout << "  raw NIF extracted:    " << raw_ok << "\n";
    std::cout << "  skipped:              " << skipped << "\n";
    std::cout << "  failed:               " << failed << "\n";

    if (!fail_lines.empty()) {
        std::cout << "\n── failures (" << fail_lines.size() << ") ──\n";
        for (const auto& line : fail_lines)
            std::cerr << "  " << line << "\n";
    }
    if (!skip_lines.empty()) {
        std::cout << "\n── skipped sample (" << skip_lines.size()
                  << (skipped > skip_lines.size() ? " of " + std::to_string(skipped) : "")
                  << ") ──\n";
        for (const auto& line : skip_lines)
            std::cout << "  " << line << "\n";
    }
    std::cout << "\n";
    return (gltf_written + effects_only == 0 && failed > 0) ? 1 : 0;
}

int cmd_extract_meshes(const CommandArgs& args) {
    std::string err;
    bool do_convert = args.has_flag("--convert") || args.has_flag("--convert-gltf") || args.has_flag("--convert_gltf");
    fs::path bsa = resolve_bsa_or_die(args, 0, err);
    if (bsa.empty()) { std::cerr << err << "\n"; return 1; }
    int rc = extract_folder_from_bsa(bsa, "meshes");
    if (rc != 0) return rc;
    if (do_convert) {
        std::cout << "Converting extracted NIFs → <bsa>/meshes/ (mirrors raw/meshes/)\n";
        // Build a minimal args with defaults by calling batch with empty positional
        std::vector<std::string> dummy;
        // Re-enter via constructing CommandArgs is awkward; call path logic inline:
        auto& settings = get_settings();
        settings.load();
        const std::string game_id = settings.game_id.empty() ? "tes3" : settings.game_id;
        fs::path raw_meshes = fs::path(get_bsa_root(game_id, bsa.filename().string())) / "raw" / "meshes";
        if (!fs::exists(raw_meshes)) {
            std::cerr << "No extracted meshes at " << raw_meshes << "\n";
            return 1;
        }
        // Temporary: invoke batch by setting up args-like call through a local helper
        // We pass --input via a fabricated path using convert_nif_batch with a custom CommandArgs.
        // Simplest reliable path: walk and convert here.
        sunder::NIFConverter converter;
        size_t converted = 0, failed = 0, total = 0;
        for (const auto& entry : fs::recursive_directory_iterator(raw_meshes)) {
            if (!entry.is_regular_file()) continue;
            auto ext = entry.path().extension().string();
            for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (ext != ".nif") continue;
            ++total;
            fs::path out = map_raw_mesh_to_converted(entry.path());
            if (out.empty()) continue;
            std::error_code ec;
            fs::create_directories(out.parent_path(), ec);
            if (converter.to_gltf(entry.path().string(), out.string())) ++converted;
            else ++failed;
        }
        std::cout << "Converted: " << converted << "  Failed: " << failed
                  << "  (of " << total << ")\n";
        return failed && !converted ? 1 : 0;
    }
    return 0;
}

int cmd_extract_textures(const CommandArgs& args) {
    std::string err;
    fs::path bsa = resolve_bsa_or_die(args, 0, err);
    if (bsa.empty()) { std::cerr << err << "\n"; return 1; }
    return extract_folder_from_bsa(bsa, "textures");
}

int cmd_extract_icons(const CommandArgs& args) {
    std::string err;
    fs::path bsa = resolve_bsa_or_die(args, 0, err);
    if (bsa.empty()) { std::cerr << err << "\n"; return 1; }
    return extract_folder_from_bsa(bsa, "icons");
}

int cmd_extract_bookart(const CommandArgs& args) {
    std::string err;
    fs::path bsa = resolve_bsa_or_die(args, 0, err);
    if (bsa.empty()) { std::cerr << err << "\n"; return 1; }
    return extract_folder_from_bsa(bsa, "bookart");
}

int cmd_extract_all(const CommandArgs& args) {
    std::string err;
    fs::path bsa = resolve_bsa_or_die(args, 0, err);
    if (bsa.empty()) { std::cerr << err << "\n"; return 1; }
    return extract_folder_from_bsa(bsa, "");
}

int cmd_extract_folder(const CommandArgs& args) {
    if (args.size() < 1) {
        std::cerr << "Usage: extract-folder <folder> [Optional.bsa]\n"
                  << "  e.g.  vivec extract-folder textures\n"
                  << "        vivec extract-folder meshes Bloodmoon.bsa\n";
        return 1;
    }
    std::string folder = normalize_bsa_folder(args[0]);
    std::string err;
    fs::path bsa = resolve_bsa_or_die(args, 1, err);
    if (bsa.empty()) { std::cerr << err << "\n"; return 1; }
    return extract_folder_from_bsa(bsa, folder);
}

int cmd_list_folder(const CommandArgs& args) {
    if (args.size() < 1) {
        std::cerr << "Usage: list-folder <folder> [Optional.bsa]\n"
                  << "  e.g.  vivec list-folder textures\n";
        return 1;
    }
    std::string folder = normalize_bsa_folder(args[0]);
    std::string err;
    fs::path bsa = resolve_bsa_or_die(args, 1, err);
    if (bsa.empty()) { std::cerr << err << "\n"; return 1; }
    std::cout << "BSA: " << bsa << "\n";
    return list_folder_from_bsa(bsa, folder);
}

int cmd_list_bsa(const CommandArgs& args) {
    std::string err;
    fs::path bsa = resolve_bsa_or_die(args, 0, err);
    if (bsa.empty()) { std::cerr << err << "\n"; return 1; }
    std::cout << "BSA: " << bsa << "\n";
    return list_folder_from_bsa(bsa, "");
}


// Compatibility command entry points retained for the CLI command table.
// The implementations live here so the command declarations and linker target
// stay in one place while the underlying asset operations remain shared.
int cmd_get_bsa(const CommandArgs& args) {
    // "get-bsa" is the non-extracting import path.  It reads BSA entries into
    // memory, converts supported assets, and writes only the engine-facing
    // products.  Use extract-all/export-bsa when raw source extraction is
    // explicitly desired.
    auto& settings = get_settings();
    settings.load();
    const std::string game_id = settings.game_id.empty() ? "tes3" : settings.game_id;
    std::string err;
    fs::path bsa = resolve_bsa_or_die(args, 0, err);
    if (bsa.empty()) { std::cerr << err << "\n"; return 1; }

    const sunder::BSAInfo info = sunder::BSAScanner::scan(bsa.string());
    if (info.files.empty()) {
        std::cerr << "Failed to read BSA or it is empty: " << bsa << "\n";
        if (!info.error.empty()) std::cerr << "  " << info.error << "\n";
        return 1;
    }

    const fs::path out_root = get_bsa_root(game_id, bsa.filename().string());
    const fs::path data_root = settings.data_files_path.empty()
        ? bsa.parent_path() : fs::path(settings.data_files_path);
    fs::create_directories(out_root);
    std::cout << "Importing BSA in-memory: " << bsa << "\n"
              << "Output: " << out_root << "\n"
              << "Raw extraction: disabled (use extract-all/export-bsa for raw files)\n";

    sunder::ImageConverter image;
    sunder::KFConverter kf;
    sunder::AssetResolver resolver;
    bool resolver_ready = false;
    {
        const fs::path plugin_path = data_root / (bsa.stem().string() + ".esm");
        if (fs::is_regular_file(plugin_path)) {
            keening::PluginDocument plugin;
            if (plugin.load(plugin_path.string())) {
                std::vector<std::string> load_order = resolve_plugin_load_order(plugin_path);
                if (load_order.empty()) load_order.push_back(plugin.name());
                resolver_ready = resolver.build(data_root, load_order);
            }
        }
        if (!resolver_ready) {
            std::vector<std::string> all_archives;
            for (const auto& entry : fs::directory_iterator(data_root)) {
                if (!entry.is_regular_file()) continue;
                auto ext2 = entry.path().extension().string();
                for (char& c : ext2) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                if (ext2 == ".bsa") all_archives.push_back(entry.path().filename().string());
            }
            resolver_ready = resolver.build(data_root, all_archives);
        }
    }
    sunder::BikConverter video;
    if (!video.is_available())
        std::cerr << "Warning: FFmpeg unavailable; BIK/video entries will be skipped.\n";

    size_t mesh_ok=0, anim_ok=0, image_ok=0, video_ok=0, audio_ok=0, skipped=0, failed=0;
    for (size_t i=0; i<info.files.size(); ++i) {
        const auto& f = info.files[i];
        std::string rel = f.name;
        for (char& c : rel) if (c == '\\') c = '/';
        std::string low = rel;
        for (char& c : low) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        const fs::path internal(rel);
        const std::string ext = internal.extension().string();
        const std::string category = low.rfind("meshes/",0)==0 ? "meshes" :
            (low.rfind("textures/",0)==0 || low.rfind("icons/",0)==0 || low.rfind("bookart/",0)==0) ? "images" :
            (low.rfind("sound/",0)==0 || low.rfind("sounds/",0)==0) ? "sounds" :
            (low.rfind("music/",0)==0) ? "music" :
            (ext==".bik" || ext==".avi" || ext==".mp4") ? "video" : "";
        if (category.empty()) { ++skipped; continue; }

        auto data = sunder::BSAScanner::extract(bsa.string(), f.name);
        if (data.empty()) { ++failed; continue; }
        fs::path out;
        if (category == "meshes") out = out_root / internal, out.replace_extension(".gltf");
        else if (category == "images") out = out_root / internal, out.replace_extension(".png");
        else if (category == "sounds") out = out_root / internal.relative_path();
        else if (category == "music") out = out_root / internal.relative_path();
        else out = out_root / internal, out.replace_extension(".ogv");
        fs::create_directories(out.parent_path());

        bool ok = false;
        if (category == "meshes" && (ext == ".nif" || ext == ".NIF")) {
            sunder::NIFConverter converter;
            sunder::NIFInfo ni;
            if (converter.parse(data, ni)) {
                std::map<std::string, std::string> manifest;
                for (const auto& texture : ni.texture_lookup) {
                    std::string rel = texture.second.empty() ? texture.first : texture.second;
                    for (char& c : rel) { if (c == '\\') c = '/'; c = static_cast<char>(std::tolower(static_cast<unsigned char>(c))); }
                    if (rel.rfind("textures/", 0) != 0) rel = "textures/" + rel;
                    if (!resolver_ready) continue;
                    sunder::AssetSource source;
                    std::vector<uint8_t> tex_bytes;
                    if (!resolver.read(rel, tex_bytes, &source)) continue;
                    fs::path tex_root = source.kind == sunder::AssetSource::Kind::Loose
                        ? fs::path(get_data_files_root(game_id)) / "textures"
                        : fs::path(get_data_files_root(game_id)) / source.archive / "textures";
                    fs::path target = tex_root / fs::path(rel).relative_path();
                    target.replace_extension(".png");
                    fs::create_directories(target.parent_path());
                    if (!fs::exists(target) && !image.convert_to_png(tex_bytes, target.string())) continue;
                    std::error_code rec;
                    const std::string uri = fs::relative(target, out.parent_path(), rec).generic_string();
                    if (!rec) {
                        manifest[texture.first] = uri;
                        if (!texture.second.empty()) manifest[texture.second] = uri;
                    }
                }
                converter.set_texture_manifest(manifest);
                sunder::NIFConversionOptions opts;
                opts.export_collision_separate = true;
                ok = converter.to_gltf(ni, out.string(), nullptr, opts);
            }
            if (ok) ++mesh_ok; else ++failed;
        } else if (category == "meshes" && (ext == ".kf" || ext == ".KF")) {
            out = out_root / internal; out.replace_extension(".anim.gltf");
            ok = kf.convert_to_file(data, out.string());
            if (ok) ++anim_ok; else ++failed;
        } else if (category == "images") {
            ok = image.convert_to_png(data, out.string());
            if (ok) ++image_ok; else ++failed;
        } else if (category == "sounds" || category == "music") {
            std::ofstream file(out, std::ios::binary);
            if (file) { file.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size())); ok = static_cast<bool>(file); }
            if (ok) ++audio_ok; else ++failed;
        } else if (category == "video") {
            if (video.is_available()) {
                // FFmpeg's file API is used internally, but the BSA entry is
                // never materialized in the export tree.  The temporary is
                // deleted immediately after conversion.
                fs::path tmp = fs::temp_directory_path() / ("kagrenac_" + std::to_string(i) + ".bik");
                { std::ofstream tf(tmp, std::ios::binary); if (tf) tf.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size())); }
                ok = video.convert_to_ogv(tmp.string(), out.string());
                std::error_code ec; fs::remove(tmp, ec);
            }
            if (ok) ++video_ok; else ++failed;
        }
        if ((i + 1) % 200 == 0 || i + 1 == info.files.size())
            std::cout << "  " << (i + 1) << "/" << info.files.size() << "\r" << std::flush;
    }
    std::cout << "\nImported " << bsa.filename().string()
              << ": meshes=" << mesh_ok << " animations=" << anim_ok
              << " images=" << image_ok << " video=" << video_ok
              << " audio=" << audio_ok << " skipped=" << skipped
              << " failed=" << failed << "\n";
    return failed && (mesh_ok + anim_ok + image_ok + video_ok + audio_ok == 0) ? 1 : 0;
}

int cmd_get_models(const CommandArgs& args) {
    const int meshes = cmd_get_meshes(args);
    const int animations = cmd_get_animations(args);
    return (meshes != 0 || animations != 0) ? 1 : 0;
}

int cmd_get_animations(const CommandArgs& args) {
    auto& settings = get_settings(); settings.load();
    const std::string game_id = settings.game_id.empty() ? "tes3" : settings.game_id;
    std::string err; fs::path bsa = resolve_bsa_or_die(args, 0, err);
    if (bsa.empty()) { std::cerr << err << "\n"; return 1; }
    auto info = sunder::BSAScanner::scan(bsa.string());
    if (info.files.empty()) { std::cerr << "BSA is empty/unreadable: " << bsa << "\n"; return 1; }
    fs::path root = get_bsa_root(game_id, bsa.filename().string());
    sunder::KFConverter converter; size_t ok=0, fail=0;
    for (const auto& f : info.files) {
        std::string rel=f.name; for(char& c:rel) if(c=='\\') c='/';
        std::string low=rel; for(char& c:low)c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (low.rfind("meshes/",0)!=0 || fs::path(low).extension()!=".kf") continue;
        auto data=sunder::BSAScanner::extract(bsa.string(), f.name); if(data.empty()){++fail;continue;}
        fs::path out=root/fs::path(rel); out.replace_extension(".anim.gltf"); fs::create_directories(out.parent_path());
        if(converter.convert_to_file(data,out.string())) ++ok; else ++fail;
    }
    std::cout << "Animations converted: " << ok; if(fail) std::cout << " failed=" << fail; std::cout << "\n";
    return fail && !ok ? 1 : 0;
}

int cmd_get_plugin_assets(const CommandArgs& args) {
    auto& settings = get_settings(); settings.load();
    fs::path plugin = args.size() > 0 ? resolve_plugin(args[0]) : default_plugin();
    if (plugin.empty()) { std::cerr << "No working plugin. Usage: get-plugin-assets [plugin.esm|plugin.esp]\n"; return 1; }
    fs::path data_files = settings.data_files_path.empty() ? plugin.parent_path() : fs::path(settings.data_files_path);
    const std::string game_id = settings.game_id.empty() ? "tes3" : settings.game_id;

    AssetIndexer indexer;
    const AssetIndexResult result = indexer.build(plugin, data_files);
    if (!result.error.empty()) { std::cerr << "Asset index failed: " << result.error << "\n"; return 1; }

    const fs::path manifest = fs::path(get_plugin_root(game_id, plugin.filename())) / "assets" / "manifest.json";
    if (!AssetIndexer::write_json(result, manifest)) { std::cerr << "Failed to write asset manifest: " << manifest << "\n"; return 1; }

    sunder::ImageConverter image;
    sunder::KFConverter kf;
    sunder::BikConverter video;
    sunder::AssetResolver asset_resolver;
    const std::vector<std::string> plugin_load_order = resolve_plugin_load_order(plugin);
    const bool resolver_ready = asset_resolver.build(data_files, plugin_load_order);
    size_t converted=0, skipped=0, failed=0;

    auto source_bytes = [&](const IndexedAsset& asset, std::string& source_name) -> std::vector<uint8_t> {
        source_name.clear();
        if (asset.resolved_source.empty()) return {};
        if (asset.resolved_archive.empty()) {
            std::ifstream in(asset.resolved_source, std::ios::binary);
            if (!in) return {};
            return std::vector<uint8_t>(std::istreambuf_iterator<char>(in), {});
        }
        source_name = asset.resolved_archive;
        return sunder::BSAScanner::extract(asset.resolved_source, asset.path);
    };

    std::vector<const IndexedAsset*> ordered_assets;
    ordered_assets.reserve(result.assets.size());
    for (const auto& asset : result.assets) ordered_assets.push_back(&asset);
    auto asset_priority = [](const IndexedAsset& asset) {
        if (asset.category == "textures" || asset.category == "icons" || asset.category == "bookart") return 0;
        if (asset.category == "sounds" || asset.category == "videos") return 1;
        if (asset.category == "animations") return 2;
        if (asset.category == "meshes") return 3;
        return 4;
    };
    std::stable_sort(ordered_assets.begin(), ordered_assets.end(), [&](const auto* a, const auto* b) {
        const int pa = asset_priority(*a), pb = asset_priority(*b);
        if (pa != pb) return pa < pb;
        return a->path < b->path;
    });

    for (const auto* asset_ptr : ordered_assets) {
        const auto& asset = *asset_ptr;
        std::string archive_name;
        auto bytes = source_bytes(asset, archive_name);
        if (bytes.empty()) { ++failed; continue; }

        fs::path root;
        if (!archive_name.empty()) root = get_bsa_root(game_id, archive_name);
        else root = fs::path(get_data_files_root(game_id));
        fs::path rel(asset.path);
        fs::path out;
        if (asset.category == "meshes") out = root / rel, out.replace_extension(".gltf");
        else if (asset.category == "animations") out = root / rel, out.replace_extension(".anim.gltf");
        else if (asset.category == "textures" || asset.category == "icons" || asset.category == "bookart") out = root / rel, out.replace_extension(".png");
        else out = root / rel;
        fs::create_directories(out.parent_path());
        if (fs::exists(out) && !args.has_flag("--overwrite")) { ++skipped; continue; }

        bool ok=false;
        if (asset.category == "meshes") {
            sunder::NIFConverter converter;
            std::vector<std::string> texture_roots;
            for (const auto& bsa : result.bsas_scanned)
                texture_roots.push_back((fs::path(get_bsa_root(game_id,bsa)) / "textures").string());
            texture_roots.push_back((fs::path(get_data_files_root(game_id)) / "textures").string());
            converter.set_texture_search_paths(texture_roots);
            sunder::NIFInfo info;
            if (converter.parse(bytes, info)) {
                // Bind every NIF texture to the archive/loose namespace selected
                // by AssetResolver. This prevents duplicate dependency textures
                // and gives glTF a URI relative to the mesh output directory.
                std::map<std::string, std::string> texture_manifest;
                if (resolver_ready) {
                    for (const auto& texture : info.texture_lookup) {
                        std::string requested = texture.second.empty() ? texture.first : texture.second;
                        std::replace(requested.begin(), requested.end(), '\\', '/');
                        if (requested.rfind("textures/", 0) != 0) requested = "textures/" + requested;
                        sunder::AssetSource source;
                        std::vector<uint8_t> texture_bytes;
                        if (!asset_resolver.read(requested, texture_bytes, &source)) continue;
                        fs::path target_root = source.kind == sunder::AssetSource::Kind::Loose
                            ? fs::path(get_data_files_root(game_id))
                            : fs::path(get_bsa_root(game_id, source.archive));
                        fs::path target = target_root / fs::path(requested);
                        target.replace_extension(".png");
                        if (!fs::exists(target)) {
                            fs::create_directories(target.parent_path());
                            if (!image.convert_to_png(texture_bytes, target.string())) continue;
                        }
                        std::error_code rel_ec;
                        const std::string uri = fs::relative(target, out.parent_path(), rel_ec).generic_string();
                        if (!rel_ec) {
                            texture_manifest[texture.first] = uri;
                            if (!texture.second.empty()) texture_manifest[texture.second] = uri;
                        }
                    }
                }
                converter.set_texture_manifest(texture_manifest);
                ok = converter.to_gltf(info, out.string());
            }
        } else if (asset.category == "animations") {
            ok = kf.convert_to_file(bytes, out.string());
        } else if (asset.category == "textures" || asset.category == "icons" || asset.category == "bookart") {
            ok = image.convert_to_png(bytes, out.string());
        } else if (asset.category == "videos") {
            out.replace_extension(".ogv");
            if (video.is_available()) {
                fs::path tmp = fs::temp_directory_path() / ("kagrenac_asset_" + std::to_string(bytes.size()) + ".bik");
                { std::ofstream f(tmp,std::ios::binary); if(f) f.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())); }
                ok = video.convert_to_ogv(tmp.string(), out.string()); std::error_code ec; fs::remove(tmp,ec);
            }
        } else if (asset.category == "sounds") {
            std::ofstream f(out,std::ios::binary); if(f) { f.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())); ok=static_cast<bool>(f); }
        }
        if (ok) ++converted; else ++failed;
    }

    std::cout << "Plugin asset import: " << plugin.filename() << "\n"
              << "  Manifest: " << manifest << "\n"
              << "  Converted: " << converted << "  Skipped: " << skipped << "  Failed: " << failed << "\n";
    return failed && converted == 0 ? 1 : 0;
}

} // namespace vivec
