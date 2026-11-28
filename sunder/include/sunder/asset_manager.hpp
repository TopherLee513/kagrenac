/**
 * @file sunder/include/sunder/asset_manager.hpp
 * @brief Asset extraction, conversion, progress, and cancellation coordination.
 */

// sunder/include/sunder/asset_manager.hpp
#pragma once

#include "sunder/bsa_reader.hpp"
#include "sunder/nif_converter.hpp"
#include "sunder/image_converter.hpp"
#include "sunder/bik_converter.hpp"

#include <string>
#include <vector>
#include <map>
#include <functional>
#include <mutex>
#include <atomic>
#include <chrono>

namespace sunder {

struct AssetCacheEntry {
    std::vector<uint8_t> data;
    std::chrono::steady_clock::time_point last_access;
    size_t size = 0;
    bool compressed = false;
};

struct AssetStats {
    size_t cache_hits = 0;
    size_t cache_misses = 0;
    size_t bytes_loaded = 0;
    size_t bytes_cached = 0;
    size_t cache_size = 0;
    size_t max_cache_size = 0;
    size_t total_files = 0;
    size_t converted_files = 0;
};

class AssetManager {
public:
    AssetManager();
    ~AssetManager();

    // ─── Configuration ──────────────────────────────────────────────────────
    
    void set_data_files_path(const std::string& path);
    void set_cache_path(const std::string& path);
    void set_max_cache_size(size_t bytes);
    void set_thread_count(int count);
    void set_progress_callback(std::function<void(float, const std::string&)> callback);
    
    // ─── Asset Loading ─────────────────────────────────────────────────────
    
    bool add_bsa(const std::string& bsa_path);
    bool add_search_path(const std::string& path);
    
    std::vector<uint8_t> load_asset(const std::string& asset_path);
    std::vector<uint8_t> load_asset_cached(const std::string& asset_path);
    
    bool asset_exists(const std::string& asset_path) const;
    std::vector<std::string> find_assets(const std::string& pattern) const;
    std::vector<std::string> list_folder(const std::string& folder) const;
    
    // ─── Asset Conversion ──────────────────────────────────────────────────
    
    bool convert_nif_to_gltf(const std::string& nif_path, const std::string& output_path,
                             NIFProgressCallback progress = nullptr);
    
    bool convert_nif_to_gltf(const std::vector<uint8_t>& data, const std::string& output_path,
                             NIFProgressCallback progress = nullptr);
    
    bool convert_image_to_png(const std::string& image_path, const std::string& output_path);
    bool convert_image_to_png(const std::vector<uint8_t>& data, const std::string& output_path);
    
    bool convert_video_to_ogv(const std::string& video_path, const std::string& output_path,
                              std::function<void(float)> progress = nullptr);
    
    // ─── Batch Operations ──────────────────────────────────────────────────
    
    size_t extract_all(const std::string& pattern = ".*", 
                       const std::string& output_path = "",
                       std::function<void(size_t, size_t)> progress = nullptr);
    
    size_t extract_folder(const std::string& folder, 
                          const std::string& output_path = "",
                          std::function<void(size_t, size_t)> progress = nullptr);
    
    size_t convert_all_nifs(const std::string& output_path = "",
                            std::function<void(size_t, size_t)> progress = nullptr);
    
    size_t convert_all_textures(const std::string& output_path = "",
                                std::function<void(size_t, size_t)> progress = nullptr);
    
    size_t convert_all_videos(const std::string& output_path = "",
                              std::function<void(size_t, size_t)> progress = nullptr);

    // ─── Path Resolution ──────────────────────────────────────────────────
    
    std::string resolve_path(const std::string& asset_path) const;
    static std::string normalize_path(const std::string& path);
    std::string get_asset_path(const std::string& asset_name) const;

    // ─── Statistics ──────────────────────────────────────────────────────
    
    AssetStats get_stats() const;
    size_t get_bsa_count() const { return m_bsa_infos.size(); }
    size_t get_total_files() const { return m_total_files; }
    size_t get_cached_files() const { return m_cache.size(); }
    
    // ─── Manifest ──────────────────────────────────────────────────────────
    
    bool generate_manifest(const std::string& output_path);
    bool load_manifest(const std::string& input_path);

    // ─── Cache Management ──────────────────────────────────────────────────
    
    void clear_cache();
    void clear_caches();
    void preload_folder(const std::string& folder);
    void warm_cache(const std::vector<std::string>& assets);

private:
    std::vector<BSAInfo> m_bsa_infos;
    std::vector<std::string> m_search_paths;
    std::map<std::string, AssetCacheEntry> m_cache;
    std::map<std::string, std::string> m_manifest;
    std::string m_data_files_path;
    std::string m_cache_path;
    std::string m_export_path;
    
    size_t m_total_files = 0;
    size_t m_max_cache_size = 1024 * 1024 * 1024; // 1GB default
    size_t m_current_cache_size = 0;
    int m_thread_count = 4;
    
    mutable std::mutex m_cache_mutex;
    mutable std::mutex m_stats_mutex;
    std::atomic<bool> m_cancelled{false};
    
    AssetStats m_stats;
    std::function<void(float, const std::string&)> m_progress_callback;
    
    // Internal helpers
    std::vector<uint8_t> load_from_bsa(const std::string& asset_path);
    std::vector<uint8_t> load_from_filesystem(const std::string& asset_path);
    BSAInfo load_bsa_info(const std::string& bsa_path);
    void evict_lru();
    void update_cache(const std::string& key, const std::vector<uint8_t>& data);
};

} // namespace sunder