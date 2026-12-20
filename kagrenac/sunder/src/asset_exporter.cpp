/**
 * @file sunder/src/asset_exporter.cpp
 * @brief asset exporter.
 */

// sunder/src/asset_exporter.cpp
#include "sunder/asset_exporter.hpp"
#include "sunder/asset_format.hpp"
#include "sunder/nif_converter.hpp"
#include "sunder/kf_converter.hpp"
#include "sunder/image_converter.hpp"
#include "sunder/bik_converter.hpp"

#include <fstream>
#include <filesystem>
#include <iostream>
#include <thread>
#include <chrono>
#include <mutex>
#include <atomic>
#include <algorithm>

namespace fs = std::filesystem;

namespace sunder {

// ─── AssetExporter Implementation ─────────────────────────────────────────

struct AssetExporter::Impl {
    std::string output_dir;
    bool overwrite = false;
    bool optimize = true;
    bool compress = true;
    int compression_level = 6;
    int max_threads = 4;
    std::function<void(float)> progress_callback;
    std::function<void(const std::string&)> log_callback;
    
    // Statistics with thread safety
    std::mutex stats_mutex;
    std::atomic<size_t> total_files{0};
    std::atomic<size_t> processed_files{0};
    std::atomic<size_t> skipped_files{0};
    std::atomic<size_t> failed_files{0};
    std::atomic<size_t> total_size{0};
    std::atomic<size_t> compressed_size{0};
    
    std::atomic<bool> cancelled{false};
};

AssetExporter::AssetExporter() : pImpl(std::make_unique<Impl>()) {}

AssetExporter::~AssetExporter() = default;

void AssetExporter::set_output_dir(const std::string& path) {
    pImpl->output_dir = path;
    fs::create_directories(path);
}

void AssetExporter::set_overwrite(bool overwrite) {
    pImpl->overwrite = overwrite;
}

void AssetExporter::set_optimize(bool optimize) {
    pImpl->optimize = optimize;
}

void AssetExporter::set_compress(bool compress, int level) {
    pImpl->compress = compress;
    pImpl->compression_level = level;
}

void AssetExporter::set_max_threads(int threads) {
    pImpl->max_threads = std::max(1, threads);
}

void AssetExporter::set_progress_callback(std::function<void(float)> callback) {
    pImpl->progress_callback = callback;
}

void AssetExporter::set_log_callback(std::function<void(const std::string&)> callback) {
    pImpl->log_callback = callback;
}

ExportResult AssetExporter::export_asset(const std::string& input_path,
                                        const std::string& output_path,
                                        AssetType type) {
    ExportResult result;
    
    if (type == AssetType::Unknown) type = detect_type(input_path);
    if (type == AssetType::Unknown) {
        result.error = "Unknown asset signature/type for: " + input_path;
        return result;
    }

    std::string out_path = output_path.empty() ? get_output_path(input_path, type) : output_path;
    if (!pImpl->overwrite && fs::exists(out_path)) {
        result.skipped = true;
        result.message = "Skipped (exists): " + out_path;
        std::lock_guard<std::mutex> lock(pImpl->stats_mutex);
        pImpl->skipped_files++;
        return result;
    }

    std::ifstream file(input_path, std::ios::binary);
    if (!file) {
        result.error = "Failed to open: " + input_path;
        std::lock_guard<std::mutex> lock(pImpl->stats_mutex);
        pImpl->failed_files++;
        return result;
    }
    file.seekg(0, std::ios::end);
    const auto end_position = file.tellg();
    if (end_position < 0) {
        result.error = "Failed to determine size: " + input_path;
        return result;
    }
    const size_t file_size = static_cast<size_t>(end_position);
    file.seekg(0, std::ios::beg);
    std::vector<uint8_t> data(file_size);
    file.read(reinterpret_cast<char*>(data.data()), static_cast<std::streamsize>(data.size()));
    if (!file && !data.empty()) {
        result.error = "Failed to read: " + input_path;
        return result;
    }
    file.close();
    
    // Process based on type
    bool success = false;
    
    switch (type) {
        case AssetType::NIF:
            success = export_nif(data, out_path, result);
            break;
        case AssetType::Texture:
            success = export_texture(data, out_path, result);
            break;
        case AssetType::Audio:
            success = export_audio(data, out_path, result);
            break;
        case AssetType::Font:
            success = export_font(data, out_path, result);
            break;
        case AssetType::Shader:
            success = export_shader(data, out_path, result);
            break;
        case AssetType::Animation:
            success = export_animation(data, out_path, result);
            break;
        case AssetType::KF:
            success = export_kf(data, out_path, result);
            break;
        case AssetType::Video:
            success = export_video(input_path, out_path, result);
            break;
        default:
            result.error = "Unsupported asset type";
            return result;
    }
    
    if (success) {
        result.success = true;
        result.output_path = out_path;
        result.message = "Exported: " + out_path;
        
        // Update stats with thread safety
        std::lock_guard<std::mutex> lock(pImpl->stats_mutex);
        pImpl->processed_files++;
        if (fs::exists(out_path)) {
            pImpl->total_size += file_size;
            pImpl->compressed_size += fs::file_size(out_path);
        }
    } else {
        std::lock_guard<std::mutex> lock(pImpl->stats_mutex);
        pImpl->failed_files++;
    }
    
    return result;
}

bool AssetExporter::export_nif(const std::vector<uint8_t>& data,
                              const std::string& output_path,
                              ExportResult& result) {
    // Write NIF data to temporary file
    fs::path temp_path = fs::path(output_path).parent_path() / "temp.nif";
    fs::create_directories(temp_path.parent_path());
    
    std::ofstream temp_file(temp_path, std::ios::binary);
    if (!temp_file) {
        result.error = "Failed to create temporary NIF file";
        return false;
    }
    temp_file.write(reinterpret_cast<const char*>(data.data()), data.size());
    temp_file.close();
    
    // Convert using NIFConverter
    NIFConverter converter;
    NIFConversionOptions options;
    options.export_collision_separate = true;
    options.export_collision_combined = false;
    
    auto progress = [this](float p, const std::string& stage) {
        (void)stage;
        if (pImpl->progress_callback) {
            pImpl->progress_callback(p);
        }
    };
    
    bool success = converter.to_gltf(temp_path.string(), output_path, progress, options);
    
    // Clean up temporary file
    std::error_code ec;
    fs::remove(temp_path, ec);
    
    if (!success) {
        result.error = "NIF to GLTF conversion failed: " + output_path + " - " + converter.last_error();
        return false;
    }
    
    return true;
}

bool AssetExporter::export_texture(const std::vector<uint8_t>& data,
                                  const std::string& output_path,
                                  ExportResult& result) {
    ImageConverter converter;
    
    fs::create_directories(fs::path(output_path).parent_path());
    
    bool success = converter.convert_to_png(data, output_path, false);
    if (!success) {
        result.error = "Texture processing failed: " + output_path + " - " + converter.last_error();
        return false;
    }
    
    return true;
}

bool AssetExporter::export_audio(const std::vector<uint8_t>& data,
                                const std::string& output_path,
                                ExportResult& result) {
    // Audio files - just copy WAV files
    fs::create_directories(fs::path(output_path).parent_path());
    
    std::ofstream file(output_path, std::ios::binary);
    if (!file) {
        result.error = "Failed to write audio: " + output_path;
        return false;
    }
    file.write(reinterpret_cast<const char*>(data.data()), data.size());
    file.close();
    return true;
}

bool AssetExporter::export_font(const std::vector<uint8_t>& data,
                               const std::string& output_path,
                               ExportResult& result) {
    // Fonts are just .ttf files - copy directly
    fs::create_directories(fs::path(output_path).parent_path());
    
    std::ofstream file(output_path, std::ios::binary);
    if (!file) {
        result.error = "Failed to write font: " + output_path;
        return false;
    }
    file.write(reinterpret_cast<const char*>(data.data()), data.size());
    file.close();
    return true;
}

bool AssetExporter::export_shader(const std::vector<uint8_t>& data,
                                 const std::string& output_path,
                                 ExportResult& result) {
    // Shaders can be copied as-is
    fs::create_directories(fs::path(output_path).parent_path());
    
    std::ofstream file(output_path, std::ios::binary);
    if (!file) {
        result.error = "Failed to write shader: " + output_path;
        return false;
    }
    file.write(reinterpret_cast<const char*>(data.data()), data.size());
    file.close();
    return true;
}

bool AssetExporter::export_animation(const std::vector<uint8_t>& data,
                                    const std::string& output_path,
                                    ExportResult& result) {
    // Animation files - for now, just copy them
    fs::create_directories(fs::path(output_path).parent_path());
    
    std::ofstream file(output_path, std::ios::binary);
    if (!file) {
        result.error = "Failed to write animation: " + output_path;
        return false;
    }
    file.write(reinterpret_cast<const char*>(data.data()), data.size());
    file.close();
    return true;
}

bool AssetExporter::export_kf(const std::vector<uint8_t>& data,
                              const std::string& output_path,
                              ExportResult& result) {
    const auto parent_path = fs::path(output_path).parent_path();
    if (!parent_path.empty()) fs::create_directories(parent_path);
    KFConverter converter;
    if (!converter.convert_to_file(data, output_path)) {
        result.error = "KF animation conversion failed: " + converter.last_error();
        return false;
    }
    return true;
}

bool AssetExporter::export_video(const std::string& input_path,
                                 const std::string& output_path,
                                 ExportResult& result) {
    BikConverter converter;
    std::error_code ec;
    const auto parent_path = fs::path(output_path).parent_path();
    if (!parent_path.empty()) fs::create_directories(parent_path, ec);
    if (!converter.convert(input_path, output_path, VideoFormat::OGV, pImpl->progress_callback)) {
        result.error = "BIK/video conversion failed: " + input_path + " -> " + output_path;
        return false;
    }
    return true;
}

std::vector<ExportResult> AssetExporter::export_batch(
    const std::vector<std::string>& input_paths,
    const std::string& output_subdir) {
    
    std::vector<ExportResult> results;
    results.reserve(input_paths.size());
    
    pImpl->total_files = input_paths.size();
    pImpl->processed_files = 0;
    pImpl->skipped_files = 0;
    pImpl->failed_files = 0;
    pImpl->cancelled = false;
    
    // Build base output path
    fs::path base_dir = fs::path(pImpl->output_dir);
    if (!output_subdir.empty()) {
        base_dir /= output_subdir;
    }
    fs::create_directories(base_dir);
    
    // Process files in parallel using thread pool
    #if defined(_OPENMP)
    #pragma omp parallel for if (pImpl->max_threads > 1)
    #endif
    for (int i = 0; i < static_cast<int>(input_paths.size()); ++i) {
        if (pImpl->cancelled) continue;
        
        const auto& path = input_paths[i];
        
        // Determine output path
        fs::path input_path(path);
        std::string output_path = (base_dir / input_path.filename()).string();
        
        // Detect type
        AssetType type = detect_type(path);
        
        // Export
        auto result = export_asset(path, output_path, type);
        
        // Thread-safe result collection
        #if defined(_OPENMP)
        #pragma omp critical
        #endif
        {
            results.push_back(std::move(result));
        }
        
        // Progress callback
        if (pImpl->progress_callback) {
            float progress = static_cast<float>(i + 1) / input_paths.size();
            pImpl->progress_callback(progress);
        }
    }
    
    return results;
}

ExportStats AssetExporter::get_stats() const {
    ExportStats stats;
    std::lock_guard<std::mutex> lock(pImpl->stats_mutex);
    stats.total_files = pImpl->total_files;
    stats.processed_files = pImpl->processed_files;
    stats.skipped_files = pImpl->skipped_files;
    stats.failed_files = pImpl->failed_files;
    stats.total_size = pImpl->total_size;
    stats.compressed_size = pImpl->compressed_size;
    
    if (pImpl->total_size > 0) {
        stats.compression_ratio = static_cast<float>(pImpl->compressed_size) / pImpl->total_size;
    }
    
    return stats;
}

void AssetExporter::clear_stats() {
    std::lock_guard<std::mutex> lock(pImpl->stats_mutex);
    pImpl->total_files = 0;
    pImpl->processed_files = 0;
    pImpl->skipped_files = 0;
    pImpl->failed_files = 0;
    pImpl->total_size = 0;
    pImpl->compressed_size = 0;
}

AssetExporter::AssetType AssetExporter::detect_type(const std::string& path) const {
    std::ifstream file(path, std::ios::binary);
    if (file) {
        file.seekg(0, std::ios::end);
        const auto length = file.tellg();
        if (length > 0) {
            file.seekg(0, std::ios::beg);
            const size_t header_size = std::min<size_t>(static_cast<size_t>(length), 256);
            std::vector<uint8_t> data(header_size);
            file.read(reinterpret_cast<char*>(data.data()), static_cast<std::streamsize>(data.size()));
            if (file) {
                const auto type = detect_type(data, path);
                if (type != AssetType::Unknown) return type;
            }
        }
    }
    fs::path p(path);
    std::string ext = p.extension().string();
    
    // Convert to lowercase
    for (char& c : ext) {
        c = std::tolower(static_cast<unsigned char>(c));
    }
    
    if (ext == ".nif" || ext == ".kf") {
        return ext == ".kf" ? AssetType::KF : AssetType::NIF;
    } else if (ext == ".dds" || ext == ".png" || ext == ".jpg" || ext == ".jpeg" ||
               ext == ".tga" || ext == ".bmp" || ext == ".gif" || ext == ".webp") {
        return AssetType::Texture;
    } else if (ext == ".wav" || ext == ".mp3" || ext == ".ogg" || ext == ".flac" ||
               ext == ".aiff" || ext == ".aif") {
        return AssetType::Audio;
    } else if (ext == ".ttf" || ext == ".otf" || ext == ".woff" || ext == ".woff2") {
        return AssetType::Font;
    } else if (ext == ".glsl" || ext == ".vert" || ext == ".frag" || ext == ".comp" ||
               ext == ".geom" || ext == ".tesc" || ext == ".tese") {
        return AssetType::Shader;
    } else if (ext == ".bik") {
        return AssetType::Video;
    } else if (ext == ".anim" || ext == ".fbx" || ext == ".dae" || ext == ".bvh") {
        return AssetType::Animation;
    }
    
    return AssetType::Unknown;
}

AssetExporter::AssetType AssetExporter::detect_type(const std::vector<uint8_t>& data,
                                                    const std::string& filename_hint) const {
    switch (AssetFormatDetector::detect(data, filename_hint)) {
    case AssetFormat::BIK: return AssetType::Video;
    case AssetFormat::NIF: return AssetType::NIF;
    case AssetFormat::KF: return AssetType::KF;
    case AssetFormat::DDS:
    case AssetFormat::TGA: return AssetType::Texture;
    default: break; // BSA archives are parsed by BSAScanner, not exported as one asset.
    }

    fs::path path(filename_hint);
    std::string ext = path.extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    if (ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".bmp" ||
        ext == ".gif" || ext == ".webp") return AssetType::Texture;
    if (ext == ".wav" || ext == ".mp3" || ext == ".ogg" || ext == ".flac" ||
        ext == ".aiff" || ext == ".aif") return AssetType::Audio;
    if (ext == ".ttf" || ext == ".otf" || ext == ".woff" || ext == ".woff2") return AssetType::Font;
    if (ext == ".glsl" || ext == ".vert" || ext == ".frag" || ext == ".comp" ||
        ext == ".geom" || ext == ".tesc" || ext == ".tese") return AssetType::Shader;
    if (ext == ".anim" || ext == ".fbx" || ext == ".dae" || ext == ".bvh") return AssetType::Animation;
    return AssetType::Unknown;
}

std::string AssetExporter::get_output_path(const std::string& input_path, 
                                          AssetType type) const {
    fs::path input(input_path);
    std::string stem = input.stem().string();
    
    std::string extension;
    switch (type) {
        case AssetType::NIF:
            extension = ".gltf";
            break;
        case AssetType::Texture:
            extension = ".png";
            break;
        case AssetType::Audio:
            extension = ".wav";
            break;
        case AssetType::Font:
            extension = ".ttf";
            break;
        case AssetType::Shader:
            extension = ".shader";
            break;
        case AssetType::Animation:
            extension = ".anim";
            break;
        case AssetType::KF:
            extension = ".gltf";
            break;
        case AssetType::Video:
            extension = ".ogv";
            break;
        default:
            extension = ".bin";
            break;
    }
    
    return (fs::path(pImpl->output_dir) / (stem + extension)).string();
}

void AssetExporter::log(const std::string& message) {
    if (pImpl->log_callback) {
        pImpl->log_callback(message);
    }
}

void AssetExporter::report_progress(float progress) {
    if (pImpl->progress_callback) {
        pImpl->progress_callback(progress);
    }
}

} // namespace sunder
