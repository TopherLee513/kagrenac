/**
 * @file sunder/asset_resolver.hpp
 * @brief TES asset provenance and dependency-aware resolution.
 */
#pragma once

#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

#include "sunder/bsa_reader.hpp"

namespace sunder {

struct AssetSource {
    enum class Kind { Loose, BSA };
    Kind kind = Kind::BSA;
    std::filesystem::path path;      ///< Loose file or BSA archive path.
    std::string archive;             ///< BSA filename, empty for loose files.
    bool dependency = false;         ///< Source belongs to plugin/master dependency chain.
};

struct AssetResolution {
    std::string asset_path;          ///< Normalized Data Files-relative path.
    std::vector<AssetSource> sources;
    std::size_t selected = static_cast<std::size_t>(-1);

    bool found() const noexcept { return selected != static_cast<std::size_t>(-1); }
    const AssetSource* source() const noexcept {
        return found() ? &sources[selected] : nullptr;
    }
};

/**
 * Resolves TES3 assets without copying them and preserves source provenance.
 *
 * Resolution precedence (baked manifest and streaming consumers must match):
 *   1. the working plugin's BSA, then its masters in reverse load order,
 *   2. other discovered BSAs as a compatibility fallback,
 *   3. loose files under Data Files.
 *
 * The resolver never extracts files. Consumers request bytes with read().
 */
class AssetResolver {
public:
    AssetResolver() = default;

    bool build(const std::filesystem::path& data_files_root,
               const std::vector<std::string>& plugin_load_order);

    /** Archive mount failures from the last build that allowed fallback to other sources. */
    const std::vector<std::string>& archive_errors() const noexcept { return archive_errors_; }
    const std::string& error() const noexcept { return error_; }
    const std::filesystem::path& data_files_root() const noexcept { return data_root_; }
    const std::vector<std::string>& load_order() const noexcept { return load_order_; }
    const std::vector<BSAInfo>& archives() const noexcept { return archives_; }

    AssetResolution resolve(const std::string& asset_path) const;
    bool read(const std::string& asset_path, std::vector<uint8_t>& bytes,
              AssetSource* source = nullptr) const;

    /** Return all normalized asset paths known to the resolver. */
    std::vector<std::string> paths() const;

private:
    std::filesystem::path data_root_;
    std::vector<std::string> load_order_;
    std::vector<BSAInfo> archives_;
    struct ArchiveProbe {
        std::size_t index = 0;
        bool dependency = false;
    };

    std::unordered_map<std::string, std::filesystem::path> loose_files_;
    std::unordered_map<std::string, std::size_t> archive_by_name_;
    std::vector<ArchiveProbe> archive_probes_;
    std::string error_;
    std::vector<std::string> archive_errors_;

    static std::string normalize(const std::string& path);
};

} // namespace sunder
