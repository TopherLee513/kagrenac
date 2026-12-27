/**
 * @file kagrenac/workshop/include/vivec/trackers.hpp
 * @brief Progress and task tracking data structures used by Vivec commands.
 */

// kagrenac/workshop/include/vivec/trackers.hpp
#pragma once

#include <string>
#include <vector>
#include <map>
#include <set>
#include <filesystem>
#include <nlohmann/json.hpp>
#include <chrono>

namespace fs = std::filesystem;

namespace vivec {

// ============================================================================
// Base Tracker
// ============================================================================

struct TrackerStats {
    size_t total = 0;
    size_t completed = 0;
    size_t failed = 0;
    size_t skipped = 0;
    std::chrono::steady_clock::time_point start_time;
    std::chrono::steady_clock::time_point end_time;
    
    float progress() const {
        return total > 0 ? static_cast<float>(completed) / total : 0.0f;
    }
    
    nlohmann::json to_json() const {
        nlohmann::json j;
        j["total"] = total;
        j["completed"] = completed;
        j["failed"] = failed;
        j["skipped"] = skipped;
        j["progress"] = progress();
        return j;
    }
};

class BaseTracker {
public:
    BaseTracker(const std::string& name) : m_name(name) {
        m_stats.start_time = std::chrono::steady_clock::now();
    }
    
    virtual ~BaseTracker() = default;
    
    virtual void start() { m_stats.start_time = std::chrono::steady_clock::now(); }
    virtual void finish() { m_stats.end_time = std::chrono::steady_clock::now(); }
    
    virtual nlohmann::json to_json() const = 0;
    virtual std::string summary() const = 0;
    
    const std::string& name() const { return m_name; }
    const TrackerStats& stats() const { return m_stats; }
    
protected:
    std::string m_name;
    TrackerStats m_stats;
    std::map<std::string, std::string> m_errors;
};

// ============================================================================
// 1. Overall Plugin Progress Tracker
// ============================================================================

struct PluginStage {
    enum Type {
        PENDING = 0,
        PARSING_ESM,
        EXPORTING_JSON,
        EXPORTING_TRES,
        BUILDING_TERRAIN,
        EXTRACTING_ASSETS,
        CONVERTING_ASSETS,
        RESOLVING_REFERENCES,
        COMPLETE,
        FAILED
    };
    
    Type stage = PENDING;
    float progress = 0.0f;
    std::string status_message;
    std::chrono::steady_clock::time_point started_at;
    std::chrono::steady_clock::time_point completed_at;
    
    nlohmann::json to_json() const {
        nlohmann::json j;
        j["stage"] = stage_name();
        j["progress"] = progress;
        j["status"] = status_message;
        return j;
    }
    
    std::string stage_name() const {
        switch (stage) {
            case PENDING: return "pending";
            case PARSING_ESM: return "parsing_esm";
            case EXPORTING_JSON: return "exporting_json";
            case EXPORTING_TRES: return "exporting_tres";
            case BUILDING_TERRAIN: return "building_terrain";
            case EXTRACTING_ASSETS: return "extracting_assets";
            case CONVERTING_ASSETS: return "converting_assets";
            case RESOLVING_REFERENCES: return "resolving_references";
            case COMPLETE: return "complete";
            case FAILED: return "failed";
        }
        return "unknown";
    }
};

class PluginProgressTracker : public BaseTracker {
public:
    PluginProgressTracker(const std::string& plugin_name) 
        : BaseTracker("plugin_" + plugin_name), m_plugin_name(plugin_name) {}
    
    void update_stage(PluginStage::Type stage, float progress = 0.0f, const std::string& msg = "") {
        m_stage.stage = stage;
        m_stage.progress = progress;
        m_stage.status_message = msg;
        if (stage == PluginStage::COMPLETE || stage == PluginStage::FAILED) {
            m_stage.completed_at = std::chrono::steady_clock::now();
            if (stage == PluginStage::COMPLETE) {
                m_stats.completed++;
            } else {
                m_stats.failed++;
            }
        }
    }
    
    void add_subtracker(const std::string& name, std::shared_ptr<BaseTracker> tracker) {
        m_subtrackers[name] = tracker;
    }
    
    std::shared_ptr<BaseTracker> get_subtracker(const std::string& name) {
        auto it = m_subtrackers.find(name);
        return it != m_subtrackers.end() ? it->second : nullptr;
    }
    
    nlohmann::json to_json() const override {
        nlohmann::json j;
        j["plugin"] = m_plugin_name;
        j["stage"] = m_stage.to_json();
        j["stats"] = m_stats.to_json();
        
        nlohmann::json subtrackers = nlohmann::json::object();
        for (const auto& [name, tracker] : m_subtrackers) {
            subtrackers[name] = tracker->to_json();
        }
        j["subtrackers"] = subtrackers;
        
        if (!m_errors.empty()) {
            j["errors"] = nlohmann::json(m_errors);
        }
        
        return j;
    }
    
    std::string summary() const override {
        std::string s = "Plugin: " + m_plugin_name + "\n";
        s += "  Stage: " + m_stage.stage_name() + "\n";
        s += "  Progress: " + std::to_string(m_stage.progress * 100) + "%\n";
        if (!m_stage.status_message.empty()) {
            s += "  Status: " + m_stage.status_message + "\n";
        }
        return s;
    }
    
private:
    std::string m_plugin_name;
    PluginStage m_stage;
    std::map<std::string, std::shared_ptr<BaseTracker>> m_subtrackers;
};

// ============================================================================
// 2. ESM Data Tracker (JSON + .tres)
// ============================================================================

struct RecordTypeStats {
    size_t total = 0;
    size_t exported_json = 0;
    size_t exported_tres = 0;
    size_t failed = 0;
};

class ESMDataTracker : public BaseTracker {
public:
    ESMDataTracker(const std::string& plugin_name) 
        : BaseTracker("esm_data_" + plugin_name), m_plugin_name(plugin_name) {}
    
    void add_record_type(const std::string& type, size_t count) {
        m_record_stats[type].total = count;
        m_stats.total += count;
    }
    
    void mark_json_exported(const std::string& type, size_t count = 1) {
        m_record_stats[type].exported_json += count;
        m_stats.completed += count;
    }
    
    void mark_tres_exported(const std::string& type, size_t count = 1) {
        m_record_stats[type].exported_tres += count;
    }
    
    void mark_failed(const std::string& type, const std::string& error) {
        m_record_stats[type].failed++;
        m_stats.failed++;
        m_errors[type] = error;
    }
    
    size_t total_records() const {
        size_t total = 0;
        for (const auto& [type, stats] : m_record_stats) {
            total += stats.total;
        }
        return total;
    }
    
    size_t exported_json_total() const {
        size_t total = 0;
        for (const auto& [type, stats] : m_record_stats) {
            total += stats.exported_json;
        }
        return total;
    }
    
    nlohmann::json to_json() const override {
        nlohmann::json j;
        j["plugin"] = m_plugin_name;
        j["stats"] = m_stats.to_json();
        
        nlohmann::json records = nlohmann::json::object();
        for (const auto& [type, stats] : m_record_stats) {
            nlohmann::json r;
            r["total"] = stats.total;
            r["exported_json"] = stats.exported_json;
            r["exported_tres"] = stats.exported_tres;
            r["failed"] = stats.failed;
            records[type] = r;
        }
        j["records"] = records;
        
        if (!m_errors.empty()) {
            j["errors"] = nlohmann::json(m_errors);
        }
        
        return j;
    }
    
    std::string summary() const override {
        std::string s = "ESM Data: " + m_plugin_name + "\n";
        s += "  Total Records: " + std::to_string(total_records()) + "\n";
        s += "  JSON Exported: " + std::to_string(exported_json_total()) + "\n";
        s += "  .tres Exported: " + std::to_string(exported_tres_total()) + "\n";
        s += "  Failed: " + std::to_string(m_stats.failed) + "\n";
        return s;
    }
    
private:
    size_t exported_tres_total() const {
        size_t total = 0;
        for (const auto& [type, stats] : m_record_stats) {
            total += stats.exported_tres;
        }
        return total;
    }
    
    std::string m_plugin_name;
    std::map<std::string, RecordTypeStats> m_record_stats;
};

// ============================================================================
// 3. BSA Extraction/Conversion Tracker
// ============================================================================

struct BSAAssetStats {
    size_t extracted = 0;
    size_t converted = 0;
    size_t failed = 0;
    size_t skipped = 0;
    
    std::map<std::string, size_t> by_extension;
};

class BSATracker : public BaseTracker {
public:
    BSATracker(const std::string& bsa_name, const std::string& plugin_name)
        : BaseTracker("bsa_" + bsa_name), m_bsa_name(bsa_name), m_plugin_name(plugin_name) {}
    
    void add_file(const std::string& path, size_t size) {
        m_files[path] = {size, false, false, ""};
        m_stats.total++;
        
        std::string ext = fs::path(path).extension().string();
        m_asset_stats.by_extension[ext]++;
    }
    
    void mark_extracted(const std::string& path) {
        m_files[path].extracted = true;
        m_stats.completed++;
        m_asset_stats.extracted++;
    }
    
    void mark_converted(const std::string& path, const std::string& output_format) {
        m_files[path].converted = true;
        m_files[path].output_format = output_format;
        m_asset_stats.converted++;
    }
    
    void mark_failed(const std::string& path, const std::string& error) {
        m_files[path].failed = true;
        m_files[path].error = error;
        m_stats.failed++;
        m_asset_stats.failed++;
        m_errors[path] = error;
    }
    
    void mark_skipped(const std::string& path, const std::string& reason) {
        m_files[path].skipped = true;
        m_files[path].skip_reason = reason;
        m_stats.skipped++;
        m_asset_stats.skipped++;
    }
    
    // Track NIF → GLTF conversion specifically
    void mark_nif_converted(const std::string& nif_path, const std::string& gltf_path) {
        m_nif_conversions[nif_path] = gltf_path;
        m_asset_stats.converted++;
    }
    
    // Track DDS → PNG conversion specifically
    void mark_texture_converted(const std::string& dds_path, const std::string& png_path) {
        m_texture_conversions[dds_path] = png_path;
        m_asset_stats.converted++;
    }
    
    // Track resolved texture references in GLTF
    void add_texture_reference(const std::string& gltf_path, const std::string& texture_ref) {
        m_texture_references[gltf_path].insert(texture_ref);
    }
    
    void mark_texture_resolved(const std::string& gltf_path, const std::string& texture_ref) {
        m_resolved_textures[gltf_path].insert(texture_ref);
    }
    
    bool is_fully_resolved(const std::string& gltf_path) const {
        auto it = m_texture_references.find(gltf_path);
        if (it == m_texture_references.end()) return true;
        
        auto resolved_it = m_resolved_textures.find(gltf_path);
        if (resolved_it == m_resolved_textures.end()) return false;
        
        return it->second.size() == resolved_it->second.size();
    }
    
    nlohmann::json to_json() const override {
        nlohmann::json j;
        j["bsa"] = m_bsa_name;
        j["plugin"] = m_plugin_name;
        j["stats"] = m_stats.to_json();
        
        j["asset_stats"] = {
            {"extracted", m_asset_stats.extracted},
            {"converted", m_asset_stats.converted},
            {"failed", m_asset_stats.failed},
            {"skipped", m_asset_stats.skipped},
            {"by_extension", m_asset_stats.by_extension}
        };
        
        // NIF → GLTF conversions
        if (!m_nif_conversions.empty()) {
            j["nif_conversions"] = nlohmann::json::object();
            for (const auto& [nif, gltf] : m_nif_conversions) {
                j["nif_conversions"][nif] = gltf;
            }
        }
        
        // DDS → PNG conversions
        if (!m_texture_conversions.empty()) {
            j["texture_conversions"] = nlohmann::json::object();
            for (const auto& [dds, png] : m_texture_conversions) {
                j["texture_conversions"][dds] = png;
            }
        }
        
        // Texture reference resolution status
        if (!m_texture_references.empty()) {
            j["texture_resolution"] = nlohmann::json::object();
            for (const auto& [gltf, refs] : m_texture_references) {
                auto resolved_it = m_resolved_textures.find(gltf);
                size_t resolved_count = resolved_it != m_resolved_textures.end() 
                    ? resolved_it->second.size() 
                    : 0;
                
                nlohmann::json r;
                r["references"] = refs;
                r["resolved"] = resolved_count;
                r["is_fully_resolved"] = (refs.size() == resolved_count);
                j["texture_resolution"][gltf] = r;
            }
        }
        
        // File status (only include errors/skips to keep size manageable)
        nlohmann::json file_status = nlohmann::json::object();
        for (const auto& [path, status] : m_files) {
            if (status.failed || status.skipped) {
                nlohmann::json s;
                s["extracted"] = status.extracted;
                s["converted"] = status.converted;
                if (status.failed) s["failed"] = true;
                if (status.skipped) {
                    s["skipped"] = true;
                    s["skip_reason"] = status.skip_reason;
                }
                if (!status.error.empty()) s["error"] = status.error;
                file_status[path] = s;
            }
        }
        if (!file_status.empty()) {
            j["file_status"] = file_status;
        }
        
        if (!m_errors.empty()) {
            j["errors"] = nlohmann::json(m_errors);
        }
        
        return j;
    }
    
    std::string summary() const override {
        std::string s = "BSA: " + m_bsa_name + "\n";
        s += "  Total Files: " + std::to_string(m_stats.total) + "\n";
        s += "  Extracted: " + std::to_string(m_asset_stats.extracted) + "\n";
        s += "  Converted: " + std::to_string(m_asset_stats.converted) + "\n";
        s += "  Failed: " + std::to_string(m_stats.failed) + "\n";
        s += "  Skipped: " + std::to_string(m_stats.skipped) + "\n";
        
        // Show unresolved GLTFs
        size_t unresolved = 0;
        for (const auto& [gltf, refs] : m_texture_references) {
            if (!is_fully_resolved(gltf)) unresolved++;
        }
        if (unresolved > 0) {
            s += "  Unresolved GLTF textures: " + std::to_string(unresolved) + "\n";
        }
        
        return s;
    }
    
    const std::map<std::string, std::string>& nif_conversions() const { return m_nif_conversions; }
    const std::map<std::string, std::string>& texture_conversions() const { return m_texture_conversions; }
    
private:
    struct FileStatus {
        size_t size = 0;
        bool extracted = false;
        bool converted = false;
        bool failed = false;
        bool skipped = false;
        std::string output_format;
        std::string error;
        std::string skip_reason;
    };
    
    std::string m_bsa_name;
    std::string m_plugin_name;
    std::map<std::string, FileStatus> m_files;
    BSAAssetStats m_asset_stats;
    
    std::map<std::string, std::string> m_nif_conversions;      // nif_path -> gltf_path
    std::map<std::string, std::string> m_texture_conversions;  // dds_path -> png_path
    std::map<std::string, std::set<std::string>> m_texture_references;  // gltf_path -> textures
    std::map<std::string, std::set<std::string>> m_resolved_textures;   // gltf_path -> resolved
};

// ============================================================================
// 4. Asset Resolution Tracker
// ============================================================================

struct AssetResolution {
    enum Status {
        RESOLVED,
        MISSING,
        CONVERTED,
        PARTIAL
    };
    
    std::string original_path;
    std::string resolved_path;
    std::string converted_path;
    Status status = MISSING;
    std::vector<std::string> alternatives_tried;
    std::string error;
};

class AssetResolutionTracker : public BaseTracker {
public:
    AssetResolutionTracker(const std::string& plugin_name)
        : BaseTracker("asset_resolution_" + plugin_name), m_plugin_name(plugin_name) {}
    
    // Register an asset reference from ESM data
    void register_reference(const std::string& record_type, 
                           const std::string& record_id,
                           const std::string& asset_path,
                           AssetType type = AssetType::UNKNOWN) {
        AssetRef ref;
        ref.record_type = record_type;
        ref.record_id = record_id;
        ref.original_path = asset_path;
        ref.type = type;
        ref.resolved = false;
        m_references[asset_path].push_back(ref);
        m_stats.total++;
    }
    
    // Mark an asset as resolved (found in its original form)
    void mark_resolved(const std::string& asset_path, const std::string& found_path) {
        auto it = m_references.find(asset_path);
        if (it != m_references.end()) {
            for (auto& ref : it->second) {
                ref.resolved = true;
                ref.resolved_path = found_path;
                ref.status = AssetResolution::RESOLVED;
            }
            m_stats.completed++;
            m_resolved_assets[asset_path] = found_path;
        }
    }
    
    // Mark an asset as converted (found after conversion)
    void mark_converted(const std::string& original_path, 
                        const std::string& converted_path,
                        const std::string& from_format,
                        const std::string& to_format) {
        auto it = m_references.find(original_path);
        if (it != m_references.end()) {
            for (auto& ref : it->second) {
                ref.converted_path = converted_path;
                ref.status = AssetResolution::CONVERTED;
                ref.resolved = true;
            }
            m_stats.completed++;
            m_converted_assets[original_path] = converted_path;
            m_conversion_map[from_format] = to_format;
        }
    }
    
    // Mark an asset as missing (with alternatives tried)
    void mark_missing(const std::string& asset_path, 
                      const std::vector<std::string>& alternatives,
                      const std::string& error = "") {
        auto it = m_references.find(asset_path);
        if (it != m_references.end()) {
            for (auto& ref : it->second) {
                ref.status = AssetResolution::MISSING;
                ref.alternatives_tried = alternatives;
                ref.error = error;
            }
            m_stats.failed++;
            m_missing_assets[asset_path] = error;
        }
    }
    
    // Mark as partially resolved (e.g., found but missing some dependencies)
    void mark_partial(const std::string& asset_path, const std::string& reason) {
        auto it = m_references.find(asset_path);
        if (it != m_references.end()) {
            for (auto& ref : it->second) {
                ref.status = AssetResolution::PARTIAL;
                ref.error = reason;
            }
            m_stats.failed++;
            m_partial_assets[asset_path] = reason;
        }
    }
    
    // Get resolution summary by asset type
    nlohmann::json resolution_summary() const {
        nlohmann::json j;
        j["total"] = m_stats.total;
        j["resolved"] = m_stats.completed;
        j["missing"] = m_stats.failed;
        j["converted"] = m_converted_assets.size();
        
        // By asset type
        std::map<std::string, size_t> by_type;
        std::map<std::string, size_t> resolved_by_type;
        for (const auto& [path, refs] : m_references) {
            for (const auto& ref : refs) {
                std::string type = asset_type_to_string(ref.type);
                by_type[type]++;
                if (ref.resolved) resolved_by_type[type]++;
            }
        }
        
        nlohmann::json types = nlohmann::json::object();
        for (const auto& [type, count] : by_type) {
            nlohmann::json t;
            t["total"] = count;
            t["resolved"] = resolved_by_type[type];
            t["missing"] = count - resolved_by_type[type];
            types[type] = t;
        }
        j["by_type"] = types;
        
        return j;
    }
    
    nlohmann::json to_json() const override {
        nlohmann::json j;
        j["plugin"] = m_plugin_name;
        j["stats"] = m_stats.to_json();
        j["resolution_summary"] = resolution_summary();
        
        // Detailed asset status
        nlohmann::json assets = nlohmann::json::object();
        for (const auto& [path, refs] : m_references) {
            nlohmann::json a;
            a["references"] = nlohmann::json::array();
            
            for (const auto& ref : refs) {
                nlohmann::json r;
                r["record_type"] = ref.record_type;
                r["record_id"] = ref.record_id;
                r["resolved"] = ref.resolved;
                r["status"] = ref.status;
                if (!ref.resolved_path.empty()) r["resolved_path"] = ref.resolved_path;
                if (!ref.converted_path.empty()) r["converted_path"] = ref.converted_path;
                if (!ref.alternatives_tried.empty()) r["alternatives"] = ref.alternatives_tried;
                if (!ref.error.empty()) r["error"] = ref.error;
                a["references"].push_back(r);
            }
            assets[path] = a;
        }
        j["assets"] = assets;
        
        // Conversion map
        if (!m_conversion_map.empty()) {
            j["conversion_map"] = nlohmann::json::object();
            for (const auto& [from, to] : m_conversion_map) {
                j["conversion_map"][from] = to;
            }
        }
        
        if (!m_errors.empty()) {
            j["errors"] = nlohmann::json(m_errors);
        }
        
        return j;
    }
    
    std::string summary() const override {
        std::string s = "Asset Resolution: " + m_plugin_name + "\n";
        auto summary = resolution_summary();
        s += "  Total References: " + std::to_string(summary["total"].get<size_t>()) + "\n";
        s += "  Resolved: " + std::to_string(summary["resolved"].get<size_t>()) + "\n";
        s += "  Missing: " + std::to_string(summary["missing"].get<size_t>()) + "\n";
        s += "  Converted: " + std::to_string(summary["converted"].get<size_t>()) + "\n";
        return s;
    }
    
private:
    enum class AssetType {
        UNKNOWN,
        NIF,
        DDS,
        TGA,
        BMP,
        PNG,
        BIK,
        MP3,
        WAV,
        OGG,
        KF,
        TES
    };
    
    struct AssetRef {
        std::string record_type;
        std::string record_id;
        std::string original_path;
        std::string resolved_path;
        std::string converted_path;
        AssetType type = AssetType::UNKNOWN;
        AssetResolution::Status status = AssetResolution::MISSING;
        bool resolved = false;
        std::vector<std::string> alternatives_tried;
        std::string error;
    };
    
    std::string asset_type_to_string(AssetType type) const {
        switch (type) {
            case AssetType::NIF: return "nif";
            case AssetType::DDS: return "dds";
            case AssetType::TGA: return "tga";
            case AssetType::BMP: return "bmp";
            case AssetType::PNG: return "png";
            case AssetType::BIK: return "bik";
            case AssetType::MP3: return "mp3";
            case AssetType::WAV: return "wav";
            case AssetType::OGG: return "ogg";
            case AssetType::KF: return "kf";
            case AssetType::TES: return "tes";
            default: return "unknown";
        }
    }
    
    std::string m_plugin_name;
    std::map<std::string, std::vector<AssetRef>> m_references;
    std::map<std::string, std::string> m_resolved_assets;
    std::map<std::string, std::string> m_converted_assets;
    std::map<std::string, std::string> m_missing_assets;
    std::map<std::string, std::string> m_partial_assets;
    std::map<std::string, std::string> m_conversion_map;
};

// ============================================================================
// 5. Loose Asset Tracker (non-plugin-specific)
// ============================================================================

class LooseAssetTracker : public BaseTracker {
public:
    LooseAssetTracker(const std::string& data_files_path)
        : BaseTracker("loose_assets"), m_data_files_path(data_files_path) {}
    
    void add_asset(const std::string& path, const std::string& category) {
        m_assets[path] = {category, false, "", ""};
        m_stats.total++;
        m_by_category[category]++;
    }
    
    void mark_processed(const std::string& path, const std::string& output_path) {
        m_assets[path].processed = true;
        m_assets[path].output_path = output_path;
        m_stats.completed++;
    }
    
    void mark_failed(const std::string& path, const std::string& error) {
        m_assets[path].processed = false;
        m_assets[path].error = error;
        m_stats.failed++;
        m_errors[path] = error;
    }
    
    void mark_skipped(const std::string& path, const std::string& reason) {
        m_assets[path].processed = false;
        m_assets[path].skip_reason = reason;
        m_stats.skipped++;
    }
    
    nlohmann::json to_json() const override {
        nlohmann::json j;
        j["data_files"] = m_data_files_path;
        j["stats"] = m_stats.to_json();
        j["by_category"] = m_by_category;
        
        // Only include errors/skips to keep size manageable
        nlohmann::json assets = nlohmann::json::object();
        for (const auto& [path, info] : m_assets) {
            if (!info.processed || !info.error.empty()) {
                nlohmann::json a;
                a["category"] = info.category;
                a["processed"] = info.processed;
                if (!info.output_path.empty()) a["output"] = info.output_path;
                if (!info.error.empty()) a["error"] = info.error;
                if (!info.skip_reason.empty()) a["skip_reason"] = info.skip_reason;
                assets[path] = a;
            }
        }
        if (!assets.empty()) {
            j["assets"] = assets;
        }
        
        if (!m_errors.empty()) {
            j["errors"] = nlohmann::json(m_errors);
        }
        
        return j;
    }
    
    std::string summary() const override {
        std::string s = "Loose Assets (" + m_data_files_path + ")\n";
        s += "  Total: " + std::to_string(m_stats.total) + "\n";
        s += "  Processed: " + std::to_string(m_stats.completed) + "\n";
        s += "  Failed: " + std::to_string(m_stats.failed) + "\n";
        s += "  Skipped: " + std::to_string(m_stats.skipped) + "\n";
        s += "  Categories:\n";
        for (const auto& [category, count] : m_by_category) {
            s += "    " + category + ": " + std::to_string(count) + "\n";
        }
        return s;
    }
    
private:
    struct AssetInfo {
        std::string category;
        bool processed = false;
        std::string output_path;
        std::string error;
        std::string skip_reason;
    };
    
    std::string m_data_files_path;
    std::map<std::string, AssetInfo> m_assets;
    std::map<std::string, size_t> m_by_category;
};

// ============================================================================
// Tracker Manager
// ============================================================================

class TrackerManager {
public:
    static TrackerManager& get() {
        static TrackerManager instance;
        return instance;
    }
    
    // Create trackers
    std::shared_ptr<PluginProgressTracker> create_plugin_tracker(const std::string& plugin_name) {
        auto tracker = std::make_shared<PluginProgressTracker>(plugin_name);
        m_plugin_trackers[plugin_name] = tracker;
        return tracker;
    }
    
    std::shared_ptr<ESMDataTracker> create_esm_tracker(const std::string& plugin_name) {
        auto tracker = std::make_shared<ESMDataTracker>(plugin_name);
        m_esm_trackers[plugin_name] = tracker;
        return tracker;
    }
    
    std::shared_ptr<BSATracker> create_bsa_tracker(const std::string& bsa_name, const std::string& plugin_name) {
        auto tracker = std::make_shared<BSATracker>(bsa_name, plugin_name);
        m_bsa_trackers[bsa_name] = tracker;
        return tracker;
    }
    
    std::shared_ptr<AssetResolutionTracker> create_asset_tracker(const std::string& plugin_name) {
        auto tracker = std::make_shared<AssetResolutionTracker>(plugin_name);
        m_asset_trackers[plugin_name] = tracker;
        return tracker;
    }
    
    std::shared_ptr<LooseAssetTracker> create_loose_tracker(const std::string& data_files_path) {
        auto tracker = std::make_shared<LooseAssetTracker>(data_files_path);
        m_loose_trackers[data_files_path] = tracker;
        return tracker;
    }
    
    // Get trackers
    std::shared_ptr<PluginProgressTracker> get_plugin_tracker(const std::string& plugin_name) {
        auto it = m_plugin_trackers.find(plugin_name);
        return it != m_plugin_trackers.end() ? it->second : nullptr;
    }
    
    std::shared_ptr<ESMDataTracker> get_esm_tracker(const std::string& plugin_name) {
        auto it = m_esm_trackers.find(plugin_name);
        return it != m_esm_trackers.end() ? it->second : nullptr;
    }
    
    std::shared_ptr<BSATracker> get_bsa_tracker(const std::string& bsa_name) {
        auto it = m_bsa_trackers.find(bsa_name);
        return it != m_bsa_trackers.end() ? it->second : nullptr;
    }
    
    std::shared_ptr<AssetResolutionTracker> get_asset_tracker(const std::string& plugin_name) {
        auto it = m_asset_trackers.find(plugin_name);
        return it != m_asset_trackers.end() ? it->second : nullptr;
    }
    
    std::shared_ptr<LooseAssetTracker> get_loose_tracker(const std::string& data_files_path) {
        auto it = m_loose_trackers.find(data_files_path);
        return it != m_loose_trackers.end() ? it->second : nullptr;
    }
    
    // Save all trackers to JSON
    bool save_all(const std::string& output_dir) {
        fs::create_directories(output_dir);
        
        // Overall report
        nlohmann::json report;
        report["timestamp"] = std::chrono::system_clock::now().time_since_epoch().count();
        
        // Plugin trackers
        nlohmann::json plugins = nlohmann::json::object();
        for (const auto& [name, tracker] : m_plugin_trackers) {
            plugins[name] = tracker->to_json();
        }
        report["plugins"] = plugins;
        
        // ESM trackers
        nlohmann::json esm = nlohmann::json::object();
        for (const auto& [name, tracker] : m_esm_trackers) {
            esm[name] = tracker->to_json();
        }
        report["esm_data"] = esm;
        
        // BSA trackers
        nlohmann::json bsa = nlohmann::json::object();
        for (const auto& [name, tracker] : m_bsa_trackers) {
            bsa[name] = tracker->to_json();
        }
        report["bsa"] = bsa;
        
        // Asset trackers
        nlohmann::json assets = nlohmann::json::object();
        for (const auto& [name, tracker] : m_asset_trackers) {
            assets[name] = tracker->to_json();
        }
        report["asset_resolution"] = assets;
        
        // Loose trackers
        nlohmann::json loose = nlohmann::json::object();
        for (const auto& [name, tracker] : m_loose_trackers) {
            loose[name] = tracker->to_json();
        }
        report["loose_assets"] = loose;
        
        // Save
        std::ofstream file(fs::path(output_dir) / "tracking_report.json");
        if (!file) return false;
        file << report.dump(2);
        return true;
    }
    
    // Generate markdown summary
    std::string generate_summary() const {
        std::string s = "# Vivec Conversion Tracking Report\n\n";
        
        // Plugin summary
        s += "## Plugins\n\n";
        for (const auto& [name, tracker] : m_plugin_trackers) {
            s += "### " + name + "\n";
            s += tracker->summary() + "\n";
        }
        
        // BSA summary
        s += "## BSA Archives\n\n";
        for (const auto& [name, tracker] : m_bsa_trackers) {
            s += "### " + name + "\n";
            s += tracker->summary() + "\n";
        }
        
        // Asset resolution summary
        s += "## Asset Resolution\n\n";
        for (const auto& [name, tracker] : m_asset_trackers) {
            s += "### " + name + "\n";
            s += tracker->summary() + "\n";
        }
        
        // Loose assets summary
        s += "## Loose Assets\n\n";
        for (const auto& [name, tracker] : m_loose_trackers) {
            s += "### " + name + "\n";
            s += tracker->summary() + "\n";
        }
        
        return s;
    }
    
private:
    TrackerManager() = default;
    
    std::map<std::string, std::shared_ptr<PluginProgressTracker>> m_plugin_trackers;
    std::map<std::string, std::shared_ptr<ESMDataTracker>> m_esm_trackers;
    std::map<std::string, std::shared_ptr<BSATracker>> m_bsa_trackers;
    std::map<std::string, std::shared_ptr<AssetResolutionTracker>> m_asset_trackers;
    std::map<std::string, std::shared_ptr<LooseAssetTracker>> m_loose_trackers;
};

} // namespace vivec