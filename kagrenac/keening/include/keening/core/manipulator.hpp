/**
 * @file keening/include/keening/core/manipulator.hpp
 * @brief Operations for validating and modifying plugin record streams.
 */

// keening/include/keening/core/manipulator.hpp
#pragma once

#include "keening/core/esm_reader.hpp"
#include "keening/core/records_api.hpp"

#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace keening {

/** Fields searched by ESMManipulator::find. FormIDs are matched as decimal text. */
enum class SearchScope {
    All,
    Types,
    Subrecords,
    Strings,
    FormIDs
};

/**
 * Record manipulator for basic record mutation and native TES3 binary rewrite.
 * TES4 GRUP-preserving mutation is not supported.
 */
class ESMManipulator {
public:
    ESMManipulator();
    ~ESMManipulator();

    // ─── Load/Write ─────────────────────────────────────────────
    bool load(const std::string& path);
    bool save(const std::string& path);
    bool save_as(const std::string& path);

    // ─── Record Operations ──────────────────────────────────────
    void add_record(const ESMRecord& record);
    void delete_record(const std::string& type, uint32_t form_id);
    void delete_records(const std::string& type,
                        std::function<bool(const ESMRecord&)> filter);
    void modify_record(uint32_t form_id,
                       std::function<void(ESMRecord&)> modifier);

    // ─── Filter/Extract ─────────────────────────────────────────
    std::vector<ESMRecord> filter(
        std::function<bool(const ESMRecord&)> predicate) const;

    // ─── Search ─────────────────────────────────────────────────
    std::vector<const ESMRecord*> find(
        const std::string& pattern,
        SearchScope scope = SearchScope::All) const;

    // ─── Stats ──────────────────────────────────────────────────
    RecordCounts get_counts() const;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace keening
