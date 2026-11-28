/**
 * @file sunder/src/asset_manager.cpp
 * @brief asset manager.
 */

// sunder/src/asset_manager.cpp
#include "sunder/asset_manager.hpp"
#include "sunder/bsa_reader.hpp"
#include "sunder/nif_converter.hpp"
#include "sunder/image_converter.hpp"
#include "sunder/bik_converter.hpp"

#include <nlohmann/json.hpp>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <algorithm>
#include <thread>
#include <chrono>
#include <regex>
#include <mutex>
#include <atomic>

namespace fs = std::filesystem;

namespace sunder {

AssetManager::AssetManager() = default;
AssetManager::~AssetManager() = default;

// ─── Configuration ────────────────────────────────────────────────────────

void AssetManager::set_data_files_path(const std::string& path) {
    m_data_files_path = path;
    add_search_path(path);
}

void AssetManager::set_cache_path(const std::string& path) {
    m_cache_path = path;
    fs::create_directories(path);
}

void AssetManager::set_max_cache_size(size_t bytes) {
    m_max_cache_size = bytes;
}

void AssetManager::set_thread_count(int count) {
    m_thread_count = std::max(1, count);
}

void AssetManager::set_progress_callback(std::function<void(float, const std::string&)> callback) {
    m_progress_callback = callback;
}

// ─── Asset Loading ──────────────────────────────────────────────────────

bool AssetManager::add_bsa(const std::string& bsa_path) {
    if (!fs::exists(bsa_path)) return false;
    
    BSAInfo info = load_bsa_info(bsa_path);
    if (info.files.empty()) return false;
    
    // Store the path in the info
    info.path = bsa_path;
    m_bsa_infos.push_back(info);
    m_total_files += info.files.size();
    
    return true;
}

bool AssetManager::add_search_path(const std::string& path) {
    if (!fs::exists(path) || !fs::is_directory(path)) return false;
    m_search_paths.push_back(path);
    return true;
}

BSAInfo AssetManager::load_bsa_info(const std::string& bsa_path) {
    return BSAScanner::scan(bsa_path);
}

std::vector<uint8_t> AssetManager::load_asset(const std::string& asset_path) {
    // Try BSA first
    std::vector<uint8_t> data = load_from_bsa(asset_path);
    if (!data.empty()) return data;
    
    // Try filesystem
    data = load_from_filesystem(asset_path);
    if (!data.empty()) return data;
    
    return {};
}

std::vector<uint8_t> AssetManager::load_asset_cached(const std::string& asset_path) {
    std::lock_guard<std::mutex> lock(m_cache_mutex);
    
    // Check cache
    auto it = m_cache.find(asset_path);
    if (it != m_cache.end()) {
        it->second.last_access = std::chrono::steady_clock::now();
        m_stats.cache_hits++;
        return it->second.data;
    }
    
    // Load and cache
    std::vector<uint8_t> data = load_asset(asset_path);
    if (!data.empty()) {
        update_cache(asset_path, data);
        m_stats.cache_misses++;
    }
    
    return data;
}

std::vector<uint8_t> AssetManager::load_from_bsa(const std::string& asset_path) {
    std::lock_guard<std::mutex> lock(m_cache_mutex);
    
    for (const auto& info : m_bsa_infos) {
        auto it = info.file_index.find(asset_path);
        if (it != info.file_index.end()) {
            // FIXED: Use the stored BSA path
            return BSAScanner::extract(info.path, asset_path);
        }
    }
    return {};
}

std::vector<uint8_t> AssetManager::load_from_filesystem(const std::string& asset_path) {
    for (const auto& search_path : m_search_paths) {
        fs::path candidate = fs::path(search_path) / asset_path;
        if (fs::exists(candidate) && fs::is_regular_file(candidate)) {
            std::ifstream file(candidate, std::ios::binary);
            if (file.is_open()) {
                file.seekg(0, std::ios::end);
                size_t size = file.tellg();
                file.seekg(0);
                std::vector<uint8_t> data(size);
                file.read(reinterpret_cast<char*>(data.data()), size);
                file.close();
                return data;
            }
        }
    }
    return {};
}

bool AssetManager::asset_exists(const std::string& asset_path) const {
    // Check BSA
    for (const auto& info : m_bsa_infos) {
        if (info.file_index.find(asset_path) != info.file_index.end()) return true;
    }
    
    // Check filesystem
    for (const auto& search_path : m_search_paths) {
        fs::path candidate = fs::path(search_path) / asset_path;
        if (fs::exists(candidate)) return true;
    }
    
    return false;
}

std::vector<std::string> AssetManager::find_assets(const std::string& pattern) const {
    std::vector<std::string> results;
    std::regex regex_pattern(pattern, std::regex::icase);
    
    for (const auto& info : m_bsa_infos) {
        for (const auto& file : info.files) {
            if (std::regex_search(file.name, regex_pattern)) {
                results.push_back(file.name);
            }
        }
    }
    
    return results;
}

std::vector<std::string> AssetManager::list_folder(const std::string& folder) const {
    std::string pattern = "^" + folder + ".*";
    return find_assets(pattern);
}

// ─── Cache Management ──────────────────────────────────────────────────

void AssetManager::update_cache(const std::string& key, const std::vector<uint8_t>& data) {
    std::lock_guard<std::mutex> lock(m_cache_mutex);
    
    while (m_current_cache_size + data.size() > m_max_cache_size) {
        evict_lru();
    }
    
    AssetCacheEntry entry;
    entry.data = data;
    entry.last_access = std::chrono::steady_clock::now();
    entry.size = data.size();
    m_cache[key] = entry;
    m_current_cache_size += data.size();
    m_stats.bytes_cached = m_current_cache_size;
    m_stats.cache_size = m_cache.size();
}

void AssetManager::evict_lru() {
    if (m_cache.empty()) return;
    
    auto it = std::min_element(m_cache.begin(), m_cache.end(),
        [](const auto& a, const auto& b) {
            return a.second.last_access < b.second.last_access;
        });
    
    if (it != m_cache.end()) {
        m_current_cache_size -= it->second.size;
        m_cache.erase(it);
    }
}

void AssetManager::clear_cache() {
    std::lock_guard<std::mutex> lock(m_cache_mutex);
    m_cache.clear();
    m_current_cache_size = 0;
}

void AssetManager::clear_caches() {
    clear_cache();
}

void AssetManager::preload_folder(const std::string& folder) {
    auto files = list_folder(folder);
    for (const auto& file : files) {
        load_asset_cached(file);
    }
}

void AssetManager::warm_cache(const std::vector<std::string>& assets) {
    for (const auto& asset : assets) {
        load_asset_cached(asset);
    }
}

// ─── Asset Conversion ──────────────────────────────────────────────────

bool AssetManager::convert_nif_to_gltf(const std::string& nif_path, 
                                        const std::string& output_path,
                                        NIFProgressCallback progress) {
    std::vector<uint8_t> data = load_asset_cached(nif_path);
    if (data.empty()) {
        if (m_progress_callback) m_progress_callback(0.0f, "Failed to load NIF: " + nif_path);
        return false;
    }
    
    NIFConverter converter;
    converter.set_texture_search_paths(m_search_paths);
    
    return converter.to_gltf(nif_path, output_path, progress);
}

bool AssetManager::convert_nif_to_gltf(const std::vector<uint8_t>& data,
                                        const std::string& output_path,
                                        NIFProgressCallback progress) {
    NIFConverter converter;
    NIFInfo info;
    if (!converter.parse(data, info, progress)) return false;
    return converter.to_gltf(info, output_path, progress);
}

bool AssetManager::convert_image_to_png(const std::string& image_path,
                                         const std::string& output_path) {
    std::vector<uint8_t> data = load_asset_cached(image_path);
    if (data.empty()) return false;
    
    ImageConverter converter;
    return converter.convert_to_png(data, output_path, false);
}

bool AssetManager::convert_image_to_png(const std::vector<uint8_t>& data,
                                         const std::string& output_path) {
    ImageConverter converter;
    return converter.convert_to_png(data, output_path, false);
}

bool AssetManager::convert_video_to_ogv(const std::string& video_path,
                                         const std::string& output_path,
                                         std::function<void(float)> progress) {
    std::vector<uint8_t> data = load_asset_cached(video_path);
    if (data.empty()) return false;
    
    // Write to temp file
    fs::path temp = fs::temp_directory_path() / fs::path(video_path).filename();
    std::ofstream file(temp, std::ios::binary);
    file.write(reinterpret_cast<const char*>(data.data()), data.size());
    file.close();
    
    BikConverter converter;
    bool result = converter.convert_to_ogv(temp.string(), output_path, progress);
    fs::remove(temp);
    
    return result;
}

// ─── Batch Operations ──────────────────────────────────────────────────

size_t AssetManager::extract_all(const std::string& pattern,
                                  const std::string& output_path,
                                  std::function<void(size_t, size_t)> progress) {
    auto files = find_assets(pattern);
    size_t extracted = 0;
    const size_t total = files.size();
    
    std::string out_path = output_path.empty() ? m_export_path : output_path;
    if (out_path.empty()) out_path = "./extracted";
    fs::create_directories(out_path);
    
    for (size_t i = 0; i < total; ++i) {
        if (m_cancelled) break;
        std::vector<uint8_t> data = load_asset(files[i]);
        if (!data.empty()) {
            fs::path out = fs::path(out_path) / files[i];
            fs::create_directories(out.parent_path());
            std::ofstream file(out, std::ios::binary);
            file.write(reinterpret_cast<const char*>(data.data()), data.size());
            file.close();
            extracted++;
        }
        if (progress) progress(i + 1, total);
    }
    
    return extracted;
}

size_t AssetManager::extract_folder(const std::string& folder,
                                     const std::string& output_path,
                                     std::function<void(size_t, size_t)> progress) {
    std::string pattern = "^" + folder + ".*";
    return extract_all(pattern, output_path, progress);
}

size_t AssetManager::convert_all_nifs(const std::string& output_path,
                                       std::function<void(size_t, size_t)> progress) {
    auto nifs = find_assets(".*\\.nif$");
    size_t converted = 0;
    const size_t total = nifs.size();
    
    std::string out_path = output_path.empty() ? m_export_path : output_path;
    if (out_path.empty()) out_path = "./converted/nifs";
    fs::create_directories(out_path);
    
    // Use thread pool for parallel conversion
    #if defined(_OPENMP)
    #pragma omp parallel for if (m_thread_count > 1)
    #endif
    for (int i = 0; i < static_cast<int>(total); ++i) {
        if (m_cancelled) continue;
        fs::path out = fs::path(out_path) / (fs::path(nifs[i]).stem().string() + ".gltf");
        if (convert_nif_to_gltf(nifs[i], out.string())) {
            #if defined(_OPENMP)
            #pragma omp atomic
            #endif
            converted++;
        }
        if (progress) progress(i + 1, total);
    }
    
    return converted;
}

size_t AssetManager::convert_all_textures(const std::string& output_path,
                                           std::function<void(size_t, size_t)> progress) {
    auto textures = find_assets(".*\\.(dds|tga)$");
    size_t converted = 0;
    const size_t total = textures.size();
    
    std::string out_path = output_path.empty() ? m_export_path : output_path;
    if (out_path.empty()) out_path = "./converted/textures";
    fs::create_directories(out_path);
    
    #if defined(_OPENMP)
    #pragma omp parallel for if (m_thread_count > 1)
    #endif
    for (int i = 0; i < static_cast<int>(total); ++i) {
        if (m_cancelled) continue;
        fs::path out = fs::path(out_path) / (fs::path(textures[i]).stem().string() + ".png");
        if (convert_image_to_png(textures[i], out.string())) {
            #if defined(_OPENMP)
            #pragma omp atomic
            #endif
            converted++;
        }
        if (progress) progress(i + 1, total);
    }
    
    return converted;
}

size_t AssetManager::convert_all_videos(const std::string& output_path,
                                         std::function<void(size_t, size_t)> progress) {
    auto videos = find_assets(".*\\.bik$");
    size_t converted = 0;
    const size_t total = videos.size();
    
    std::string out_path = output_path.empty() ? m_export_path : output_path;
    if (out_path.empty()) out_path = "./converted/videos";
    fs::create_directories(out_path);
    
    for (size_t i = 0; i < total; ++i) {
        if (m_cancelled) break;
        fs::path out = fs::path(out_path) / (fs::path(videos[i]).stem().string() + ".ogv");
        if (convert_video_to_ogv(videos[i], out.string())) {
            converted++;
        }
        if (progress) progress(i + 1, total);
    }
    
    return converted;
}

// ─── Path Resolution ──────────────────────────────────────────────────

std::string AssetManager::resolve_path(const std::string& asset_path) const {
    std::string normalized = normalize_path(asset_path);
    
    for (const auto& info : m_bsa_infos) {
        for (const auto& file : info.files) {
            if (normalize_path(file.name) == normalized) {
                return file.name;
            }
        }
    }
    
    return asset_path;
}

std::string AssetManager::normalize_path(const std::string& path) {
    std::string result = path;
    for (char& c : result) {
        c = std::tolower(static_cast<unsigned char>(c));
    }
    std::replace(result.begin(), result.end(), '\\', '/');
    return result;
}

std::string AssetManager::get_asset_path(const std::string& asset_name) const {
    for (const auto& info : m_bsa_infos) {
        for (const auto& file : info.files) {
            if (file.name == asset_name || normalize_path(file.name) == normalize_path(asset_name)) {
                return file.name;
            }
        }
    }
    return asset_name;
}

// ─── Statistics ──────────────────────────────────────────────────────

AssetStats AssetManager::get_stats() const {
    std::lock_guard<std::mutex> lock(m_stats_mutex);
    AssetStats stats = m_stats;
    stats.max_cache_size = m_max_cache_size;
    stats.total_files = m_total_files;
    stats.cache_size = m_cache.size();
    return stats;
}

// ─── Manifest ──────────────────────────────────────────────────────────

bool AssetManager::generate_manifest(const std::string& output_path) {
    nlohmann::json root;
    root["version"] = "1.0";
    root["generator"] = "Sunder Asset Manager";
    root["total_files"] = m_total_files;
    root["bsa_count"] = m_bsa_infos.size();
    
    nlohmann::json files = nlohmann::json::array();
    for (const auto& info : m_bsa_infos) {
        for (const auto& file : info.files) {
            nlohmann::json entry;
            entry["name"] = file.name;
            entry["size"] = file.size;
            entry["offset"] = file.offset;
            entry["compressed"] = file.compressed;
            files.push_back(entry);
        }
    }
    root["files"] = files;
    
    std::ofstream file(output_path);
    if (!file.is_open()) return false;
    file << root.dump(2);
    file.close();
    
    return true;
}

bool AssetManager::load_manifest(const std::string& input_path) {
    std::ifstream file(input_path);
    if (!file.is_open()) return false;
    
    nlohmann::json root;
    try {
        file >> root;
    } catch (...) {
        return false;
    }
    
    // Load manifest into cache
    if (root.contains("files")) {
        for (const auto& entry : root["files"]) {
            if (entry.contains("name") && entry.contains("size")) {
                m_manifest[entry["name"]] = entry["size"];
            }
        }
    }
    
    file.close();
    return true;
}

} // namespace sunder