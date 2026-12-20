/**
 * @file sunder/include/sunder/bsa_reader.hpp
 * @brief Readers and entry streams for Bethesda archive files.
 */

// sunder/include/sunder/bsa_reader.hpp
// TES3 (Morrowind) BSA — UESP / Ghostwheel layout (version 0x00000100).
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace sunder {

enum class BSAType {
    TES3,
    TES4,
    FO3,
    FONV,
    Unknown
};

struct BSAFileEntry {
    std::string name;
    uint64_t hash = 0;
    uint32_t offset = 0;       // absolute offset in the .bsa
    uint32_t size = 0;             // on-disk TES4 BSA block size after flag bits are removed
    uint32_t compressed_size = 0;  // compatibility alias for the stored block size
    bool compressed = false;
};

struct BSAInfo {
    BSAType type = BSAType::Unknown;
    uint32_t version = 0;
    uint32_t flags = 0;            // TES4 archive flags; bit 0x4 means default compression
    uint32_t num_files = 0;
    std::vector<BSAFileEntry> files;
    std::unordered_map<std::string, uint32_t> file_index;
    std::unordered_map<uint64_t, uint32_t> hash_index;
    std::string path;
    std::string error;
};

class BSATypeDetector {
public:
    static BSAType detect_type(const std::string& path);
    static BSAType detect_type(const std::vector<uint8_t>& data);
};

class BSAParser {
public:
    virtual ~BSAParser() = default;
    virtual bool parse_file(const std::string& path, BSAInfo& info) = 0;
    virtual bool extract_file(const BSAInfo& info, const std::string& archive_path,
                              const std::string& filename, std::vector<uint8_t>& output) = 0;
};

namespace tes3 {

class TES3BSAParser : public BSAParser {
public:
    bool parse_file(const std::string& path, BSAInfo& info) override;
    bool extract_file(const BSAInfo& info, const std::string& archive_path,
                      const std::string& filename, std::vector<uint8_t>& output) override;
    static uint64_t hash_path(const std::string& path);
    static std::string normalize_path(const std::string& path);
};

} // namespace tes3

class TES4BSAParser : public BSAParser {
public:
    bool parse_file(const std::string& path, BSAInfo& info) override;
    bool extract_file(const BSAInfo& info, const std::string& archive_path,
                      const std::string& filename, std::vector<uint8_t>& output) override;
};

class BSAScanner {
public:
    static BSAInfo scan(const std::string& path);
    static std::vector<uint8_t> extract(const std::string& bsa_path, const std::string& file_path);
    /** Extract one file from an archive directory that scan() already produced. */
    static std::vector<uint8_t> extract(const BSAInfo& info, const std::string& file_path);
    static std::vector<std::string> list_files(const std::string& path);
    static bool has_file(const std::string& bsa_path, const std::string& file_path);
private:
    static std::unique_ptr<BSAParser> create_parser(BSAType type);
    static std::string strip_quotes(const std::string& s);
    static std::shared_ptr<const BSAInfo> cached_archive(const std::string& path);
};

} // namespace sunder
