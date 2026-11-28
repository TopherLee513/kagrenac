/**
 * @file keening/include/keening/tes3/world_cache.hpp
 * @brief Persistent cache interface for decoded TES3 world data.
 */

// keening/include/keening/tes3/world_cache.hpp
#pragma once

#include "keening/tes3/world_data.hpp"
#include <string>
#include <vector>
#include <map>
#include <filesystem>

namespace fs = std::filesystem;

namespace keening {

class WorldCache {
public:
    WorldCache(const std::string& cache_dir = "./cache");
    ~WorldCache() = default;

    // ─── Cache Operations ──────────────────────────────────────
    bool load_or_parse(const std::string& plugin_path, tes3::WorldData& world);
    bool save(const std::string& plugin_path, const tes3::WorldData& world);
    bool load(const std::string& plugin_path, tes3::WorldData& world);
    bool is_cached(const std::string& plugin_path) const;
    bool clear(const std::string& plugin_path);
    void clear_all();
    std::vector<std::string> list_entries() const;
    size_t get_cache_size() const;
    const std::string& get_cache_dir() const { return m_cache_dir; }

private:
    std::string m_cache_dir;
    
    std::string get_cache_path(const std::string& plugin_path) const;
    std::string get_plugin_id(const std::string& plugin_path) const;
    bool validate_cache(const std::string& cache_path) const;
};

} // namespace keening