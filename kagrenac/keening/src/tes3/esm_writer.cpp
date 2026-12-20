/**
 * @file keening/src/tes3/esm_writer.cpp
 * @brief esm writer.
 */

#include "keening/core/esm_writer.hpp"
#include <cstring>
#include <fstream>
#include <limits>

namespace keening {
namespace {
void u32(std::ofstream& f, uint32_t v) { f.write(reinterpret_cast<const char*>(&v), 4); }
void tag(std::ofstream& f, const std::string& s) {
    char t[4] = {};
    std::memcpy(t, s.data(), s.size() < 4 ? s.size() : 4);
    f.write(t, 4);
}
bool write_subrecords(std::ofstream& f, const std::vector<SubRecord>& subs, std::string& error) {
    uint64_t total = 0;
    for (const auto& s : subs) {
        if (s.type.size() != 4 || s.data.size() > std::numeric_limits<uint32_t>::max()) {
            error = "invalid TES3 subrecord";
            return false;
        }
        total += 8ull + s.data.size();
    }
    if (total > std::numeric_limits<uint32_t>::max()) { error = "TES3 record too large"; return false; }
    for (const auto& s : subs) {
        tag(f, s.type); u32(f, static_cast<uint32_t>(s.data.size()));
        if (!s.data.empty()) f.write(reinterpret_cast<const char*>(s.data.data()), static_cast<std::streamsize>(s.data.size()));
    }
    return static_cast<bool>(f);
}
bool write_tes3_record(std::ofstream& f, const ESMRecord& r, std::string& error) {
    if (r.type.size() != 4) { error = "invalid TES3 record type: " + r.type; return false; }
    uint64_t payload = 0;
    for (const auto& s : r.subrecords) payload += 8ull + s.data.size();
    if (payload > std::numeric_limits<uint32_t>::max()) { error = "TES3 record too large: " + r.type; return false; }
    tag(f, r.type); u32(f, static_cast<uint32_t>(payload)); u32(f, r.auxiliary); u32(f, r.flags);
    return write_subrecords(f, r.subrecords, error);
}
} // namespace

bool ESMWriter::write_tes3(const std::string& path, const ESMRecord& header,
                           const std::vector<ESMRecord>& records, std::string& error,
                           bool update_record_count) {
    if (header.type != "TES3") { error = "TES3 writer requires TES3 header"; return false; }
    ESMRecord h = header;
    if (update_record_count) {
        for (auto& s : h.subrecords) {
            if (s.type == "HEDR" && s.data.size() >= 300) {
                uint32_t count = static_cast<uint32_t>(records.size());
                std::memcpy(s.data.data() + 296, &count, 4);
                break;
            }
        }
    }
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    if (!f) { error = "cannot open output: " + path; return false; }
    if (!write_tes3_record(f, h, error)) return false;
    for (const auto& r : records) if (!write_tes3_record(f, r, error)) return false;
    if (!f) { error = "write failed: " + path; return false; }
    return true;
}

bool ESMWriter::write(const std::string& path, EsmFormat format, const ESMRecord& header,
                      const std::vector<ESMRecord>& records, std::string& error,
                      bool update_record_count) {
    if (format == EsmFormat::TES3) return write_tes3(path, header, records, error, update_record_count);
    error = "TES4/modern plugin writing requires preserved GRUP topology; use the TES4 writer once group topology is available";
    return false;
}
} // namespace keening
