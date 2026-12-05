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
#include <map>
#include "inflate_buffer.hpp"

namespace fs = std::filesystem;

namespace keening {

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
    f.read(reinterpret_cast<char*>(&size), 4);
    if (!f) return info;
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
// Record header = 20 bytes:
//   type[4] dataSize[4] flags[4] formId[4] versionControl[4]
// dataSize = subrecord payload ONLY (does not include flags/formId/vc).
// Subrecord header (Oblivion) = type[4] + size[uint16]  (6 bytes).
//
// GRUP header = 20 bytes:
//   type[4] groupSize[4] label[4] stamp[4] unknown[4]
// groupSize includes the entire 20-byte header.

bool ESMReader::parse_tes4_header_record(std::ifstream& f, uint32_t data_size) {
    // Oblivion subrecord header = type[4] + size[uint16] (6 bytes).
    uint32_t flags = 0, form_id = 0, vc = 0;
    if (!read_exact(f, &flags, 4) || !read_exact(f, &form_id, 4) || !read_exact(f, &vc, 4)) {
        m_error = "TES4 header: flags/formId/vc";
        return false;
    }
    m_is_master = (flags & 0x1) != 0;

    uint32_t remaining = data_size;
    while (remaining >= 6) {
        char stype[5] = {};
        uint16_t ssize16 = 0;
        if (!read_exact(f, stype, 4) || !read_exact(f, &ssize16, 2)) {
            m_error = "TES4 header truncated subrecord";
            return false;
        }
        remaining -= 6;
        uint32_t ssize = ssize16;
        if (ssize > remaining) {
            m_error = "TES4 header subrecord overrun";
            return false;
        }
        const std::string type(stype);

        if (type == "HEDR") {
            if (ssize < 12) {
                m_error = "TES4 HEDR too small";
                return false;
            }
            if (!read_exact(f, &m_hedr.version, 4)) return false;
            if (!read_exact(f, &m_hedr.num_records, 4)) return false;
            if (!read_exact(f, &m_hedr.next_object_id, 4)) return false;
            if (ssize > 12)
                f.seekg(static_cast<std::streamoff>(ssize - 12), std::ios::cur);
        } else if (type == "CNAM") {
            std::vector<char> buf(ssize + 1, 0);
            if (ssize && !read_exact(f, buf.data(), ssize)) return false;
            m_hedr.author = buf.data();
        } else if (type == "SNAM") {
            std::vector<char> buf(ssize + 1, 0);
            if (ssize && !read_exact(f, buf.data(), ssize)) return false;
            m_hedr.description = buf.data();
        } else if (type == "MAST") {
            MasterInfo m;
            std::vector<char> buf(ssize + 1, 0);
            if (ssize && !read_exact(f, buf.data(), ssize)) return false;
            m.name = buf.data();
            m_hedr.masters.push_back(std::move(m));
        } else if (type == "DATA") {
            if (!m_hedr.masters.empty() && ssize >= 8) {
                uint64_t sz = 0;
                if (!read_exact(f, &sz, 8)) return false;
                m_hedr.masters.back().size = sz;
                if (ssize > 8)
                    f.seekg(static_cast<std::streamoff>(ssize - 8), std::ios::cur);
            } else if (ssize) {
                f.seekg(static_cast<std::streamoff>(ssize), std::ios::cur);
            }
        } else {
            if (ssize) f.seekg(static_cast<std::streamoff>(ssize), std::ios::cur);
        }
        remaining -= ssize;
    }
    if (remaining)
        f.seekg(static_cast<std::streamoff>(remaining), std::ios::cur);
    return true;
}

bool ESMReader::parse_tes4_record_body(std::ifstream& f, ESMRecord& rec, uint32_t data_size) {
    // Oblivion: subrecord = type[4] + size[uint16] + payload.
    // Flag 0x00040000 = zlib-compressed payload (uint32 uncompressed size + deflate).
    constexpr uint32_t kCompressed = 0x00040000u;
    uint32_t vc = 0;
    if (!read_exact(f, &rec.flags, 4) || !read_exact(f, &rec.form_id, 4) ||
        !read_exact(f, &vc, 4)) {
        m_error = "TES4 record flags/formId/vc for " + rec.type;
        return false;
    }
    rec.auxiliary = vc;

    std::vector<uint8_t> payload(data_size);
    if (data_size && !read_exact(f, payload.data(), data_size)) {
        m_error = "TES4 record payload " + rec.type;
        return false;
    }

    const uint8_t* buf = payload.data();
    size_t len = payload.size();

    if ((rec.flags & kCompressed) && len >= 4) {
        uint32_t uncomp_size = 0;
        std::memcpy(&uncomp_size, buf, 4);
        if (uncomp_size == 0 || uncomp_size > 64u * 1024u * 1024u) {
            m_error = "TES4 bad uncompressed size in " + rec.type;
            return false;
        }
        std::vector<uint8_t> decoded(uncomp_size);
        uLongf dest_len = uncomp_size;
        int z = kagrenac::inflate_buffer(decoded.data(), &dest_len, buf + 4, static_cast<uLong>(len - 4));
        if (z != Z_OK) {
            m_error = "TES4 zlib decompress failed in " + rec.type + " code=" + std::to_string(z);
            return false;
        }
        payload.swap(decoded);
        buf = payload.data();
        len = static_cast<size_t>(dest_len);
    }

    size_t off = 0;
    while (off + 6 <= len) {
        char stype[5] = {};
        std::memcpy(stype, buf + off, 4);
        uint16_t ssize16 = 0;
        std::memcpy(&ssize16, buf + off + 4, 2);
        off += 6;
        uint32_t ssize = ssize16;
        if (off + ssize > len) {
            // Tolerate truncated/garbage tails (seen on some WRLD OFST blobs in SI-merged
            // Oblivion.esm). Keep subrecords parsed so far; do not fail the whole plugin.
            break;
        }
        SubRecord sr;
        sr.type = stype;
        sr.data.assign(buf + off, buf + off + ssize);
        off += ssize;
        rec.subrecords.push_back(std::move(sr));
    }
    return true;
}

namespace {
// GRUP label is either a fourCC type name (CELL, WRLD, …) or a FormID (cell children).
bool grup_label_is_fourcc(uint32_t label) {
    const auto* b = reinterpret_cast<const unsigned char*>(&label);
    for (int i = 0; i < 4; ++i) {
        if (b[i] < 32 || b[i] > 126) return false;
    }
    return true;
}
} // namespace

bool ESMReader::walk_tes4(std::ifstream& f, const std::set<std::string>* filter, int depth,
                          std::streamoff end_pos, uint32_t parent_form_id) {
    if (depth > 64) {
        m_error = "TES4 GRUP nesting too deep";
        return false;
    }
    const bool load_all = (filter == nullptr);
    const bool count_only = (filter != nullptr && filter->empty());
    uint32_t last_cell_id = parent_form_id;

    while (f && f.peek() != EOF) {
        const auto pos = f.tellg();
        if (end_pos >= 0 && static_cast<std::streamoff>(pos) >= end_pos)
            break;

        char type[5] = {};
        uint32_t rsize = 0;
        if (!read_exact(f, type, 4)) break;
        if (!read_exact(f, &rsize, 4)) {
            m_error = "TES4 truncated size";
            return false;
        }
        const std::string t(type);

        if (t == "GRUP") {
            // After type+size: label(4)+stamp(4)+unknown(4) → 20-byte header total
            uint32_t label = 0, stamp = 0, unknown = 0;
            if (!read_exact(f, &label, 4) || !read_exact(f, &stamp, 4) ||
                !read_exact(f, &unknown, 4)) {
                m_error = "TES4 GRUP header";
                return false;
            }
            m_type_counts["GRUP"] += 1;
            if (rsize < 20) {
                m_error = "TES4 GRUP size too small";
                return false;
            }
            const auto group_end =
                static_cast<std::streamoff>(pos) + static_cast<std::streamoff>(rsize);
            // Cell children GRUP: label is the CELL FormID (not a fourCC type name).
            uint32_t child_parent = parent_form_id;
            if (!grup_label_is_fourcc(label) && label != 0)
                child_parent = label;
            else if (last_cell_id != 0 && !grup_label_is_fourcc(label))
                child_parent = last_cell_id;
            if (rsize > 20) {
                if (!walk_tes4(f, filter, depth + 1, group_end, child_parent)) return false;
            }
            f.seekg(group_end, std::ios::beg);
            continue;
        }

        m_type_counts[t] += 1;
        const bool want = load_all || (!count_only && filter && filter->count(t) > 0);
        if (want && !count_only) {
            ESMRecord rec;
            rec.type = t;
            if (!parse_tes4_record_body(f, rec, rsize)) return false;
            // Inherit cell context for placed refs / actors.
            if (t == "CELL") {
                last_cell_id = rec.form_id;
                rec.parent_form_id = parent_form_id; // worldspace when exterior
            } else if (t == "REFR" || t == "ACHR" || t == "ACRE" || t == "PGRD" || t == "LAND") {
                rec.parent_form_id = (parent_form_id != 0) ? parent_form_id : last_cell_id;
            } else {
                rec.parent_form_id = parent_form_id;
            }
            m_records.push_back(std::move(rec));
        } else {
            // Still track CELL formids when skipping body so children can attach.
            if (t == "CELL") {
                // Need form_id: read flags+formid+vc without full parse
                uint32_t flags = 0, fid = 0, vc = 0;
                if (!read_exact(f, &flags, 4) || !read_exact(f, &fid, 4) || !read_exact(f, &vc, 4)) {
                    m_error = "TES4 skip CELL header";
                    return false;
                }
                last_cell_id = fid;
                f.seekg(static_cast<std::streamoff>(rsize), std::ios::cur);
            } else {
                f.seekg(static_cast<std::streamoff>(12 + rsize), std::ios::cur);
            }
        }
    }
    return true;
}

// ─── Public load ────────────────────────────────────────────────────────────

bool ESMReader::load_header_only(const std::string& file_path) {
    m_error.clear();
    m_loaded = false;
    m_hedr = HEDRData{};
    m_records.clear();
    m_type_counts.clear();
    m_file_path = file_path;
    m_plugin_name = fs::path(file_path).stem().string();
    m_format = EsmFormat::Unknown;
    m_game_id = GameId::Unknown;
    m_is_master = false;

    std::ifstream f(file_path, std::ios::binary);
    if (!f) {
        m_error = "Cannot open: " + file_path;
        return false;
    }

    char magic[5] = {};
    uint32_t size = 0;
    if (!read_exact(f, magic, 4) || !read_exact(f, &size, 4)) {
        m_error = "File too short";
        return false;
    }

    const std::string mag(magic);
    m_game_id = detect_game_id(file_path);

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

    m_loaded = true;
    return true;
}

bool ESMReader::load_filtered(const std::string& file_path, const std::set<std::string>* filter) {
    if (!load_header_only(file_path)) return false;

    std::ifstream f(file_path, std::ios::binary);
    if (!f) {
        m_error = "Cannot reopen: " + file_path;
        m_loaded = false;
        return false;
    }

    char magic[5] = {};
    uint32_t size = 0;
    if (!read_exact(f, magic, 4) || !read_exact(f, &size, 4)) {
        m_error = "Failed re-reading header";
        m_loaded = false;
        return false;
    }

    m_records.clear();
    m_type_counts.clear();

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
            } else {
                // unknown+flags (8) + subrecords (rsize)
                f.seekg(static_cast<std::streamoff>(8 + rsize), std::ios::cur);
            }
        }
    } else if (m_format == EsmFormat::TES4) {
        // After type+dataSize: flags+formId+vc (12) + dataSize bytes
        f.seekg(static_cast<std::streamoff>(12 + size), std::ios::cur);
        if (!walk_tes4(f, filter, 0)) {
            m_loaded = false;
            return false;
        }
    }

    m_loaded = true;
    return true;
}

bool ESMReader::load(const std::string& file_path) {
    return load_filtered(file_path, nullptr);
}

bool ESMReader::load_types(const std::string& file_path, const std::set<std::string>& types) {
    return load_filtered(file_path, &types);
}

std::vector<const ESMRecord*> ESMReader::records_of_type(const std::string& type) const {
    std::vector<const ESMRecord*> out;
    for (const auto& r : m_records)
        if (r.type == type) out.push_back(&r);
    return out;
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
