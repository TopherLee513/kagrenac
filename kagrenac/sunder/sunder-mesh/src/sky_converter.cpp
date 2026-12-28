/**
 * @file sunder/src/sky_converter.cpp
 * @brief sky converter.
 */

// sunder/src/sky_converter.cpp
#include "console_output.hpp"
#include "sunder/sky_converter.hpp"
#include "sunder/bsa_reader.hpp"
#include "sunder/image_converter.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
#include <regex>

namespace fs = std::filesystem;

namespace sunder::tes3 {

using json = nlohmann::json;

SkyConverter::SkyConverter() {
    m_available = true;
}

SkyConverter::~SkyConverter() = default;

std::vector<std::string> SkyConverter::list_sky_textures(const std::string& bsa_path) {
    std::vector<std::string> results;
    
    auto files = BSAScanner::list_files(bsa_path);
    std::regex sky_pattern(R"(textures\\(sky|tx_sky_|clouds).*\.(dds|tga))", std::regex::icase);
    
    for (const auto& file : files) {
        if (std::regex_search(file, sky_pattern)) {
            results.push_back(file);
        }
    }
    
    return results;
}

bool SkyConverter::extract_sky_textures(const std::string& bsa_path, const std::string& output_dir) {
    if (!fs::exists(bsa_path)) {
        m_last_error = "BSA not found: " + bsa_path;
        return false;
    }
    
    fs::create_directories(output_dir);
    
    auto sky_files = list_sky_textures(bsa_path);
    if (sky_files.empty()) {
        m_last_error = "No sky textures found in BSA";
        return false;
    }
    
    ImageConverter converter;
    size_t extracted = 0;
    
    for (const auto& file : sky_files) {
        auto data = BSAScanner::extract(bsa_path, file);
        if (!data.empty()) {
            std::string output_name = fs::path(file).stem().string() + ".png";
            fs::path output_path = fs::path(output_dir) / output_name;
            fs::create_directories(output_path.parent_path());
            
            // Write temp file for conversion
            fs::path temp = fs::temp_directory_path() / fs::path(file).filename();
            std::ofstream temp_file(temp, std::ios::binary);
            temp_file.write(reinterpret_cast<const char*>(data.data()), data.size());
            temp_file.close();
            
            if (converter.convert_to_png(temp.string(), output_path.string(), false)) {
                extracted++;
            }
            fs::remove(temp);
        }
    }
    
    kagrenac::console_output() << "Extracted " << extracted << " sky textures to " << output_dir << "\n";
    return extracted > 0;
}

bool SkyConverter::set_sky_data(const std::string& plugin_path, SkyInfo& info) {
    (void)plugin_path;
    m_last_error = "Sky record parsing belongs to Keening; provide structured sky data to Sunder.";
    info = SkyInfo{};
    return false;
}

bool SkyConverter::convert_sky_textures(const std::string& input_dir, const std::string& output_dir) {
    if (!fs::exists(input_dir)) {
        m_last_error = "Input directory not found: " + input_dir;
        return false;
    }
    
    fs::create_directories(output_dir);
    
    ImageConverter converter;
    size_t converted = 0;
    
    for (const auto& entry : fs::recursive_directory_iterator(input_dir)) {
        if (!entry.is_regular_file()) continue;
        std::string ext = entry.path().extension().string();
        std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
        if (ext != ".dds" && ext != ".tga") continue;
        
        std::string output_name = entry.path().stem().string() + ".png";
        fs::path output_path = fs::path(output_dir) / output_name;
        
        if (converter.convert_to_png(entry.path().string(), output_path.string(), false)) {
            converted++;
        }
    }
    
    return converted > 0;
}

bool SkyConverter::write_sky_manifest(const SkyInfo& info, const std::string& output_path) {
    json root;
    root["version"] = info.version;
    root["skies"] = json::array();
    
    for (const auto& sky : info.skies) {
        json j;
        j["name"] = sky.name;
        j["rotation_speed"] = sky.rotation_speed;
        j["star_density"] = sky.star_density;
        j["moon_size"] = sky.moon_size;
        j["sun_size"] = sky.sun_size;
        j["textures"] = sky.textures;
        root["skies"].push_back(j);
    }
    
    std::ofstream file(output_path);
    if (!file.is_open()) {
        m_last_error = "Failed to open: " + output_path;
        return false;
    }
    file << root.dump(2);
    return true;
}

} // namespace sunder::tes3