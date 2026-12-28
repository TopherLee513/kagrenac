/**
 * @file keening/src/core/esm_reader.cpp
 * @brief esm reader.
 */

// keening/src/core/esm_reader.cpp
#include "console_output.hpp"
#include "keening/core/esm_reader.hpp"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <limits>
#include <map>
#include "inflate_buffer.hpp"

namespace fs = std::filesystem;

namespace keening {

namespace {
bool game_matches_format(GameId game, EsmFormat format) {
    switch (format) {
    case EsmFormat::TES3: return game == GameId::Tes3;
    case EsmFormat::TES4:
        return game == GameId::Tes4 || game == GameId::Fo3 || game == GameId::Fnv;
    case EsmFormat::TES5: return game == GameId::Tes5;
    default: return false;
    }
}

bool uses_tes4_extended_record_header(GameId game) {
    return game == GameId::Fo3 || game == GameId::Fnv;
}

uint16_t read_u16_le(const uint8_t* bytes) {
    return static_cast<uint16_t>(bytes[0]) | (static_cast<uint16_t>(bytes[1]) << 8);
}

uint32_t read_u32_le(const uint8_t* bytes) {
    return static_cast<uint32_t>(bytes[0]) |
        (static_cast<uint32_t>(bytes[1]) << 8) |
        (static_cast<uint32_t>(bytes[2]) << 16) |
        (static_cast<uint32_t>(bytes[3]) << 24);
}

bool read_u16_le(std::ifstream& stream, uint16_t& value) {
    uint8_t bytes[2]{};
    stream.read(reinterpret_cast<char*>(bytes), sizeof(bytes));
    if (stream.gcount() != static_cast<std::streamsize>(sizeof(bytes))) return false;
    value = read_u16_le(bytes);
    return true;
}

bool read_u32_le(std::ifstream& stream, uint32_t& value) {
    uint8_t bytes[4]{};
    stream.read(reinterpret_cast<char*>(bytes), sizeof(bytes));
    if (stream.gcount() != static_cast<std::streamsize>(sizeof(bytes))) return false;
    value = read_u32_le(bytes);
    return true;
}

int inflate_tes4_record(GameId game, Bytef* output, uLongf* output_size,
                        const Bytef* input, uLong input_size) {
    int result = kagrenac::inflate_buffer(output, output_size, input, input_size);
    if (result != Z_DATA_ERROR || game != GameId::Fnv || input_size < 10)
        return result;

    // One retail Fallout: New Vegas LAND record has a valid zlib header and
    // complete DEFLATE stream, but an incorrect Adler-32 trailer. Retry only
    // after the normal zlib path reports a data error, and accept only when
    // the raw stream consumes every DEFLATE byte and produces the declared
    // output length. This does not relax malformed-size or truncated-stream
    // checks for other records.
    const uint8_t cmf = input[0];
    const uint8_t flg = input[1];
    const uint16_t zlib_header = static_cast<uint16_t>(cmf << 8) | flg;
    if ((cmf & 0x0fu) != Z_DEFLATED || (cmf >> 4) > 7 ||
        zlib_header % 31 != 0 || (flg & 0x20u) != 0)
        return result;

    const uLong raw_size = input_size - 6;
    if (raw_size > std::numeric_limits<uInt>::max() ||
        *output_size > std::numeric_limits<uInt>::max())
        return result;

    z_stream stream{};
    const int init_result = inflateInit2(&stream, -MAX_WBITS);
    if (init_result != Z_OK)
        return init_result;
    stream.next_in = const_cast<Bytef*>(input + 2);
    stream.avail_in = static_cast<uInt>(raw_size);
    stream.next_out = output;
    stream.avail_out = static_cast<uInt>(*output_size);
    result = inflate(&stream, Z_FINISH);
    const uLong decoded_size = stream.total_out;
    const bool complete = result == Z_STREAM_END && stream.avail_in == 0 &&
        decoded_size == *output_size;
    inflateEnd(&stream);

    if (!complete)
        return result == Z_STREAM_END ? Z_DATA_ERROR : result;
    *output_size = decoded_size;
    return Z_OK;
}
} // namespace

// ─── Game helpers ───────────────────────────────────────────────────────────

GameId game_id_from_string(const std::string& s) {
    std::string x = s;
    for (char& c : x) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (x == "tes3" || x == "morrowind") return GameId::Tes3;
    if (x == "tes4" || x == "oblivion") return GameId::Tes4;
    if (x == "fo3" || x == "fallout3") return GameId::Fo3;
    if (x == "fnv" || x == "fonv" || x == "newvegas") return GameId::Fnv;
    if (x == "tes5" || x == "skyrim") return GameId::Tes5;
    return GameId::Unknown;
}

bool game_id_supported(GameId id) {
    return id == GameId::Tes3 || id == GameId::Tes4 || id == GameId::Fo3 || id == GameId::Fnv;
}

static std::string read_plugin_tag(const std::string& plugin_path) {
    std::ifstream f(plugin_path, std::ios::binary);
    if (!f) return {};
    char tag[5] = {};
    f.read(tag, 4);
    if (!f) return {};
    for (int i = 0; i < 4; ++i) {
        const unsigned char c = static_cast<unsigned char>(tag[i]);
        if (c < 32 || c > 126) return {};
    }
    return std::string(tag, 4);
}

GameId detect_game_id(const std::string& plugin_path) {
    const std::string tag = read_plugin_tag(plugin_path);
    if (tag == "TES3") return GameId::Tes3;
    if (tag == "TES4") {
        std::string lower = plugin_path;
        for (char& c : lower) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (lower.find("falloutnv") != std::string::npos || lower.find("fnv") != std::string::npos ||
            lower.find("new vegas") != std::string::npos)
            return GameId::Fnv;
        if (lower.find("fallout3") != std::string::npos || lower.find("fo3") != std::string::npos)
            return GameId::Fo3;
        if (lower.find("skyrim") != std::string::npos) return GameId::Tes5;
        return GameId::Tes4;
    }
    if (tag == "TES5") return GameId::Tes5;
    return GameId::Unknown;
}

EsmProbeInfo probe_esm(const std::string& path) {
    EsmProbeInfo info;
    info.path = path;
    std::ifstream f(path, std::ios::binary);
    if (!f) return info;
    char magic[5] = {};
    uint32_t size = 0;
    f.read(magic, 4);
    if (!f || !read_u32_le(f, size)) return info;
    info.magic = std::string(magic, 4);
    info.header_data_size = size;
    if (info.magic == "TES3") {
        info.format = EsmFormat::TES3;
        info.game = GameId::Tes3;
    } else if (info.magic == "TES4") {
        info.format = EsmFormat::TES4;
        info.game = detect_game_id(path);
    } else if (info.magic == "TES5") {
        info.format = EsmFormat::TES5;
        info.game = GameId::Tes5;
    }
    auto ext = fs::path(path).extension().string();
    for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    info.is_master = (ext == ".esm");
    return info;
}

// ─── I/O ────────────────────────────────────────────────────────────────────

bool ESMReader::read_exact(std::ifstream& f, void* buf, size_t n) {
    f.read(reinterpret_cast<char*>(buf), static_cast<std::streamsize>(n));
    return static_cast<size_t>(f.gcount()) == n;
}

// ─── TES3 ───────────────────────────────────────────────────────────────────
//
// On-disk record (Dave Humphrey / OpenMW):
//   type[4]  dataSize[4]  unknown[4]  flags[4]   ← 16-byte header
//   subrecords...                                 ← exactly dataSize bytes
// dataSize does NOT include unknown/flags.
// Subrecord: type[4] dataSize[4] data[dataSize]

bool ESMReader::parse_tes3_header_record(std::ifstream& f, uint32_t size) {
    uint32_t unknown = 0, flags = 0;
    if (!read_exact(f, &unknown, 4) || !read_exact(f, &flags, 4)) {
        m_error = "Failed reading TES3 unknown/flags";
        return false;
    }

    m_header_record = ESMRecord{};
    m_header_record.type = "TES3";
    m_header_record.auxiliary = unknown;
    m_header_record.flags = flags;

    uint32_t remaining = size;
    while (remaining >= 8) {
        char stype[5] = {};
        uint32_t ssize = 0;
        if (!read_exact(f, stype, 4) || !read_exact(f, &ssize, 4)) {
            m_error = "Truncated subrecord in TES3 header";
            return false;
        }
        remaining -= 8;
        if (ssize > remaining) {
            m_error = "Subrecord overruns TES3 header (type: " + std::string(stype) +
                      ", size: " + std::to_string(ssize) +
                      ", remaining: " + std::to_string(remaining) + ")";
            return false;
        }

        SubRecord sr;
        sr.type = stype;
        sr.data.resize(ssize);
        if (ssize && !read_exact(f, sr.data.data(), ssize)) {
            m_error = "Failed reading TES3 header subrecord " + sr.type;
            return false;
        }
        remaining -= ssize;
        m_header_record.subrecords.push_back(sr);

        // Decode the standard header fields from the retained raw bytes.
        if (sr.type == "HEDR") {
            if (ssize < 300) {
                m_error = "HEDR too small (need 300, got " + std::to_string(ssize) + ")";
                return false;
            }
            std::memcpy(&m_hedr.version, sr.data.data(), 4);
            std::memcpy(&m_hedr.file_type, sr.data.data() + 4, 4);
            const char* author = reinterpret_cast<const char*>(sr.data.data() + 8);
            const char* desc = reinterpret_cast<const char*>(sr.data.data() + 40);
            m_hedr.author.assign(author, std::find(author, author + 32, '\0'));
            m_hedr.description.assign(desc, std::find(desc, desc + 256, '\0'));
            std::memcpy(&m_hedr.num_records, sr.data.data() + 296, 4);
        } else if (sr.type == "MAST") {
            MasterInfo m;
            m.name = sr.as_string();
            m_hedr.masters.push_back(std::move(m));
        } else if (sr.type == "DATA" && !m_hedr.masters.empty() && ssize >= 8) {
            uint64_t sz = 0;
            std::memcpy(&sz, sr.data.data(), 8);
            m_hedr.masters.back().size = sz;
        }
    }
    if (remaining) {
        // A valid TES3 header normally has no trailing bytes, but preserve the
        // exact byte count by rejecting malformed/truncated structure rather
        // than silently dropping it.
        m_error = "TES3 header contains trailing bytes";
        return false;
    }
    return true;
}

bool ESMReader::parse_tes3_record_body(std::ifstream& f, ESMRecord& rec, uint32_t size) {
    // unknown[4] + flags[4] outside dataSize; subrecords = size bytes
    uint32_t unknown = 0;
    if (!read_exact(f, &unknown, 4) || !read_exact(f, &rec.flags, 4)) {
        m_error = "Failed reading unknown/flags for " + rec.type;
        return false;
    }
    rec.auxiliary = unknown;
    rec.form_id = 0; // TES3 has no FormID in this position.

    uint32_t remaining = size;
    while (remaining >= 8) {
        char stype[5] = {};
        uint32_t ssize = 0;
        if (!read_exact(f, stype, 4) || !read_exact(f, &ssize, 4)) {
            m_error = "Truncated subrecord in " + rec.type;
            return false;
        }
        remaining -= 8;
        if (ssize > remaining) {
            m_error = "Subrecord overruns " + rec.type + " (sub=" + std::string(stype) +
                      " sz=" + std::to_string(ssize) + " rem=" + std::to_string(remaining) + ")";
            return false;
        }
        SubRecord sr;
        sr.type = stype;
        sr.data.resize(ssize);
        if (ssize && !read_exact(f, sr.data.data(), ssize)) {
            m_error = "Failed reading subrecord " + sr.type;
            return false;
        }
        remaining -= ssize;
        rec.subrecords.push_back(std::move(sr));
    }
    if (remaining)
        f.seekg(static_cast<std::streamoff>(remaining), std::ios::cur);
    return true;
}

// ─── TES4 (Oblivion) ────────────────────────────────────────────────────────
//
// Oblivion record header = 20 bytes:
//   type[4] dataSize[4] flags[4] formId[4] versionControl[4]
// Fallout 3/New Vegas extend this to 24 bytes with formVersion[2] + vc2[2].
// dataSize = subrecord payload ONLY (does not include flags/formId/vc).
// Subrecord header (Oblivion) = type[4] + size[uint16]  (6 bytes).
//
// GRUP header = 20 bytes:
//   type[4] groupSize[4] label[4] groupType[4] stamp[2] unknown[2]
// groupSize includes the entire 20-byte header.

bool ESMReader::parse_tes4_header_record(std::ifstream& f, uint32_t data_size) {
    uint32_t flags = 0, form_id = 0, vc = 0;
    if (!read_u32_le(f, flags) || !read_u32_le(f, form_id) || !read_u32_le(f, vc)) {
        m_error = "TES4 header: flags/formId/vc";
        return false;
    }
    m_is_master = (flags & 0x1) != 0;
    m_header_record = ESMRecord{};
    m_header_record.type = "TES4";
    m_header_record.flags = flags;
    m_header_record.form_id = form_id;
    m_header_record.auxiliary = vc;
    if (uses_tes4_extended_record_header(m_game_id) &&
        (!read_u16_le(f, m_header_record.form_version) ||
         !read_u16_le(f, m_header_record.auxiliary2))) {
        m_error = "TES4 extended header: formVersion/vc2";
        return false;
    }

    std::vector<uint8_t> payload(data_size);
    if (data_size && !read_exact(f, payload.data(), data_size)) {
        m_error = "TES4 truncated header payload";
        return false;
    }

    size_t offset = 0;
    uint32_t extended_size = 0;
    while (offset < payload.size()) {
        if (payload.size() - offset < 6) {
            m_error = "TES4 header has a truncated subrecord header";
            return false;
        }
        const std::string type(reinterpret_cast<const char*>(payload.data() + offset), 4);
        const uint16_t short_size = read_u16_le(payload.data() + offset + 4);
        offset += 6;

        if (type == "XXXX") {
            if (short_size != 4 || payload.size() - offset < 4) {
                m_error = "TES4 header has an invalid XXXX extended-size marker";
                return false;
            }
            SubRecord marker;
            marker.type = type;
            marker.data.assign(payload.begin() + static_cast<std::ptrdiff_t>(offset),
                               payload.begin() + static_cast<std::ptrdiff_t>(offset + 4));
            extended_size = read_u32_le(payload.data() + offset);
            offset += 4;
            m_header_record.subrecords.push_back(std::move(marker));
            continue;
        }

        const uint32_t subrecord_size = extended_size ? extended_size : short_size;
        if (extended_size && short_size != 0) {
            m_error = "TES4 extended subrecord is missing its zero-sized following header";
            return false;
        }
        extended_size = 0;
        if (subrecord_size > payload.size() - offset) {
            m_error = "TES4 header subrecord overrun: " + type;
            return false;
        }
        SubRecord subrecord;
        subrecord.type = type;
        subrecord.data.assign(payload.begin() + static_cast<std::ptrdiff_t>(offset),
                              payload.begin() + static_cast<std::ptrdiff_t>(offset + subrecord_size));
        offset += subrecord_size;

        if (type == "HEDR") {
            if (subrecord_size < 12) {
                m_error = "TES4 HEDR too small";
                return false;
            }
            const uint32_t version_bits = read_u32_le(subrecord.data.data());
            std::memcpy(&m_hedr.version, &version_bits, sizeof(version_bits));
            m_hedr.num_records = read_u32_le(subrecord.data.data() + 4);
            m_hedr.next_object_id = read_u32_le(subrecord.data.data() + 8);
        } else if (type == "CNAM") {
            m_hedr.author = subrecord.as_string();
        } else if (type == "SNAM") {
            m_hedr.description = subrecord.as_string();
        } else if (type == "MAST") {
            m_hedr.masters.push_back({subrecord.as_string(), 0});
        } else if (type == "DATA" && !m_hedr.masters.empty() && subrecord_size >= 8) {
            uint64_t master_size = 0;
            for (int byte_index = 0; byte_index < 8; ++byte_index)
                master_size |= static_cast<uint64_t>(subrecord.data[byte_index]) << (byte_index * 8);
            m_hedr.masters.back().size = master_size;
        }
        m_header_record.subrecords.push_back(std::move(subrecord));
    }
    if (extended_size) {
        m_error = "TES4 header ends after an XXXX extended-size marker";
        return false;
    }
    return true;
}

bool ESMReader::parse_tes4_record_body(std::ifstream& f, ESMRecord& rec, uint32_t data_size) {
    // Oblivion: subrecord = type[4] + size[uint16] + payload.
    // Flag 0x00040000 = zlib-compressed payload (uint32 uncompressed size + deflate).
    constexpr uint32_t kCompressed = 0x00040000u;
    uint32_t vc = 0;
    if (!read_u32_le(f, rec.flags) || !read_u32_le(f, rec.form_id) ||
        !read_u32_le(f, vc)) {
        m_error = "TES4 record flags/formId/vc for " + rec.type;
        return false;
    }
    rec.auxiliary = vc;
    if (uses_tes4_extended_record_header(m_game_id) &&
        (!read_u16_le(f, rec.form_version) || !read_u16_le(f, rec.auxiliary2))) {
        m_error = "TES4 extended record header formVersion/vc2 for " + rec.type;
        return false;
    }

    std::vector<uint8_t> payload(data_size);
    if (data_size && !read_exact(f, payload.data(), data_size)) {
        m_error = "TES4 record payload " + rec.type;
        return false;
    }

    const uint8_t* buf = payload.data();
    size_t len = payload.size();

    if (rec.flags & kCompressed) {
        if (len < 4) {
            m_error = "TES4 compressed record is missing its uncompressed-size prefix in " + rec.type;
            return false;
        }
        const uint32_t uncomp_size = read_u32_le(buf);
        if (uncomp_size == 0 || uncomp_size > 64u * 1024u * 1024u) {
            m_error = "TES4 bad uncompressed size in " + rec.type;
            return false;
        }
        std::vector<uint8_t> decoded(uncomp_size);
        uLongf dest_len = uncomp_size;
        int z = inflate_tes4_record(m_game_id, decoded.data(), &dest_len, buf + 4,
                                    static_cast<uLong>(len - 4));
        if (z != Z_OK || dest_len != uncomp_size) {
            m_error = z != Z_OK
                ? "TES4 zlib decompress failed in " + rec.type + " formId=" +
                    std::to_string(rec.form_id) + " code=" + std::to_string(z)
                : "TES4 compressed record size mismatch in " + rec.type;
            return false;
        }
        payload.swap(decoded);
        buf = payload.data();
        len = static_cast<size_t>(dest_len);
    }

    size_t off = 0;
    uint32_t extended_size = 0;
    while (off < len) {
        if (len - off < 6) {
            m_error = "TES4 record has a truncated subrecord header in " + rec.type;
            return false;
        }
        const std::string sub_type(reinterpret_cast<const char*>(buf + off), 4);
        const uint16_t short_size = read_u16_le(buf + off + 4);
        off += 6;

        if (sub_type == "XXXX") {
            if (short_size != 4 || len - off < 4) {
                m_error = "TES4 record has an invalid XXXX extended-size marker in " + rec.type;
                return false;
            }
            SubRecord marker;
            marker.type = sub_type;
            marker.data.assign(buf + off, buf + off + 4);
            extended_size = read_u32_le(buf + off);
            off += 4;
            rec.subrecords.push_back(std::move(marker));
            continue;
        }

        const uint32_t subrecord_size = extended_size ? extended_size : short_size;
        if (extended_size && short_size != 0) {
            m_error = "TES4 extended subrecord is missing its zero-sized following header in " + rec.type;
            return false;
        }
        extended_size = 0;
        if (subrecord_size > len - off) {
            m_error = "TES4 subrecord overrun in " + rec.type + ": " + sub_type;
            return false;
        }
        SubRecord sr;
        sr.type = sub_type;
        sr.data.assign(buf + off, buf + off + subrecord_size);
        off += subrecord_size;
        rec.subrecords.push_back(std::move(sr));
    }
    if (extended_size) {
        m_error = "TES4 record ends after an XXXX extended-size marker in " + rec.type;
        return false;
    }
    return true;
}

bool ESMReader::walk_tes4(std::ifstream& f, const std::set<std::string>* filter, int depth,
                          std::streamoff end_pos, uint32_t parent_form_id,
                          std::vector<Tes4GroupHeader> group_path,
                          std::streamoff file_end) {
    if (depth > 64) {
        m_error = "TES4 GRUP nesting too deep";
        return false;
    }
    const bool load_all = (filter == nullptr);
    const bool count_only = (filter != nullptr && filter->empty());
    while (f && f.peek() != EOF) {
        const auto pos = f.tellg();
        if (end_pos >= 0 && static_cast<std::streamoff>(pos) >= end_pos)
            break;

        char type[5] = {};
        uint32_t rsize = 0;
        if (!read_exact(f, type, 4)) break;
        if (!read_u32_le(f, rsize)) {
            m_error = "TES4 truncated size";
            return false;
        }
        const std::string t(type);

        if (t == "GRUP") {
            uint32_t label = 0, group_type = 0;
            uint16_t stamp = 0, unknown = 0;
            std::array<uint8_t, 6> extended_unknown{};
            const bool extended_header = uses_tes4_extended_record_header(m_game_id);
            const bool group_header_ok = read_u32_le(f, label) && read_u32_le(f, group_type) &&
                (extended_header
                    ? (read_u16_le(f, stamp) &&
                       static_cast<bool>(f.read(reinterpret_cast<char*>(extended_unknown.data()),
                                                static_cast<std::streamsize>(extended_unknown.size()))))
                    : ([&]() { uint16_t s = 0, u = 0;
                              if (!read_u16_le(f, s) || !read_u16_le(f, u)) return false;
                              stamp = s; unknown = u; return true; })());
            if (!group_header_ok) {
                m_error = "TES4 GRUP header";
                return false;
            }
            m_type_counts["GRUP"] += 1;
            const uint32_t group_header_size = extended_header ? 24u : 20u;
            if (rsize < group_header_size) {
                m_error = "TES4 GRUP size too small";
                return false;
            }
            const auto group_end =
                static_cast<std::streamoff>(pos) + static_cast<std::streamoff>(rsize);
            if ((end_pos >= 0 && group_end > end_pos) || group_end <= static_cast<std::streamoff>(pos)) {
                m_error = "TES4 GRUP exceeds its containing group";
                return false;
            }
            if (file_end < 0 || group_end > file_end) {
                m_error = "TES4 GRUP exceeds the plugin file";
                return false;
            }

            Tes4GroupHeader header{label, group_type, stamp, unknown, extended_unknown};
            auto child_path = group_path;
            child_path.push_back(header);
            uint32_t child_parent = parent_form_id;
            // Group labels are typed by the GRUP type, not guessed from their
            // byte representation (coordinates and FormIDs can resemble text).
            if (group_type == 1 || group_type == 6 || group_type == 7 ||
                group_type == 8 || group_type == 9 || group_type == 10)
                child_parent = label;
            if (rsize > group_header_size) {
                if (!walk_tes4(f, filter, depth + 1, group_end, child_parent,
                               std::move(child_path), file_end)) return false;
            }
            if (f.tellg() != group_end) {
                f.clear();
                f.seekg(group_end, std::ios::beg);
                if (!f) {
                    m_error = "TES4 failed to seek to the end of a GRUP";
                    return false;
                }
            }
            continue;
        }

        m_type_counts[t] += 1;
        bool want = load_all || (!count_only && filter && filter->count(t) > 0);
        const bool cell_scoped = m_collecting_cell_filter_ids || !m_cell_filter_form_ids.empty();
        const bool placed_reference = t == "REFR" || t == "ACHR" || t == "ACRE";
        const bool cell_record = t == "CELL";
        if (cell_scoped && placed_reference)
            want = want && m_cell_filter_form_ids.count(parent_form_id) != 0;
        if (cell_scoped && cell_record) {
            want = false;
            if (filter && filter->count("CELL") > 0) {
                if (m_collecting_cell_filter_ids) {
                    want = true;
                } else {
                    const auto record_header = f.tellg();
                    uint32_t flags = 0;
                    uint32_t form_id = 0;
                    if (!read_u32_le(f, flags) || !read_u32_le(f, form_id)) {
                        m_error = "TES4 failed to inspect CELL FormID while filtering";
                        return false;
                    }
                    f.seekg(record_header);
                    if (!f) {
                        m_error = "TES4 failed to rewind CELL header while filtering";
                        return false;
                    }
                    want = m_cell_filter_form_ids.count(form_id) != 0;
                }
            }
        }
        if (want && !count_only) {
            ESMRecord rec;
            rec.type = t;
            rec.group_path = group_path;
            if (!parse_tes4_record_body(f, rec, rsize)) return false;
            // Inherit cell context for placed refs / actors.
            rec.parent_form_id = parent_form_id;
            if (placed_reference)
                m_reference_parent_index[rec.form_id] = {parent_form_id, rec.flags};
            if (cell_scoped && cell_record) {
                if (m_collecting_cell_filter_ids) {
                    const auto* edid = rec.find("EDID");
                    std::string editor_id;
                    if (edid) {
                        const auto end = std::find(edid->data.begin(), edid->data.end(), uint8_t{0});
                        editor_id.assign(edid->data.begin(), end);
                        std::transform(editor_id.begin(), editor_id.end(), editor_id.begin(), [](unsigned char ch) {
                            return static_cast<char>(std::tolower(ch));
                        });
                    }
                    const bool is_target = m_cell_editor_id_filters.count(editor_id) != 0;
                    if (is_target) {
                        m_cell_filter_form_ids.insert(rec.form_id);
                        m_cell_filter_matched_editor_ids.insert(editor_id);
                    }
                    if (is_target || m_collect_all_cell_metadata) {
                        m_records.push_back(std::move(rec));
                        invalidate_record_index();
                    }
                } else if (m_cell_filter_form_ids.count(rec.form_id) != 0) {
                    m_records.push_back(std::move(rec));
                    invalidate_record_index();
                }
            } else {
                m_records.push_back(std::move(rec));
                invalidate_record_index();
            }
        } else {
            const auto record_header_tail = uses_tes4_extended_record_header(m_game_id) ? 16 : 12;
            if (placed_reference) {
                uint32_t flags = 0;
                uint32_t form_id = 0;
                if (!read_u32_le(f, flags) || !read_u32_le(f, form_id)) {
                    m_error = "TES4 failed to index placed reference " + t;
                    return false;
                }
                m_reference_parent_index[form_id] = {parent_form_id, flags};
                if (m_collecting_cell_filter_ids && m_collect_all_cell_metadata &&
                    filter && filter->count(t) > 0 &&
                    !m_cell_filter_form_ids.count(parent_form_id)) {
                    m_deferred_cell_references.push_back({
                        static_cast<std::streamoff>(pos), rsize, parent_form_id,
                        m_records.size(), t, group_path});
                }
                f.seekg(static_cast<std::streamoff>(record_header_tail - 8) + rsize, std::ios::cur);
            } else {
                f.seekg(static_cast<std::streamoff>(record_header_tail) + rsize, std::ios::cur);
            }
            if (!f) {
                m_error = "TES4 failed to skip record " + t;
                return false;
            }
        }
    }
    return true;
}

// ─── Public load ────────────────────────────────────────────────────────────

bool ESMReader::load_header_only(const std::string& file_path) {
    return load_header_only(file_path, GameId::Unknown);
}

bool ESMReader::load_header_only(const std::string& file_path, GameId game_hint) {
    m_error.clear();
    m_loaded = false;
    m_hedr = HEDRData{};
    m_header_record = ESMRecord{};
    m_records.clear();
    invalidate_record_index();
    m_type_counts.clear();
    m_reference_parent_index.clear();
    m_file_path = file_path;
    m_plugin_name = fs::path(file_path).stem().string();
    m_format = EsmFormat::Unknown;
    m_game_id = game_hint == GameId::Unknown ? detect_game_id(file_path) : game_hint;
    m_is_master = false;

    std::ifstream f(file_path, std::ios::binary);
    if (!f) {
        m_error = "Cannot open: " + file_path;
        return false;
    }

    char magic[5] = {};
    uint32_t size = 0;
    if (!read_exact(f, magic, 4) || !read_u32_le(f, size)) {
        m_error = "File too short";
        return false;
    }

    const std::string mag(magic);
    if (mag == "TES3") {
        m_format = EsmFormat::TES3;
        if (!parse_tes3_header_record(f, size)) return false;
        auto ext = fs::path(file_path).extension().string();
        for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        m_is_master = (ext == ".esm") || (m_hedr.file_type == 1);
    } else if (mag == "TES4") {
        m_format = EsmFormat::TES4;
        if (!parse_tes4_header_record(f, size)) return false;
        if (!m_is_master) {
            auto ext = fs::path(file_path).extension().string();
            for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            m_is_master = (ext == ".esm");
        }
    } else {
        m_error = std::string("Not a TES plugin (got \"") + mag + "\")";
        return false;
    }

    if (game_hint != GameId::Unknown) {
        if (!game_matches_format(game_hint, m_format)) {
            m_error = "Game hint " + std::string(game_id_to_string(game_hint)) +
                " is incompatible with plugin format " + esm_format_string(m_format);
            return false;
        }
        // The hint is already installed before decoding the TES4 record header,
        // since FO3/FNV use the 24-byte layout.
    }

    m_loaded = true;
    return true;
}

bool ESMReader::load_filtered(const std::string& file_path, const std::set<std::string>* filter,
                              GameId game_hint) {
    if (!load_header_only(file_path, game_hint)) return false;

    std::ifstream f(file_path, std::ios::binary);
    if (!f) {
        m_error = "Cannot reopen: " + file_path;
        m_loaded = false;
        return false;
    }

    char magic[5] = {};
    uint32_t size = 0;
    if (!read_exact(f, magic, 4) || !read_u32_le(f, size)) {
        m_error = "Failed re-reading header";
        m_loaded = false;
        return false;
    }

    m_records.clear();
    invalidate_record_index();
    m_type_counts.clear();
    if (m_hedr.num_records > 0 && m_hedr.num_records < 10000000u)
        m_records.reserve(m_hedr.num_records);

    if (m_format == EsmFormat::TES3) {
        // After type+dataSize: still unknown+flags (8) + dataSize subrecords
        f.seekg(static_cast<std::streamoff>(8 + size), std::ios::cur);

        const bool load_all = (filter == nullptr);
        const bool count_only = (filter != nullptr && filter->empty());

        while (f && f.peek() != EOF) {
            char type[5] = {};
            uint32_t rsize = 0;
            if (!read_exact(f, type, 4)) break;
            if (!read_exact(f, &rsize, 4)) {
                m_error = "Truncated record size";
                m_loaded = false;
                return false;
            }
            const std::string t(type);
            m_type_counts[t] += 1;

            const bool want = load_all || (!count_only && filter->count(t) > 0);
            if (want && !count_only) {
                ESMRecord rec;
                rec.type = t;
                if (!parse_tes3_record_body(f, rec, rsize)) {
                    m_loaded = false;
                    return false;
                }
                m_records.push_back(std::move(rec));
                invalidate_record_index();
            } else {
                // unknown+flags (8) + subrecords (rsize)
                f.seekg(static_cast<std::streamoff>(8 + rsize), std::ios::cur);
            }
        }
    } else if (m_format == EsmFormat::TES4) {
        // After type+dataSize: Oblivion has 12 header bytes; FO3/FNV have 16.
        const auto header_tail = uses_tes4_extended_record_header(m_game_id) ? 16 : 12;
        f.seekg(static_cast<std::streamoff>(header_tail + size), std::ios::cur);
        const auto records_start = f.tellg();
        f.seekg(0, std::ios::end);
        const auto file_end = f.tellg();
        f.seekg(records_start);
        if (file_end < 0 || records_start < 0 || records_start > file_end ||
            !walk_tes4(f, filter, 0, -1, 0, {}, static_cast<std::streamoff>(file_end))) {
            m_loaded = false;
            if (m_error.empty()) m_error = "Invalid TES4 record stream bounds";
            return false;
        }
    }

    m_loaded = true;
    return true;
}

bool ESMReader::load(const std::string& file_path) {
    return load_filtered(file_path, nullptr);
}

bool ESMReader::load(const std::string& file_path, GameId game_hint) {
    return load_filtered(file_path, nullptr, game_hint);
}

bool ESMReader::load_types(const std::string& file_path, const std::set<std::string>& types) {
    return load_filtered(file_path, &types);
}

bool ESMReader::load_types(const std::string& file_path, const std::set<std::string>& types,
                           GameId game_hint) {
    return load_filtered(file_path, &types, game_hint);
}

bool ESMReader::load_types_for_cell(const std::string& file_path, const std::set<std::string>& types,
                                    const std::string& cell_editor_id, GameId game_hint) {
    return load_types_for_cells(file_path, types, std::set<std::string>{cell_editor_id}, game_hint);
}

bool ESMReader::load_types_for_cells(const std::string& file_path, const std::set<std::string>& types,
                                     const std::set<std::string>& cell_editor_ids, GameId game_hint) {
    return load_types_for_cells_impl(file_path, types, cell_editor_ids, game_hint, false);
}

bool ESMReader::load_types_for_cell_with_all_cells(
        const std::string& file_path, const std::set<std::string>& types,
        const std::string& cell_editor_id, GameId game_hint) {
    return load_types_for_cells_impl(file_path, types, {cell_editor_id}, game_hint, true);
}

bool ESMReader::load_types_for_cells_impl(const std::string& file_path,
        const std::set<std::string>& types, const std::set<std::string>& cell_editor_ids,
        GameId game_hint, bool include_all_cells) {
    if (game_hint != GameId::Tes4 && game_hint != GameId::Fo3 && game_hint != GameId::Fnv) {
        m_error = "CELL-scoped loading requires a TES4-family game hint";
        return false;
    }
    if (cell_editor_ids.empty() || cell_editor_ids.count("") != 0) {
        m_error = "CELL-scoped TES4 load requires one or more CELL editor IDs";
        return false;
    }

    if (include_all_cells) {
        m_cell_editor_id_filters.clear();
        for (auto cell_editor_id : cell_editor_ids) {
            std::transform(cell_editor_id.begin(), cell_editor_id.end(), cell_editor_id.begin(),
                [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
            m_cell_editor_id_filters.insert(std::move(cell_editor_id));
        }
        m_cell_filter_matched_editor_ids.clear();
        m_cell_filter_form_ids.clear();
        m_deferred_cell_references.clear();
        m_collecting_cell_filter_ids = true;
        m_collect_all_cell_metadata = true;

        auto scan_types = types;
        scan_types.insert("CELL");
        bool loaded = load_filtered(file_path, &scan_types, game_hint);
        m_collecting_cell_filter_ids = false;
        m_collect_all_cell_metadata = false;

        if (loaded && m_cell_filter_matched_editor_ids.size() != m_cell_editor_id_filters.size()) {
            m_error = "One or more TES4 CELL editor IDs were not found in " + file_path;
            loaded = false;
        }

        if (loaded && !m_deferred_cell_references.empty()) {
            std::vector<std::pair<std::size_t, ESMRecord>> resolved_deferred;
            resolved_deferred.reserve(m_deferred_cell_references.size());
            std::ifstream deferred_file(file_path, std::ios::binary);
            if (!deferred_file) {
                m_error = "Cannot reopen for deferred TES4 CELL references: " + file_path;
                loaded = false;
            } else {
                for (const auto& deferred : m_deferred_cell_references) {
                    if (!m_cell_filter_form_ids.count(deferred.parent_form_id)) continue;
                    deferred_file.clear();
                    deferred_file.seekg(deferred.record_offset + 8, std::ios::beg);
                    if (!deferred_file) {
                        m_error = "TES4 failed to seek to deferred placed reference " + deferred.type;
                        loaded = false;
                        break;
                    }
                    ESMRecord record;
                    record.type = deferred.type;
                    record.group_path = deferred.group_path;
                    if (!parse_tes4_record_body(deferred_file, record, deferred.data_size)) {
                        loaded = false;
                        break;
                    }
                    record.parent_form_id = deferred.parent_form_id;
                    m_reference_parent_index[record.form_id] = {
                        deferred.parent_form_id, record.flags};
                    resolved_deferred.emplace_back(deferred.parsed_record_index,
                        std::move(record));
                }
            }
            if (loaded && !resolved_deferred.empty()) {
                std::stable_sort(resolved_deferred.begin(), resolved_deferred.end(),
                    [](const auto& left, const auto& right) {
                        return left.first < right.first;
                    });
                std::vector<ESMRecord> ordered_records;
                ordered_records.reserve(m_records.size() + resolved_deferred.size());
                std::size_t deferred_index = 0;
                for (std::size_t parsed_index = 0; parsed_index <= m_records.size(); ++parsed_index) {
                    while (deferred_index < resolved_deferred.size() &&
                           resolved_deferred[deferred_index].first <= parsed_index) {
                        ordered_records.push_back(std::move(
                            resolved_deferred[deferred_index].second));
                        ++deferred_index;
                    }
                    if (parsed_index < m_records.size())
                        ordered_records.push_back(std::move(m_records[parsed_index]));
                }
                m_records = std::move(ordered_records);
                invalidate_record_index();
            }
        }

        m_cell_editor_id_filters.clear();
        m_cell_filter_matched_editor_ids.clear();
        m_cell_filter_form_ids.clear();
        m_deferred_cell_references.clear();
        return loaded;
    }

    m_cell_editor_id_filters.clear();
    for (auto cell_editor_id : cell_editor_ids) {
        std::transform(cell_editor_id.begin(), cell_editor_id.end(), cell_editor_id.begin(),
            [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
        m_cell_editor_id_filters.insert(std::move(cell_editor_id));
    }
    m_cell_filter_matched_editor_ids.clear();
    m_cell_filter_form_ids.clear();
    m_collecting_cell_filter_ids = true;
    m_collect_all_cell_metadata = include_all_cells;
    const std::set<std::string> cell_types{"CELL"};
    if (!load_filtered(file_path, &cell_types, game_hint)) {
        m_cell_editor_id_filters.clear();
        m_cell_filter_matched_editor_ids.clear();
        m_cell_filter_form_ids.clear();
        m_collecting_cell_filter_ids = false;
        m_collect_all_cell_metadata = false;
        return false;
    }
    m_collecting_cell_filter_ids = false;
    if (m_cell_filter_matched_editor_ids.size() != m_cell_editor_id_filters.size()) {
        m_error = "One or more TES4 CELL editor IDs were not found in " + file_path;
        m_cell_editor_id_filters.clear();
        m_cell_filter_matched_editor_ids.clear();
        m_cell_filter_form_ids.clear();
        m_collect_all_cell_metadata = false;
        return false;
    }

    std::vector<ESMRecord> all_cells;
    if (include_all_cells) all_cells = std::move(m_records);
    auto scoped_types = types;
    if (include_all_cells) scoped_types.erase("CELL");
    bool loaded = load_types_for_cell_ids(file_path, scoped_types, m_cell_filter_form_ids, game_hint);
    if (loaded && include_all_cells) {
        auto scoped_records = std::move(m_records);
        m_records = std::move(all_cells);
        m_records.reserve(m_records.size() + scoped_records.size());
        for (auto& record : scoped_records) m_records.push_back(std::move(record));
        invalidate_record_index();
    }
    m_cell_editor_id_filters.clear();
    m_cell_filter_matched_editor_ids.clear();
    m_cell_filter_form_ids.clear();
    m_collecting_cell_filter_ids = false;
    m_collect_all_cell_metadata = false;
    return loaded;
}

bool ESMReader::load_types_for_cell_ids(const std::string& file_path,
                                        const std::set<std::string>& types,
                                        const std::set<uint32_t>& cell_form_ids,
                                        GameId game_hint) {
    if (game_hint != GameId::Tes4 && game_hint != GameId::Fo3 && game_hint != GameId::Fnv) {
        m_error = "CELL-scoped loading requires a TES4-family game hint";
        return false;
    }
    if (cell_form_ids.empty()) {
        m_error = "CELL-scoped TES4 load requires one or more CELL FormIDs";
        return false;
    }
    m_cell_editor_id_filters.clear();
    m_cell_filter_matched_editor_ids.clear();
    m_cell_filter_form_ids = cell_form_ids;
    m_collecting_cell_filter_ids = false;
    const bool loaded = load_filtered(file_path, &types, game_hint);
    m_cell_filter_form_ids.clear();
    return loaded;
}

std::vector<const ESMRecord*> ESMReader::records_of_type(const std::string& type) const {
    if (m_records_by_type_dirty) {
        m_records_by_type.clear();
        for (const auto& record : m_records) m_records_by_type[record.type].push_back(&record);
        m_records_by_type_dirty = false;
    }
    const auto it = m_records_by_type.find(type);
    return it == m_records_by_type.end() ? std::vector<const ESMRecord*>{} : it->second;
}

size_t ESMReader::count_of(const std::string& type) const {
    auto it = m_type_counts.find(type);
    return it == m_type_counts.end() ? 0 : it->second;
}

void ESMReader::print_info() const {
    if (!m_loaded) {
        kagrenac::console_output() << "No plugin loaded\n";
        return;
    }
    kagrenac::console_output() << "=== Header ===\n"
              << "  File:        " << m_file_path << "\n"
              << "  Name:        " << m_plugin_name << "\n"
              << "  Format:      " << esm_format_string(m_format) << "\n"
              << "  Game:        " << game_id_to_string(m_game_id) << "\n"
              << "  Type:        " << (m_is_master ? "ESM" : "ESP") << "\n"
              << "  Version:     " << m_hedr.version << "\n"
              << "  Author:      " << m_hedr.author << "\n"
              << "  Description: " << m_hedr.description << "\n"
              << "  Num records: " << m_hedr.num_records << "\n";
    if (m_format == EsmFormat::TES4)
        kagrenac::console_output() << "  NextObjId:   " << m_hedr.next_object_id << "\n";
    if (!m_hedr.masters.empty()) {
        kagrenac::console_output() << "  Masters:\n";
        for (const auto& m : m_hedr.masters)
            kagrenac::console_output() << "    - " << m.name << " (" << m.size << " bytes)\n";
    } else {
        kagrenac::console_output() << "  Masters:     (none)\n";
    }
    if (!m_records.empty())
        kagrenac::console_output() << "  Stored records: " << m_records.size() << "\n";
}

void ESMReader::print_type_summary() const {
    if (m_type_counts.empty()) {
        kagrenac::console_output() << "No type counts (header-only load?)\n";
        return;
    }
    std::map<std::string, size_t> sorted(m_type_counts.begin(), m_type_counts.end());
    kagrenac::console_output() << "=== Record types in file ===\n";
    size_t total = 0;
    for (const auto& [t, c] : sorted) {
        kagrenac::console_output() << "  " << t << ": " << c << "\n";
        total += c;
    }
    kagrenac::console_output() << "  TOTAL: " << total << "\n";
}

bool ESMReader::save_header_json(const std::string& output_path) const {
    if (!m_loaded) return false;
    std::ofstream out(output_path);
    if (!out) return false;
    out << "{\n"
        << "  \"plugin\": \"" << m_plugin_name << "\",\n"
        << "  \"format\": \"" << esm_format_string(m_format) << "\",\n"
        << "  \"type\": \"" << (m_is_master ? "ESM" : "ESP") << "\",\n"
        << "  \"game\": \"" << game_id_to_string(m_game_id) << "\",\n"
        << "  \"version\": " << m_hedr.version << ",\n"
        << "  \"author\": \"" << m_hedr.author << "\",\n"
        << "  \"description\": \"" << m_hedr.description << "\",\n"
        << "  \"num_records\": " << m_hedr.num_records << ",\n"
        << "  \"next_object_id\": " << m_hedr.next_object_id << ",\n"
        << "  \"masters\": [\n";
    for (size_t i = 0; i < m_hedr.masters.size(); ++i) {
        out << "    {\"name\": \"" << m_hedr.masters[i].name
            << "\", \"size\": " << m_hedr.masters[i].size << "}";
        if (i + 1 < m_hedr.masters.size()) out << ",";
        out << "\n";
    }
    out << "  ]\n}\n";
    return true;
}

} // namespace keening
