/**
 * @file sunder/src/image_converter.cpp
 * @brief image converter.
 */

// sunder/src/image_converter.cpp
#include "sunder/image_converter.hpp"
#include "sunder/dds_decoder.hpp"
#include "sunder/tga_decoder.hpp"

#include <stb_image_write.h>

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <vector>
#include <cstring>

namespace fs = std::filesystem;

namespace sunder {

namespace {

std::string detect_ext(const std::string& path) {
    std::string ext = fs::path(path).extension().string();
    if (!ext.empty() && ext[0] == '.') ext.erase(0, 1);
    std::transform(ext.begin(), ext.end(), ext.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return ext;
}

} // namespace

ImageConverter::ImageConverter() {
    m_available = true;
    m_last_error.clear();
}

bool ImageConverter::load_image(const std::vector<uint8_t>& data,
                                int& width, int& height, int& channels,
                                std::vector<unsigned char>& pixels) {
    width = height = channels = 0;
    pixels.clear();

    std::vector<uint8_t> rgba;
    
    if (is_dds(data)) {
        if (!decode_dds(data, width, height, channels, rgba)) {
            m_last_error = "Failed to decode DDS";
            return false;
        }
    } else if (is_tga(data)) {
        if (!decode_tga(data, width, height, channels, rgba)) {
            m_last_error = "Failed to decode TGA";
            return false;
        }
    } else {
        m_last_error = "Unsupported format (only DDS/TGA supported)";
        return false;
    }

    pixels.assign(rgba.begin(), rgba.end());
    m_last_error.clear();
    return true;
}

bool ImageConverter::write_png(const std::string& output_path,
                               int width, int height,
                               const unsigned char* data,
                               bool flip_vertical) {
    // Create output directory
    fs::create_directories(fs::path(output_path).parent_path());

    int stride = width * 4;
    
    if (flip_vertical) {
        // Flip vertically
        std::vector<unsigned char> flipped(width * height * 4);
        for (int y = 0; y < height; ++y) {
            std::memcpy(
                flipped.data() + (height - 1 - y) * stride,
                data + y * stride,
                stride
            );
        }
        if (stbi_write_png(output_path.c_str(), width, height, 4, flipped.data(), stride) == 0) {
            m_last_error = "STB PNG write failed";
            return false;
        }
    } else {
        if (stbi_write_png(output_path.c_str(), width, height, 4, data, stride) == 0) {
            m_last_error = "STB PNG write failed";
            return false;
        }
    }

    m_last_error.clear();
    return true;
}

bool ImageConverter::convert_to_png(const std::vector<uint8_t>& data,
                                     const std::string& output_path,
                                     bool flip_vertical) {
    int width, height, channels;
    std::vector<unsigned char> pixels;
    
    if (!load_image(data, width, height, channels, pixels)) {
        return false;
    }

    return write_png(output_path, width, height, pixels.data(), flip_vertical);
}

bool ImageConverter::convert_to_png(const std::string& input_path,
                                     const std::string& output_path,
                                     bool flip_vertical) {
    std::ifstream file(input_path, std::ios::binary);
    if (!file.is_open()) {
        m_last_error = "Cannot open: " + input_path;
        return false;
    }
    
    file.seekg(0, std::ios::end);
    const auto size = static_cast<size_t>(file.tellg());
    file.seekg(0);
    
    std::vector<uint8_t> data(size);
    if (size > 0) {
        file.read(reinterpret_cast<char*>(data.data()), static_cast<std::streamsize>(size));
    }
    file.close();
    
    return convert_to_png(data, output_path, flip_vertical);
}

bool ImageConverter::convert(const std::string& input_path,
                             const std::string& output_path,
                             const ImageConversionOptions& options) {
    std::ifstream file(input_path, std::ios::binary);
    if (!file.is_open()) {
        m_last_error = "Cannot open: " + input_path;
        return false;
    }
    
    file.seekg(0, std::ios::end);
    const auto size = static_cast<size_t>(file.tellg());
    file.seekg(0);
    
    std::vector<uint8_t> data(size);
    if (size > 0) {
        file.read(reinterpret_cast<char*>(data.data()), static_cast<std::streamsize>(size));
    }
    file.close();

    std::string out = output_path;
    const std::string fmt = options.output_format.empty() ? "png" : options.output_format;
    if (fmt != "png" && fs::path(out).extension().empty()) {
        out += "." + fmt;
    }

    return convert_to_png(data, out, options.flip_vertical);
}

ImageInfo ImageConverter::get_info(const std::string& input_path) {
    ImageInfo info;
    std::ifstream file(input_path, std::ios::binary);
    if (!file.is_open()) {
        m_last_error = "Cannot open: " + input_path;
        return info;
    }
    
    file.seekg(0, std::ios::end);
    info.file_size = static_cast<size_t>(file.tellg());
    file.seekg(0);
    
    std::vector<uint8_t> data(info.file_size);
    if (info.file_size > 0) {
        file.read(reinterpret_cast<char*>(data.data()), 
                  static_cast<std::streamsize>(info.file_size));
    }
    file.close();
    
    return get_info(data);
}

ImageInfo ImageConverter::get_info(const std::vector<uint8_t>& data) {
    ImageInfo info;
    info.file_size = data.size();

    if (is_dds(data)) {
        if (data.size() < 4 + sizeof(DDSHeader)) {
            m_last_error = "Truncated DDS";
            return info;
        }
        DDSHeader hdr{};
        std::memcpy(&hdr, data.data() + 4, sizeof(DDSHeader));
        info.width = static_cast<int>(hdr.width);
        info.height = static_cast<int>(hdr.height);
        info.channels = 4;
        info.bits_per_pixel = 32;
        info.format = "dds";
        info.has_alpha = true;
        info.has_mipmaps = hdr.mipMapCount > 1;
        
        if (hdr.ddspf.flags & DDPF_FOURCC) {
            switch (hdr.ddspf.fourCC) {
                case FOURCC_DXT1: info.compression = "DXT1"; break;
                case FOURCC_DXT3: info.compression = "DXT3"; break;
                case FOURCC_DXT5: info.compression = "DXT5"; break;
                default: info.compression = "FOURCC"; break;
            }
        } else {
            info.compression = "uncompressed";
            info.bits_per_pixel = static_cast<int>(hdr.ddspf.rgbBitCount);
        }
        m_last_error.clear();
        return info;
    }

    if (is_tga(data)) {
        info.width = data[12] | (data[13] << 8);
        info.height = data[14] | (data[15] << 8);
        info.bits_per_pixel = data[16];
        info.channels = info.bits_per_pixel / 8;
        info.format = "tga";
        info.has_alpha = (info.channels == 4 || info.bits_per_pixel == 16);
        info.has_mipmaps = false;
        info.compression = (data[2] == 10 || data[2] == 11) ? "RLE" : "uncompressed";
        m_last_error.clear();
        return info;
    }

    m_last_error = "Unknown format";
    return info;
}

bool ImageConverter::is_dds_file(const std::string& filepath) {
    return detect_ext(filepath) == "dds";
}

bool ImageConverter::is_tga_file(const std::string& filepath) {
    return detect_ext(filepath) == "tga";
}

bool ImageConverter::is_image_file(const std::string& filepath) {
    static const char* exts[] = {
        "dds", "tga", "png", "jpg", "jpeg", "bmp", "gif"
    };
    const std::string e = detect_ext(filepath);
    for (const char* x : exts) {
        if (e == x) return true;
    }
    return false;
}

std::string ImageConverter::detect_format(const std::string& path) {
    const std::string e = detect_ext(path);
    if (e == "jpg") return "jpeg";
    return e.empty() ? "unknown" : e;
}

std::string ImageConverter::detect_format_from_data(const std::vector<uint8_t>& data) {
    if (data.size() < 4) return "unknown";
    if (is_dds(data)) return "dds";
    if (is_tga(data)) return "tga";
    if (data[0] == 0x89 && data[1] == 'P' && data[2] == 'N' && data[3] == 'G') return "png";
    if (data[0] == 0xFF && data[1] == 0xD8) return "jpeg";
    if (data[0] == 'B' && data[1] == 'M') return "bmp";
    if (data[0] == 'G' && data[1] == 'I' && data[2] == 'F') return "gif";
    return "unknown";
}

int ImageConverter::batch_convert(const std::string& input_dir,
                                   const std::string& output_dir,
                                   bool preserve_structure,
                                   std::function<void(int, int)> progress) {
    if (!fs::is_directory(input_dir)) return 0;

    std::vector<fs::path> files;
    for (const auto& e : fs::recursive_directory_iterator(input_dir)) {
        if (e.is_regular_file() && is_image_file(e.path().string())) {
            files.push_back(e.path());
        }
    }

    int converted = 0;
    const int total = static_cast<int>(files.size());
    for (int i = 0; i < total; ++i) {
        const auto& in = files[static_cast<size_t>(i)];
        fs::path out;
        if (preserve_structure) {
            auto rel = fs::relative(in, input_dir);
            out = fs::path(output_dir) / rel.parent_path() / (rel.stem().string() + ".png");
        } else {
            out = fs::path(output_dir) / (in.stem().string() + ".png");
        }
        if (convert_to_png(in.string(), out.string())) {
            ++converted;
        }
        if (progress) progress(i + 1, total);
    }
    return converted;
}

int ImageConverter::batch_convert(const std::vector<std::string>& input_paths,
                                   const std::string& output_dir,
                                   std::function<void(int, int)> progress) {
    int converted = 0;
    const int total = static_cast<int>(input_paths.size());
    for (int i = 0; i < total; ++i) {
        const auto& in = input_paths[static_cast<size_t>(i)];
        fs::path out = fs::path(output_dir) / (fs::path(in).stem().string() + ".png");
        if (convert_to_png(in, out.string())) {
            ++converted;
        }
        if (progress) progress(i + 1, total);
    }
    return converted;
}

bool ImageConverter::create_atlas(const std::vector<std::string>& /*images*/,
                                   const std::string& /*output_path*/,
                                   std::vector<AtlasEntry>& /*entries*/,
                                   int /*max_size*/) {
    m_last_error = "Atlas generation not yet implemented";
    return false;
}

} // namespace sunder