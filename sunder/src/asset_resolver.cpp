/**
 * @file sunder/src/asset_resolver.cpp
 * @brief asset resolver.
 */

#include "sunder/asset_resolver.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <set>


namespace sunder {
namespace fs = std::filesystem;

std::string AssetResolver::normalize(const std::string& value) {
    std::string p = value;
    std::replace(p.begin(), p.end(), '\\', '/');
    while (!p.empty() && p.front() == '/') p.erase(p.begin());
    while (p.rfind("./", 0) == 0) p.erase(0, 2);
    for (char& c : p) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return p;
}

bool AssetResolver::build(const fs::path& data_files_root,
                           const std::vector<std::string>& plugin_load_order) {
    data_root_ = fs::absolute(data_files_root);
    load_order_.clear();
    archives_.clear();
    archive_by_name_.clear();
    archive_probes_.clear();
    loose_files_.clear();
    error_.clear();
    archive_errors_.clear();

    if (!fs::is_directory(data_root_)) {
        error_ = "Data Files directory does not exist: " + data_root_.string();
        return false;
    }

    std::error_code ec;
    for (fs::recursive_directory_iterator it(data_root_, ec), end; it != end && !ec; it.increment(ec)) {
        if (ec) break;
        if (!it->is_regular_file(ec) || ec) continue;
        const fs::path rel = fs::relative(it->path(), data_root_, ec);
        if (ec) continue;
        const auto path = fs::absolute(it->path());
        auto [entry, inserted] = loose_files_.try_emplace(normalize(rel.generic_string()), path);
        if (!inserted && path < entry->second) entry->second = path;
    }

    std::vector<fs::path> bsa_paths;
    for (const auto& entry : fs::directory_iterator(data_root_, ec)) {
        if (ec) break;
        if (!entry.is_regular_file(ec) || ec) continue;
        std::string ext = entry.path().extension().string();
        for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (ext == ".bsa") bsa_paths.push_back(entry.path());
    }
    std::sort(bsa_paths.begin(), bsa_paths.end(), [](const fs::path& a, const fs::path& b) {
        const auto a_key = AssetResolver::normalize(a.filename().string());
        const auto b_key = AssetResolver::normalize(b.filename().string());
        return a_key == b_key ? a < b : a_key < b_key;
    });
    for (const auto& path : bsa_paths) {
        BSAInfo info = BSAScanner::scan(path.string());
        if (!info.error.empty()) {
            archive_errors_.push_back("Cannot open archive " + path.string() + ": " + info.error);
            continue;
        }
        if (info.files.empty()) continue;
        archive_by_name_[normalize(path.filename().string())] = archives_.size();
        archives_.push_back(std::move(info));
    }

    for (const auto& plugin : plugin_load_order) load_order_.push_back(fs::path(plugin).filename().string());

    std::set<std::string> dependency_archives;
    for (const auto& plugin : load_order_) {
        const std::string key = normalize(fs::path(plugin).replace_extension(".bsa").filename().string());
        if (archive_by_name_.find(key) != archive_by_name_.end()) dependency_archives.insert(key);
    }
    for (auto plugin = load_order_.rbegin(); plugin != load_order_.rend(); ++plugin) {
        const std::string key = normalize(fs::path(*plugin).replace_extension(".bsa").filename().string());
        const auto it = archive_by_name_.find(key);
        if (it != archive_by_name_.end()) archive_probes_.push_back({it->second, true});
    }
    for (std::size_t index = 0; index < archives_.size(); ++index) {
        const std::string key = normalize(fs::path(archives_[index].path).filename().string());
        if (dependency_archives.find(key) != dependency_archives.end()) continue;
        archive_probes_.push_back({index, false});
    }
    return true;
}

AssetResolution AssetResolver::resolve(const std::string& asset_path) const {
    AssetResolution result;
    result.asset_path = normalize(asset_path);
    std::string tes3_key = result.asset_path;
    std::replace(tes3_key.begin(), tes3_key.end(), '/', '\\');

    // Dependency order is fixed when the resolver is built. TES3 directories
    // are keyed with backslashes, so convert the slash-normalized asset once.
    for (const ArchiveProbe& probe : archive_probes_) {
        if (probe.index >= archives_.size()) continue;
        const BSAInfo& info = archives_[probe.index];
        const bool present = info.type == BSAType::TES3
            ? info.file_index.find(tes3_key) != info.file_index.end()
                || info.hash_index.find(tes3::TES3BSAParser::hash_path(tes3_key)) != info.hash_index.end()
            : info.file_index.find(result.asset_path) != info.file_index.end();
        if (!present) continue;
        result.sources.push_back({AssetSource::Kind::BSA, fs::absolute(info.path),
                                  fs::path(info.path).filename().string(), probe.dependency});
    }

    const auto loose = loose_files_.find(result.asset_path);
    if (loose != loose_files_.end())
        result.sources.push_back({AssetSource::Kind::Loose, loose->second, {}, false});

    if (!result.sources.empty()) {
        // Archive candidates are already ordered by precedence; loose files
        // are appended last and serve only when no archive contains the path.
        result.selected = 0;
        if (!result.sources.front().dependency && result.sources.front().kind == AssetSource::Kind::BSA) {
            const auto first_dependency = std::find_if(result.sources.begin(), result.sources.end(),
                [](const AssetSource& source) { return source.dependency; });
            if (first_dependency != result.sources.end())
                result.selected = static_cast<std::size_t>(first_dependency - result.sources.begin());
            else if (result.sources.back().kind == AssetSource::Kind::Loose)
                result.selected = result.sources.size() - 1;
        }
    }
    return result;
}

bool AssetResolver::read(const std::string& asset_path, std::vector<uint8_t>& bytes,
                         AssetSource* source) const {
    const AssetResolution resolved = resolve(asset_path);
    if (!resolved.found()) return false;
    const AssetSource& selected = *resolved.source();
    if (source) *source = selected;
    if (selected.kind == AssetSource::Kind::Loose) {
        std::ifstream in(selected.path, std::ios::binary);
        if (!in) return false;
        bytes.assign(std::istreambuf_iterator<char>(in), {});
        return true;
    }
    const std::string archive_name = normalize(selected.path.filename().string());
    const auto archive = archive_by_name_.find(archive_name);
    if (archive != archive_by_name_.end() && archive->second < archives_.size())
        bytes = BSAScanner::extract(archives_[archive->second], asset_path);
    else
        bytes = BSAScanner::extract(selected.path.string(), asset_path);
    return !bytes.empty();
}

std::vector<std::string> AssetResolver::paths() const {
    std::set<std::string> unique;
    for (const auto& [path, _] : loose_files_) unique.insert(path);
    for (const auto& info : archives_)
        for (const auto& file : info.files) unique.insert(normalize(file.name));
    return {unique.begin(), unique.end()};
}

} // namespace sunder
