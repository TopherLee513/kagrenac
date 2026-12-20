#pragma once

/**
 * @file sunder/include/sunder/nif_schema.hpp
 * @brief NIF schema metadata and block validation interfaces.
 */

// Schema-driven NIF layout from third_party/nif.xml (NifTools).
// Used as the authoritative size/order source so unknown blocks can be skipped
// without stream desync. Hand parsers still extract geometry/materials for glTF.

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>
#include <optional>

namespace sunder::nif {

class Reader; // defined in nif_reader.hpp

struct SchemaField {
    std::string name;
    std::string type;          // basic/struct/enum/niobject name, or #T#
    std::string tmpl;          // template attribute
    std::string length;        // length expression (field name or empty)
    std::string width;         // 2D array width
    std::string cond;          // field condition expression (subset)
    std::string since;         // version since
    std::string until;         // version until
    std::string vercond;       // extra version condition
    std::string arg;           // arg= for Key interpolation etc.
};

struct SchemaType {
    std::string name;
    std::string inherit;
    std::string kind;          // basic | enum | bitflags | struct | niobject
    int fixed_size = -1;       // basic size when known; -1 = dynamic
    bool is_bool = false;
    bool is_integral = false;
    bool abstract = false;
    std::string storage;       // enum storage type
    std::vector<SchemaField> fields;
};

class NifSchema {
public:
    static NifSchema& instance();

    // Load nif.xml once. The first successful load becomes the process-wide schema;
    // later attempts to replace it are rejected so all NIF/KF conversions use one schema.
    bool load(const std::string& path, std::string& error);
    bool loaded() const { return loaded_; }
    const std::string& error() const { return error_; }
    const std::string& path() const { return path_; }

    // Skip one block of the given type at current reader position for file_version.
    // Returns false only when type is unknown or a field cannot be sized.
    bool skip_block(Reader& r, const std::string& type_name, uint32_t file_version,
                    std::string& error, uint32_t user_version = 0,
                    uint32_t bs_stream_version = 0) const;

    bool has_type(const std::string& name) const;

private:
    bool loaded_ = false;
    std::string path_;
    std::string error_;
    std::unordered_map<std::string, SchemaType> types_;

    bool parse_xml(const std::string& xml, std::string& error);
    bool field_active(const SchemaField& f, uint32_t file_version,
                      uint32_t user_version, uint32_t bs_stream_version) const;
    bool version_in_range(uint32_t file_version, const std::string& since,
                          const std::string& until) const;
    static uint32_t parse_version_token(const std::string& s);

    // Expand inheritance into a flat field list for this type at version.
    std::vector<SchemaField> expanded_fields(const std::string& type_name,
                                             uint32_t file_version, uint32_t user_version,
                                             uint32_t bs_stream_version) const;

    bool skip_type(Reader& r, const std::string& type_name, uint32_t file_version,
                   uint32_t user_version, uint32_t bs_stream_version,
                   const std::string& tmpl, int arg,
                   std::unordered_map<std::string, int64_t>& vars,
                   std::string& error) const;

    bool skip_field(Reader& r, const SchemaField& f, uint32_t file_version,
                    uint32_t user_version, uint32_t bs_stream_version,
                    std::unordered_map<std::string, int64_t>& vars,
                    std::string& error) const;

    int64_t eval_length(const std::string& expr,
                        const std::unordered_map<std::string, int64_t>& vars) const;
    bool eval_cond(const std::string& cond,
                   const std::unordered_map<std::string, int64_t>& vars) const;

    int basic_size(const std::string& type_name, uint32_t file_version) const;
};

// Resolve default nif.xml path (compile-time KAGRENAC_NIF_XML or relative searches).
std::string default_nif_xml_path();

/**
 * Set the process-wide schema path before the first NIF/KF parse.
 *
 * This lets embedders provide runtime-writable locations without making
 * Sunder depend on a particular engine or filesystem API. The caller owns
 * the path string; Sunder uses it only when opening the schema. Returns false
 * if the schema has already been loaded or the path is empty. Configure this
 * during startup, before starting concurrent asset parsing.
 */
bool configure_default_nif_xml_path(const std::string& path, std::string& error);

} // namespace sunder::nif
