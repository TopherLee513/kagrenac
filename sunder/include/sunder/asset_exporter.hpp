/**
 * @file sunder/include/sunder/asset_exporter.hpp
 * @brief asset exporter.
 */

// sunder/include/sunder/asset_exporter.hpp
#pragma once

#include <string>
#include <vector>
#include <functional>
#include <memory>
#include <cstdint>

namespace sunder {

struct ExportResult {
    bool success = false;
    bool skipped = false;
    std::string output_path;
    std::string message;
    std::string error;
};

struct ExportStats {
    size_t total_files = 0;
    size_t processed_files = 0;
    size_t skipped_files = 0;
    size_t failed_files = 0;
    size_t total_size = 0;
    size_t compressed_size = 0;
    float compression_ratio = 1.0f;
};

/**
 * AssetExporter - Converts various asset types to export formats
 * 
 * Handles:
 *   - NIF → GLTF (meshes)
 *   - DDS/TGA → PNG (textures)
 *   - BIK → OGV/MP4 (videos)
 *   - Fonts, shaders, animations (copy/convert)
 */
class AssetExporter {
public:
    enum class AssetType {
        Unknown,
        NIF,
        KF,
        Texture,
        Audio,
        Font,
        Shader,
        Animation,
        Video
    };

    AssetExporter();
    ~AssetExporter();

    // ─── Configuration ──────────────────────────────────────────────────────
    
    void set_output_dir(const std::string& path);
    void set_overwrite(bool overwrite);
    void set_optimize(bool optimize);
    void set_compress(bool compress, int level = 6);
    void set_max_threads(int threads);
    void set_progress_callback(std::function<void(float)> callback);
    void set_log_callback(std::function<void(const std::string&)> callback);

    // ─── Single Asset Export ──────────────────────────────────────────────
    
    ExportResult export_asset(const std::string& input_path,
                             const std::string& output_path = "",
                             AssetType type = AssetType::Unknown);

    // ─── Batch Export ──────────────────────────────────────────────────────
    
    std::vector<ExportResult> export_batch(
        const std::vector<std::string>& input_paths,
        const std::string& output_subdir = "");

    // ─── Stats ─────────────────────────────────────────────────────────────
    
    ExportStats get_stats() const;
    void clear_stats();

    // ─── Detection ─────────────────────────────────────────────────────────
    
    AssetType detect_type(const std::string& path) const;
    /** Detect by file signature first, using the extension only to distinguish NIF from KF. */
    AssetType detect_type(const std::vector<uint8_t>& data,
                          const std::string& filename_hint = {}) const;
    std::string get_output_path(const std::string& input_path, AssetType type) const;

private:
    struct Impl;
    std::unique_ptr<Impl> pImpl;

    // ─── Internal Export Methods ──────────────────────────────────────────
    
    bool export_nif(const std::vector<uint8_t>& data,
                   const std::string& output_path,
                   ExportResult& result);
    
    bool export_texture(const std::vector<uint8_t>& data,
                       const std::string& output_path,
                       ExportResult& result);
    
    bool export_audio(const std::vector<uint8_t>& data,
                     const std::string& output_path,
                     ExportResult& result);
    
    bool export_font(const std::vector<uint8_t>& data,
                    const std::string& output_path,
                    ExportResult& result);
    
    bool export_shader(const std::vector<uint8_t>& data,
                      const std::string& output_path,
                      ExportResult& result);
    
    bool export_animation(const std::vector<uint8_t>& data,
                         const std::string& output_path,
                         ExportResult& result);
    bool export_kf(const std::vector<uint8_t>& data,
                   const std::string& output_path,
                   ExportResult& result);

    bool export_video(const std::string& input_path,
                      const std::string& output_path,
                      ExportResult& result);

    void log(const std::string& message);
    void report_progress(float progress);
};

} // namespace sunder
