/**
 * @file sunder/src/stream_loader.cpp
 * @brief stream loader.
 */

// sunder/src/stream_loader.cpp
#include "console_output.hpp"
#include "sunder/stream_loader.hpp"
#include "sunder/bsa_reader.hpp"

#include <iostream>
#include <fstream>
#include <algorithm>
#include <filesystem>
#include <regex>

namespace fs = std::filesystem;

namespace sunder {

StreamLoader::StreamLoader() = default;

// ─── Configuration ────────────────────────────────────────────────────────

void StreamLoader::set_bsa_path(const std::string& path) {
    m_bsa_path = path;
}

void StreamLoader::add_search_path(const std::string& path) {
    m_search_paths.push_back(path);
}

void StreamLoader::set_extract_path(const std::string& path) {
    m_extract_path = path;
    if (!m_extract_path.empty()) {
        fs::create_directories(m_extract_path);
    }
}

// ─── Asset Loading ──────────────────────────────────────────────────────

std::vector<uint8_t> StreamLoader::load(const std::string& asset_path) {
    // Check if already loaded
    auto it = m_loaded_assets.find(asset_path);
    if (it != m_loaded_assets.end()) {
        return it->second;
    }
    
    std::vector<uint8_t> data;
    
    // Try BSA first
    data = load_from_bsa(asset_path);
    if (!data.empty()) {
        m_loaded_assets[asset_path] = data;
        return data;
    }
    
    // Try filesystem
    data = load_from_filesystem(asset_path);
    if (!data.empty()) {
        m_loaded_assets[asset_path] = data;
        return data;
    }
    
    return {};
}

bool StreamLoader::exists(const std::string& asset_path) const {
    // Check loaded assets
    if (m_loaded_assets.find(asset_path) != m_loaded_assets.end()) {
        return true;
    }
    
    // Check BSA files list
    for (const auto& file : m_bsa_files) {
        if (file == asset_path || normalize_path(file) == normalize_path(asset_path)) {
            return true;
        }
    }
    
    // Check filesystem
    for (const auto& search_path : m_search_paths) {
        fs::path candidate = fs::path(search_path) / asset_path;
        if (fs::exists(candidate)) {
            return true;
        }
    }
    
    return false;
}

std::vector<std::string> StreamLoader::find_files(const std::string& pattern) const {
    std::vector<std::string> results;
    std::regex regex_pattern(pattern, std::regex::icase);
    
    for (const auto& file : m_bsa_files) {
        if (std::regex_search(file, regex_pattern)) {
            results.push_back(file);
        }
    }
    
    return results;
}

std::vector<std::string> StreamLoader::list_files() const {
    return m_bsa_files;
}

std::vector<std::string> StreamLoader::list_loose_files() const {
    std::vector<std::string> results;
    
    for (const auto& search_path : m_search_paths) {
        if (!fs::exists(search_path) || !fs::is_directory(search_path)) {
            continue;
        }
        
        for (const auto& entry : fs::recursive_directory_iterator(search_path)) {
            if (entry.is_regular_file()) {
                fs::path rel = fs::relative(entry.path(), search_path);
                results.push_back(rel.generic_string());
            }
        }
    }
    
    return results;
}

// ─── Extraction ──────────────────────────────────────────────────────────

bool StreamLoader::extract(const std::string& asset_path, const std::string& output_path) {
    auto data = load(asset_path);
    if (data.empty()) {
        return false;
    }
    
    std::string out_path = output_path;
    if (out_path.empty()) {
        out_path = fs::path(m_extract_path) / asset_path;
    }
    
    fs::create_directories(fs::path(out_path).parent_path());
    
    std::ofstream file(out_path, std::ios::binary);
    if (!file.is_open()) {
        return false;
    }
    
    file.write(reinterpret_cast<const char*>(data.data()), data.size());
    file.close();
    
    return true;
}

size_t StreamLoader::extract_all(const std::string& pattern, const std::string& output_path) {
    auto files = find_files(pattern);
    size_t extracted = 0;
    
    std::string out_path = output_path.empty() ? m_extract_path : output_path;
    if (out_path.empty()) {
        out_path = "./extracted";
    }
    fs::create_directories(out_path);
    
    for (const auto& file : files) {
        if (extract(file, fs::path(out_path) / file)) {
            extracted++;
        }
    }
    
    return extracted;
}

size_t StreamLoader::extract_folder(const std::string& folder, const std::string& output_path) {
    std::string pattern = "^" + folder + ".*";
    return extract_all(pattern, output_path);
}

// ─── Streaming ──────────────────────────────────────────────────────────

bool StreamLoader::open() {
    if (m_bsa_path.empty()) {
        std::cerr << "BSA path not set\n";
        return false;
    }
    
    // Clean the path - remove quotes and normalize
    std::string clean_path = m_bsa_path;
    if (clean_path.size() >= 2) {
        if ((clean_path.front() == '"' && clean_path.back() == '"') ||
            (clean_path.front() == '\'' && clean_path.back() == '\'')) {
            clean_path = clean_path.substr(1, clean_path.size() - 2);
        }
    }
    
    // Normalize path separators
    std::replace(clean_path.begin(), clean_path.end(), '\\', '/');
    
    // Check if file exists
    std::error_code ec;
    if (!fs::exists(clean_path, ec)) {
        std::cerr << "BSA file does not exist: " << clean_path << "\n";
        return false;
    }
    
    auto info = BSAScanner::scan(clean_path);
    if (info.files.empty()) {
        std::cerr << "Failed to open BSA: " << clean_path << "\n";
        return false;
    }
    
    m_bsa_files.clear();
    m_archive = std::move(info);
    for (const auto& file : m_archive.files) {
        m_bsa_files.push_back(file.name);
    }
    
    m_is_open = true;
    kagrenac::console_output() << "BSA opened: " << clean_path << " (" << m_bsa_files.size() << " files)\n";
    
    return true;
}

void StreamLoader::close() {
    m_bsa_files.clear();
    m_archive = {};
    m_loaded_assets.clear();
    m_is_open = false;
}

// ─── Internal Methods ────────────────────────────────────────────────────

std::vector<uint8_t> StreamLoader::load_from_bsa(const std::string& asset_path) {
    if (m_bsa_path.empty()) {
        return {};
    }
    
    if (m_is_open && m_archive.num_files > 0) return BSAScanner::extract(m_archive, asset_path);
    return BSAScanner::extract(m_bsa_path, asset_path);
}

std::vector<uint8_t> StreamLoader::load_from_filesystem(const std::string& asset_path) {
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

std::string StreamLoader::resolve_path(const std::string& asset_path) const {
    std::string normalized = normalize_path(asset_path);
    
    // Search BSA files
    for (const auto& file : m_bsa_files) {
        if (normalize_path(file) == normalized) {
            return file;
        }
    }
    
    return asset_path;
}

std::string StreamLoader::normalize_path(const std::string& path) const {
    std::string result = path;
    
    // Convert to lower case
    for (char& c : result) {
        c = std::tolower(static_cast<unsigned char>(c));
    }
    
    // Convert backslashes to forward slashes
    std::replace(result.begin(), result.end(), '\\', '/');
    
    return result;
}

} // namespace sunder