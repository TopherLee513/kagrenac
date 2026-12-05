/**
 * @file keening/src/tes3/world_cache.cpp
 * @brief world cache.
 */

// keening/src/tes3/world_cache.cpp
#include "console_output.hpp"
#include "keening/tes3/world_cache.hpp"
#include <algorithm>
#include "keening/tes3/record_parser.hpp"
#include "keening/tes3/world_serializer.hpp"

#include <iostream>
#include <filesystem>

namespace fs = std::filesystem;

namespace keening {

WorldCache::WorldCache(const std::string& cache_dir) 
    : m_cache_dir(cache_dir) {
    if (!fs::exists(m_cache_dir)) {
        fs::create_directories(m_cache_dir);
    }
}

bool WorldCache::load_or_parse(const std::string& plugin_path, tes3::WorldData& world) {
    if (load(plugin_path, world)) {
        kagrenac::console_output() << "[Cache] Loaded from cache: " << plugin_path << "\n";
        return true;
    }
    
    kagrenac::console_output() << "[Cache] Not in cache, parsing: " << plugin_path << "\n";
    
    tes3::RecordParser parser;
    if (!parser.parse_all(plugin_path, world)) {
        std::cerr << "[Cache] Failed to parse: " << plugin_path << "\n";
        return false;
    }
    
    save(plugin_path, world);
    kagrenac::console_output() << "[Cache] Parsed and cached: " << plugin_path << "\n";
    
    return true;
}

bool WorldCache::save(const std::string& plugin_path, const tes3::WorldData& world) {
    std::string cache_path = get_cache_path(plugin_path);
    fs::create_directories(fs::path(cache_path).parent_path());
    
    tes3::WorldSerializer serializer;
    if (!serializer.serialize_binary(world, cache_path)) {
        std::cerr << "[Cache] Failed to save: " << cache_path << "\n";
        return false;
    }
    
    return true;
}

bool WorldCache::load(const std::string& plugin_path, tes3::WorldData& world) {
    std::string cache_path = get_cache_path(plugin_path);
    
    if (!fs::exists(cache_path)) {
        return false;
    }
    
    if (!validate_cache(cache_path)) {
        std::cerr << "[Cache] Invalid cache, removing: " << cache_path << "\n";
        fs::remove(cache_path);
        return false;
    }
    
    tes3::WorldSerializer serializer;
    if (!serializer.deserialize_binary(cache_path, world)) {
        std::cerr << "[Cache] Failed to load: " << cache_path << "\n";
        return false;
    }
    
    return true;
}

bool WorldCache::is_cached(const std::string& plugin_path) const {
    std::string cache_path = get_cache_path(plugin_path);
    return fs::exists(cache_path) && validate_cache(cache_path);
}

bool WorldCache::clear(const std::string& plugin_path) {
    std::string cache_path = get_cache_path(plugin_path);
    if (fs::exists(cache_path)) {
        fs::remove(cache_path);
        return true;
    }
    return false;
}

void WorldCache::clear_all() {
    if (!fs::exists(m_cache_dir)) {
        return;
    }
    
    for (const auto& entry : fs::directory_iterator(m_cache_dir)) {
        if (entry.is_regular_file()) {
            std::string ext = entry.path().extension().string();
            if (ext == ".bin") {
                fs::remove(entry.path());
            }
        }
    }
    
    kagrenac::console_output() << "[Cache] Cleared all cache\n";
}

std::vector<std::string> WorldCache::list_entries() const {
    std::vector<std::string> entries;
    
    if (!fs::exists(m_cache_dir)) {
        return entries;
    }
    
    for (const auto& entry : fs::directory_iterator(m_cache_dir)) {
        if (entry.is_regular_file() && entry.path().extension() == ".bin") {
            std::string name = entry.path().stem().string();
            entries.push_back(name);
        }
    }
    
    std::sort(entries.begin(), entries.end());
    return entries;
}

size_t WorldCache::get_cache_size() const {
    size_t total = 0;
    
    if (!fs::exists(m_cache_dir)) {
        return 0;
    }
    
    for (const auto& entry : fs::recursive_directory_iterator(m_cache_dir)) {
        if (entry.is_regular_file()) {
            total += fs::file_size(entry.path());
        }
    }
    
    return total;
}

std::string WorldCache::get_cache_path(const std::string& plugin_path) const {
    std::string id = get_plugin_id(plugin_path);
    return (fs::path(m_cache_dir) / (id + ".bin")).string();
}

std::string WorldCache::get_plugin_id(const std::string& plugin_path) const {
    fs::path p(plugin_path);
    std::string id = p.stem().string();
    
    for (char& c : id) {
        if (!std::isalnum(c) && c != '_') {
            c = '_';
        }
    }
    
    return id;
}

bool WorldCache::validate_cache(const std::string& cache_path) const {
    if (!fs::exists(cache_path)) {
        return false;
    }
    
    std::error_code ec;
    size_t size = fs::file_size(cache_path, ec);
    if (ec || size == 0) {
        return false;
    }
    
    std::ifstream file(cache_path, std::ios::binary);
    if (!file.is_open()) {
        return false;
    }
    
    uint32_t magic = 0;
    file.read(reinterpret_cast<char*>(&magic), 4);
    file.close();
    
    return magic == tes3::WorldSerializer::MAGIC;
}

} // namespace keening