/**
 * @file sunder/src/nif_document.cpp
 * @brief nif document.
 */

#include "sunder/nif_document.hpp"
#include <algorithm>
#include <cstring>
#include <sstream>

namespace sunder::nif {
namespace {
constexpr uint32_t V_5_0_0_1 = 0x05000001u;
constexpr uint32_t V_10_0_1_8 = 0x0A000108u;
constexpr uint32_t V_5_0_0_6 = 0x05000006u;
constexpr uint32_t V_20_1_0_1 = 0x14010001u;
constexpr uint32_t V_20_0_0_3 = 0x14000003u;
constexpr uint32_t V_20_2_0_5 = 0x14020005u;
constexpr uint32_t MAX_BLOCKS = 1000000u;
constexpr uint32_t MAX_HEADER_STRINGS = 1000000u;
constexpr uint32_t MAX_HEADER_STRING_BYTES = 64u * 1024u * 1024u;

bool has_bs_stream_header(uint32_t version, uint32_t user_version) {
    if (version == 0x0A000102u) return true;
    const bool supported_header_version = version == 0x14020007u || version == 0x14000005u ||
        (version >= 0x0A010000u && version <= 0x14000004u);
    return supported_header_version && user_version >= 3;
}

bool skip_export_string(Reader& reader) {
    uint8_t length = 0;
    return reader.u8(length) && reader.skip(length);
}
}

bool Document::parse(const std::vector<uint8_t>& data, std::string& error) {
    *this = Document{};
    data_ = data;
    if (data_.empty()) { error = "empty NIF"; return false; }

    Reader r(data_);
    if (!r.line_string(header_string_, 256)) { error = "invalid NIF header: " + r.error(); return false; }
    if (!r.u32(version_)) { error = "missing NIF version"; return false; }

    if (version_ >= V_20_0_0_3) {
        uint8_t endian = 1;
        if (!r.u8(endian)) { error = "missing NIF endian field"; return false; }
        endian_ = endian == 0 ? Endian::Big : Endian::Little;
        r = Reader(data_);
        if (!r.line_string(header_string_, 256) || !r.u32(version_) || !r.u8(endian)) {
            error = "invalid modern NIF header"; return false;
        }
    }

    if (version_ >= V_10_0_1_8) {
        if (!r.u32(user_version_)) { error = "missing NIF user version"; return false; }
    }
    if (!r.u32(num_blocks_) || num_blocks_ > MAX_BLOCKS) { error = "invalid NIF block count"; return false; }

    // Bethesda inserts BSStreamHeader between Num Blocks and Num Block Types
    // for selected Gamebryo versions. Its BS Version identifies the concrete
    // layout variant (for example, 11 for Oblivion and 34 for FO3/FNV).
    if (has_bs_stream_header(version_, user_version_)) {
        if (!r.u32(user_version_2_)) { error = "missing NIF Bethesda stream version"; return false; }
        if (!skip_export_string(r)) { error = "truncated NIF Bethesda author string"; return false; }
        if (user_version_2_ > 130 && !r.skip(4)) {
            error = "truncated NIF Bethesda stream header integer";
            return false;
        }
        if (user_version_2_ < 131 && !skip_export_string(r)) {
            error = "truncated NIF Bethesda process string";
            return false;
        }
        if (!skip_export_string(r)) { error = "truncated NIF Bethesda export string"; return false; }
        if (user_version_2_ >= 103 && !skip_export_string(r)) {
            error = "truncated NIF Bethesda filepath string";
            return false;
        }
    } else {
        user_version_2_ = 0;
    }

    format_ = NifFormat::Unknown;
    if (version_ == 0x04000002u || header_string_.find("4.0.0.2") != std::string::npos)
        format_ = NifFormat::NetImmerse_4_0_0_2;
    else if (version_ >= 0x14000000u)
        format_ = NifFormat::Gamebryo_20;

    if (version_ >= V_5_0_0_1) {
        uint16_t num_types = 0;
        if (!r.u16(num_types)) { error = "invalid NIF block type count"; return false; }
        block_types_.resize(num_types);
        for (auto& type : block_types_) {
            if (!r.sized_string(type)) { error = "truncated NIF block type table"; return false; }
        }
        block_type_indices_.resize(num_blocks_);
        for (auto& idx : block_type_indices_) {
            if (!r.u16(idx) || idx >= block_types_.size()) { error = "invalid NIF block type index"; return false; }
        }
        if (version_ >= V_20_2_0_5) {
            block_sizes_.resize(num_blocks_);
            for (auto& size : block_sizes_) {
                if (!r.u32(size)) { error = "truncated NIF block size table"; return false; }
            }
        }
        if (version_ >= V_20_1_0_1) {
            uint32_t string_count = 0;
            uint32_t maximum_string_length = 0;
            if (!r.u32(string_count) || string_count > MAX_HEADER_STRINGS ||
                !r.u32(maximum_string_length) || maximum_string_length > MAX_HEADER_STRING_BYTES) {
                error = "invalid NIF string table header";
                return false;
            }
            for (uint32_t i = 0; i < string_count; ++i) {
                uint32_t string_length = 0;
                if (!r.u32(string_length) || string_length > maximum_string_length ||
                    string_length > r.remaining()) {
                    error = "truncated or invalid NIF string table";
                    return false;
                }
                std::vector<uint8_t> bytes;
                if (!r.bytes(bytes, string_length)) {
                    error = "truncated NIF string table entry";
                    return false;
                }
                string_table_.emplace_back(bytes.begin(), bytes.end());
            }
        }
        if (version_ >= V_5_0_0_6) {
            if (!r.u32(num_groups_) || num_groups_ > MAX_BLOCKS ||
                static_cast<uint64_t>(num_groups_) * sizeof(uint32_t) > r.remaining()) {
                error = "invalid NIF group table";
                return false;
            }
            if (!r.skip(static_cast<size_t>(num_groups_) * sizeof(uint32_t))) {
                error = "truncated NIF group table";
                return false;
            }
        }
        blocks_.resize(num_blocks_);
        for (uint32_t i = 0; i < num_blocks_; ++i) {
            blocks_[i].index = i;
            blocks_[i].type_index = block_type_indices_[i];
            blocks_[i].type = block_types_[block_type_indices_[i]];
        }
        body_offset_ = r.tell();
        if (has_block_sizes()) {
            size_t offset = body_offset_;
            for (uint32_t i = 0; i < num_blocks_; ++i) {
                blocks_[i].header_offset = offset;
                blocks_[i].data_offset = offset;
                blocks_[i].data_size = block_sizes_[i];
                blocks_[i].data_end = offset + block_sizes_[i];
                blocks_[i].has_known_size = blocks_[i].data_end <= data_.size();
                if (!blocks_[i].has_known_size) { error = "NIF block size exceeds file"; return false; }
                offset = blocks_[i].data_end;
            }
        }
    } else {
        body_offset_ = r.tell();
        blocks_.resize(num_blocks_);
        for (uint32_t i = 0; i < num_blocks_; ++i) blocks_[i].index = i;
    }
    return true;
}

bool Document::modern_block_table() const noexcept { return version_ >= V_5_0_0_1; }
bool Document::has_block_sizes() const noexcept { return !block_sizes_.empty(); }

bool Document::read_string(Reader& reader, std::string& value, std::string& error) const {
    if (version_ < V_20_1_0_1) {
        uint32_t length = 0;
        if (!reader.u32(length)) {
            error = reader.error();
            return false;
        }
        // Bethesda 20.0 streams retain the length-prefixed encoding but use
        // 0xffffffff for an absent string. This is distinct from an empty
        // string (length zero), and is valid in nullable object names.
        if (length == UINT32_MAX) {
            value.clear();
            return true;
        }
        if (length > reader.remaining() || length > 1024u * 1024u) {
            error = "invalid NIF string length " + std::to_string(length);
            return false;
        }
        std::vector<uint8_t> bytes;
        if (!reader.bytes(bytes, length)) {
            error = reader.error();
            return false;
        }
        value.assign(bytes.begin(), bytes.end());
        return true;
    }

    uint32_t index = 0;
    if (!reader.u32(index)) {
        error = reader.error();
        return false;
    }
    if (index == UINT32_MAX) {
        value.clear();
        return true;
    }
    if (index >= string_table_.size()) {
        error = "NIF string table index " + std::to_string(index) +
                " is out of range (" + std::to_string(string_table_.size()) + " strings)";
        return false;
    }
    value = string_table_[index];
    return true;
}

bool Document::read_roots(Reader& reader, std::string& error) {
    uint32_t count = 0;
    if (!reader.u32(count) || count > 100000) { error = "invalid NIF root count"; return false; }
    roots_.resize(count);
    for (auto& root : roots_) {
        if (!reader.i32(root)) { error = "truncated NIF root list"; return false; }
    }
    return true;
}

Reader Document::reader(size_t offset, size_t size) const {
    if (offset > data_.size()) return Reader();
    if (size == static_cast<size_t>(-1) || size > data_.size() - offset) size = data_.size() - offset;
    return Reader(data_.data() + offset, size, endian_);
}

} // namespace sunder::nif
