#pragma once

/**
 * @file sunder/include/sunder/nif_document.hpp
 * @brief Parsed NIF document and block graph interfaces.
 */


#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>
#include "sunder/nif_format.hpp"
#include "sunder/nif_reader.hpp"

namespace sunder::nif {

struct BlockRecord {
    uint32_t index = 0;
    uint16_t type_index = 0;
    std::string type;
    size_t header_offset = 0;
    size_t data_offset = 0;
    size_t data_size = 0;
    size_t data_end = 0;
    bool has_known_size = false;
};

class Document {
public:
    bool parse(const std::vector<uint8_t>& data, std::string& error);

    NifFormat format() const noexcept { return format_; }
    uint32_t version() const noexcept { return version_; }
    uint32_t user_version() const noexcept { return user_version_; }
    uint32_t user_version_2() const noexcept { return user_version_2_; }
    uint32_t num_groups() const noexcept { return num_groups_; }
    Endian endian() const noexcept { return endian_; }
    const std::string& header_string() const noexcept { return header_string_; }
    const std::vector<uint8_t>& data() const noexcept { return data_; }
    const std::vector<std::string>& block_types() const noexcept { return block_types_; }
    const std::vector<uint16_t>& block_type_indices() const noexcept { return block_type_indices_; }
    const std::vector<uint32_t>& block_sizes() const noexcept { return block_sizes_; }
    const std::vector<std::string>& string_table() const noexcept { return string_table_; }
    std::vector<BlockRecord>& blocks() noexcept { return blocks_; }
    const std::vector<BlockRecord>& blocks() const noexcept { return blocks_; }
    const std::vector<int32_t>& roots() const noexcept { return roots_; }
    size_t body_offset() const noexcept { return body_offset_; }

    bool modern_block_table() const noexcept;
    bool has_block_sizes() const noexcept;
    bool read_roots(Reader& reader, std::string& error);
    bool read_string(Reader& reader, std::string& value, std::string& error) const;

    Reader reader(size_t offset, size_t size = static_cast<size_t>(-1)) const;

private:
    std::vector<uint8_t> data_;
    NifFormat format_ = NifFormat::Unknown;
    Endian endian_ = Endian::Little;
    std::string header_string_;
    uint32_t version_ = 0;
    uint32_t user_version_ = 0;
    uint32_t user_version_2_ = 0;
    uint32_t num_blocks_ = 0;
    uint32_t num_groups_ = 0;
    std::vector<std::string> block_types_;
    std::vector<uint16_t> block_type_indices_;
    std::vector<uint32_t> block_sizes_;
    std::vector<std::string> string_table_;
    std::vector<BlockRecord> blocks_;
    std::vector<int32_t> roots_;
    size_t body_offset_ = 0;
};

} // namespace sunder::nif
