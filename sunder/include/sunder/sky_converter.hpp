/**
 * @file sunder/include/sunder/sky_converter.hpp
 * @brief Conversion helpers for TES sky and environment assets.
 */

// sunder/include/sunder/sky_converter.hpp
#pragma once

#include <string>
#include <vector>
#include <map>

namespace sunder::tes3 {

struct SkyData {
    std::string name;
    std::vector<std::string> layers;  // texture paths
    float rotation_speed = 0.001f;
    float star_density = 1.0f;
    float moon_size = 1.0f;
    float sun_size = 1.0f;
    std::map<std::string, std::string> textures;  // layer → texture_path
};

struct SkyInfo {
    std::string version;
    std::vector<SkyData> skies;
    std::vector<std::string> texture_paths;
    size_t total_textures = 0;
};

class SkyConverter {
public:
    SkyConverter();
    ~SkyConverter();

    // Extract sky textures from BSA
    bool extract_sky_textures(const std::string& bsa_path, const std::string& output_dir);
    
    // Accept already-decoded sky data from an external database layer
    bool set_sky_data(const std::string& plugin_path, SkyInfo& info);
    
    // Convert sky textures to PNG
    bool convert_sky_textures(const std::string& input_dir, const std::string& output_dir);
    
    // Write engine-neutral sky manifest
    bool write_sky_manifest(const SkyInfo& info, const std::string& output_path);
    
    // List all sky textures in BSA
    std::vector<std::string> list_sky_textures(const std::string& bsa_path);
    
private:
    bool m_available = false;
    std::string m_last_error;
};

} // namespace sunder::tes3