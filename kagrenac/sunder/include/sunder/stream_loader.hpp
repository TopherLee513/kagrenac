/**
 * @file sunder/include/sunder/stream_loader.hpp
 * @brief stream loader.
 */

// sunder/include/sunder/stream_loader.hpp
#pragma once

#include "sunder/bsa_reader.hpp"
#include <string>
#include <vector>
#include <map>
#include <functional>

namespace sunder {

/**
 * StreamLoader - On-demand asset loading from BSA and filesystem
 * 
 * Provides a unified interface for loading assets from:
 *   - BSA archives (Morrowind.bsa)
 *   - Filesystem (loose files in Data Files)
 * 
 * Assets are loaded on-demand, not all at once.
 */
class StreamLoader {
public:
    StreamLoader();
    ~StreamLoader() = default;

    // ─── Configuration ──────────────────────────────────────────────────────
    
    /** Set BSA file path (e.g., "Morrowind.bsa") */
    void set_bsa_path(const std::string& path);
    
    /** Add a filesystem search path (e.g., "Data Files") */
    void add_search_path(const std::string& path);
    
    /** Set extraction path for extracted files */
    void set_extract_path(const std::string& path);

    // ─── Asset Loading ─────────────────────────────────────────────────────
    
    /** Load an asset from BSA or filesystem */
    std::vector<uint8_t> load(const std::string& asset_path);
    
    /** Check if an asset exists */
    bool exists(const std::string& asset_path) const;
    
    /** Get all files matching a pattern */
    std::vector<std::string> find_files(const std::string& pattern) const;
    
    /** List all files in the BSA */
    std::vector<std::string> list_files() const;
    
    /** List all loose files in search paths */
    std::vector<std::string> list_loose_files() const;

    // ─── Extraction ───────────────────────────────────────────────────────
    
    /** Extract a file from BSA to disk */
    bool extract(const std::string& asset_path, const std::string& output_path = "");
    
    /** Extract all files matching a pattern */
    size_t extract_all(const std::string& pattern = ".*", const std::string& output_path = "");
    
    /** Extract all files in a folder */
    size_t extract_folder(const std::string& folder, const std::string& output_path = "");

    // ─── Streaming ────────────────────────────────────────────────────────
    
    /** Open the BSA for streaming */
    bool open();
    
    /** Close the BSA */
    void close();
    
    /** Check if BSA is open */
    bool is_open() const { return m_is_open; }

    // ─── Statistics ──────────────────────────────────────────────────────
    
    /** Get total files in BSA */
    size_t get_bsa_file_count() const { return m_bsa_files.size(); }
    
    /** Get number of loaded assets */
    size_t get_loaded_count() const { return m_loaded_assets.size(); }

private:
    // ─── Internal State ────────────────────────────────────────────────────
    
    std::string m_bsa_path;
    std::vector<std::string> m_search_paths;
    std::string m_extract_path;
    
    std::vector<std::string> m_bsa_files;
    BSAInfo m_archive;
    std::map<std::string, std::vector<uint8_t>> m_loaded_assets;
    bool m_is_open = false;
    
    // ─── Internal Methods ──────────────────────────────────────────────────
    
    /** Load from BSA */
    std::vector<uint8_t> load_from_bsa(const std::string& asset_path);
    
    /** Load from filesystem */
    std::vector<uint8_t> load_from_filesystem(const std::string& asset_path);
    
    /** Resolve asset path (handle case insensitivity) */
    std::string resolve_path(const std::string& asset_path) const;
    
    /** Normalize path separators */
    std::string normalize_path(const std::string& path) const;
};

} // namespace sunder