/**
 * @file keening/src/core/manipulator.cpp
 * @brief manipulator.
 */

// keening/src/core/manipulator.cpp
#include "keening/core/manipulator.hpp"
#include <algorithm>
#include "keening/core/records_api.hpp"
#include "keening/core/esm_reader.hpp"
#include "keening/core/esm_writer.hpp"

#include <string>

namespace keening {

struct ESMManipulator::Impl {
    ESMReader reader;
    bool loaded = false;
    ESMRecord header;
    std::vector<ESMRecord> records;
};

ESMManipulator::ESMManipulator() : m_impl(std::make_unique<Impl>()) {}

ESMManipulator::~ESMManipulator() = default;

bool ESMManipulator::load(const std::string& path) {
    m_impl->loaded = m_impl->reader.load(path);
    if (m_impl->loaded) {
        m_impl->header = m_impl->reader.get_header_record();
        m_impl->records = m_impl->reader.get_records();
    }
    return m_impl->loaded;
}

bool ESMManipulator::save(const std::string& path) {
    if (!m_impl->loaded) return false;
    std::string error;
    return ESMWriter::write(path, m_impl->reader.format(), m_impl->header, m_impl->records, error, true);
}

bool ESMManipulator::save_as(const std::string& path) {
    return save(path);
}

void ESMManipulator::add_record(const ESMRecord& record) {
    if (!m_impl->loaded) return;
    m_impl->records.push_back(record);
}

void ESMManipulator::delete_record(const std::string& type, uint32_t form_id) {
    delete_records(type, [form_id](const ESMRecord& r) { return r.form_id == form_id; });
}

void ESMManipulator::delete_records(const std::string& type,
                                   std::function<bool(const ESMRecord&)> filter) {
    if (!m_impl->loaded || !filter) return;
    m_impl->records.erase(std::remove_if(m_impl->records.begin(), m_impl->records.end(),
        [&](const ESMRecord& r) { return r.type == type && filter(r); }), m_impl->records.end());
}

void ESMManipulator::modify_record(uint32_t form_id,
                                   std::function<void(ESMRecord&)> modifier) {
    if (!m_impl->loaded || !modifier) return;
    for (auto& r : m_impl->records) if (r.form_id == form_id) modifier(r);
}

std::vector<ESMRecord> ESMManipulator::filter(
    std::function<bool(const ESMRecord&)> predicate) const {
    std::vector<ESMRecord> out;
    if (!m_impl->loaded || !predicate) return out;
    for (const auto& rec : m_impl->records) {
        if (predicate(rec)) out.push_back(rec);
    }
    return out;
}

std::vector<const ESMRecord*> ESMManipulator::find(
    const std::string& pattern, SearchScope scope) const {
    std::vector<const ESMRecord*> out;
    if (!m_impl->loaded || pattern.empty()) return out;

    const auto matches_record = [&](const ESMRecord& record) {
        const bool search_types = scope == SearchScope::All || scope == SearchScope::Types;
        const bool search_subrecords = scope == SearchScope::All || scope == SearchScope::Subrecords;
        const bool search_strings = scope == SearchScope::All || scope == SearchScope::Strings;
        const bool search_form_ids = scope == SearchScope::All || scope == SearchScope::FormIDs;

        if (search_types && record.type.find(pattern) != std::string::npos) return true;
        if (search_form_ids && std::to_string(record.form_id).find(pattern) != std::string::npos) return true;
        for (const auto& subrecord : record.subrecords) {
            if (search_subrecords && subrecord.type.find(pattern) != std::string::npos) return true;
            if (search_strings && subrecord.as_string().find(pattern) != std::string::npos) return true;
        }
        return false;
    };

    for (const auto& record : m_impl->records) {
        if (matches_record(record)) out.push_back(&record);
    }
    return out;
}

RecordCounts ESMManipulator::get_counts() const {
    RecordCounts counts;
    if (!m_impl->loaded) return counts;
    for (const auto& rec : m_impl->records) {
        counts.by_type[rec.type]++;
    }
    return counts;
}

} // namespace keening
