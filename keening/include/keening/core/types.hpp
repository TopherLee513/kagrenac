/**
 * @file keening/include/keening/core/types.hpp
 * @brief Shared metadata and lossless record types used by the format-independent reader.
 */

// keening/include/keening/core/types.hpp
// Raw, format-agnostic plugin primitives. No game-specific field meaning.
#pragma once

#include "keening/core/format.hpp"

#include <array>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace keening {

/**
 * Raw 32-bit plugin record/reference identifier used by TES4-family formats.
 * Resolution into a source plugin and local object identifier is load-order
 * context; the raw value must remain unchanged when records are copied/exported.
 */
using FormID = uint32_t;

struct MasterInfo {
    std::string name;
    uint64_t size = 0;
};

struct HEDRData {
    float version = 0.f;
    uint32_t file_type = 0;       // TES3: 0=ESP 1=ESM; TES4+ may differ
    std::string author;
    std::string description;
    uint32_t num_records = 0;
    uint32_t next_object_id = 0;  // TES4+ HEDR
    std::vector<MasterInfo> masters;
};

/** Raw subrecord: fourCC + payload. Decoding is the caller's job. */
struct SubRecord {
    std::string type;
    std::vector<uint8_t> data;

    std::string as_string() const {
        if (data.empty()) return {};
        size_t n = data.size();
        while (n > 0 && data[n - 1] == 0) --n;
        return std::string(reinterpret_cast<const char*>(data.data()), n);
    }

    template <typename T>
    T as(size_t offset = 0) const {
        T v{};
        if (offset + sizeof(T) <= data.size())
            std::memcpy(&v, data.data() + offset, sizeof(T));
        return v;
    }
};

/** Raw TES4-family GRUP header fields, retained in outer-to-inner order. */
struct Tes4GroupHeader {
    uint32_t label = 0;
    uint32_t type = 0;
    uint16_t stamp = 0;
    uint16_t unknown = 0;
    std::array<uint8_t, 6> extended_unknown{}; // FO3/FNV GRUP tail
};

/** Raw record: type + flags + form_id + subrecords. */
struct ESMRecord {
    std::string type;
    uint32_t flags = 0;
    FormID form_id = 0; // TES3 often 0; TES4+ real FormIDs
    // TES3: the 4-byte field between dataSize and flags.
    // TES4+: version-control field. Kept separately so raw records can be re-emitted.
    uint32_t auxiliary = 0;
    // FO3/FNV 24-byte record-header fields; Oblivion leaves these zero.
    uint16_t form_version = 0;
    uint16_t auxiliary2 = 0;
    /** Owning cell (or other parent) FormID from GRUP context. TES4+ only. */
    FormID parent_form_id = 0;
    /** GRUP headers that contain this record; empty for TES3 records. */
    std::vector<Tes4GroupHeader> group_path;
    std::vector<SubRecord> subrecords;

    const SubRecord* find(const std::string& t) const {
        for (const auto& s : subrecords)
            if (s.type == t) return &s;
        return nullptr;
    }

    std::string get_string(const std::string& t) const {
        if (const auto* s = find(t)) return s->as_string();
        return {};
    }
};

/** Cheap classification without loading record bodies. */
struct EsmProbeInfo {
    EsmFormat format = EsmFormat::Unknown;
    GameId game = GameId::Unknown;
    std::string magic; // "TES3" / "TES4" / …
    uint32_t header_data_size = 0;
    bool is_master = false; // extension + flags heuristic
    std::string path;
};

EsmProbeInfo probe_esm(const std::string& path);
GameId detect_game_id(const std::string& plugin_path);

} // namespace keening
