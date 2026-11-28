#pragma once

/**
 * @file sunder/include/sunder/image_converter.hpp
 * @brief Image conversion interfaces for supported Bethesda texture formats.
 */


#include <functional>
#include <string>
#include <vector>
#include <map>
#include <cstdint>

namespace sunder {

struct ImageInfo {
    int width = 0;
    int height = 0;
    int channels = 0;
    int bits_per_pixel = 0;
    size_t file_size = 0;
    std::string format;
    std::string compression;
    bool has_alpha = false;
    bool has_mipmaps = false;
};

struct ImageConversionOptions {
    bool flip_vertical = false;
    bool preserve_alpha = true;
    bool generate_mipmaps = false;
    int quality = 85;
    std::string output_format = "png";
    std::map<std::string, std::string> metadata;
};

class ImageConverter {
public:
    ImageConverter();
    ~ImageConverter() = default;

    // ─── Basic Conversion ──────────────────────────────────────────────────
    
    bool convert_to_png(const std::string& input_path,
                        const std::string& output_path,
                        bool flip_vertical = false);
    
    bool convert_to_png(const std::vector<uint8_t>& data,
                        const std::string& output_path,
                        bool flip_vertical = false);
    
    bool convert(const std::string& input_path,
                 const std::string& output_path,
                 const ImageConversionOptions& options = ImageConversionOptions{});

    // ─── Batch Conversion ──────────────────────────────────────────────────
    
    int batch_convert(const std::string& input_dir,
                      const std::string& output_dir,
                      bool preserve_structure = true,
                      std::function<void(int, int)> progress = nullptr);
    
    int batch_convert(const std::vector<std::string>& input_paths,
                      const std::string& output_dir,
                      std::function<void(int, int)> progress = nullptr);

    // ─── Info ──────────────────────────────────────────────────────────────
    
    ImageInfo get_info(const std::string& input_path);
    ImageInfo get_info(const std::vector<uint8_t>& data);
    
    // ─── Detection ─────────────────────────────────────────────────────────
    
    static bool is_dds_file(const std::string& filepath);
    static bool is_tga_file(const std::string& filepath);
    static bool is_image_file(const std::string& filepath);
    static std::string detect_format(const std::string& path);
    static std::string detect_format_from_data(const std::vector<uint8_t>& data);

    // ─── Texture Atlas ─────────────────────────────────────────────────────
    
    struct AtlasEntry {
        std::string name;
        std::vector<uint8_t> data;
        int width = 0;
        int height = 0;
        int x = 0;
        int y = 0;
    };

    std::string last_error() const { return m_last_error; }
    bool is_available() const { return m_available; }

    bool create_atlas(const std::vector<std::string>& images,
                      const std::string& output_path,
                      std::vector<AtlasEntry>& entries,
                      int max_size = 2048);

private:
    bool m_available = false;
    std::string m_last_error;

    bool load_image(const std::vector<uint8_t>& data,
                    int& width, int& height, int& channels,
                    std::vector<unsigned char>& pixels);
    
    bool write_png(const std::string& output_path,
                   int width, int height,
                   const unsigned char* data,
                   bool flip_vertical);
};

} // namespace sunder