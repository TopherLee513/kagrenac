/**
 * @file keening/include/keening/core/plugin.hpp
 * @brief plugin.
 */

// keening/include/keening/core/plugin.hpp
// Primary in-memory representation of a loaded plugin. Owns raw records only.
#pragma once

#include "keening/core/esm_reader.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>


namespace keening {

/** Non-owning view of a decoded (raw) plugin record. */
struct RecordView {
    const ESMRecord* record = nullptr;
    std::size_t index = 0;

    explicit operator bool() const noexcept { return record != nullptr; }
    const std::string& type() const noexcept { return record->type; }
    uint32_t flags() const noexcept { return record->flags; }
    uint32_t form_id() const noexcept { return record->form_id; }
    const std::vector<SubRecord>& subrecords() const noexcept { return record->subrecords; }

    /** Reconstruct the record payload from the lossless decoded primitives. */
    std::vector<std::uint8_t> raw_bytes() const;
};

/**
 * Keening's primary in-memory representation of an ESM/ESP.
 * Owns the decoded primitive records; never depends on an engine or game semantics.
 */
class PluginDocument {
public:
    PluginDocument();
    ~PluginDocument();
    PluginDocument(PluginDocument&&) noexcept;
    PluginDocument& operator=(PluginDocument&&) noexcept;
    PluginDocument(const PluginDocument&) = delete;
    PluginDocument& operator=(const PluginDocument&) = delete;

    bool load(const std::string& path);

    /** Write the loaded document in its native plugin format when supported. */
    bool save(const std::string& path, bool update_record_count = true) const;

    bool loaded() const noexcept;
    const std::string& error() const noexcept;
    const std::string& path() const noexcept;
    const std::string& name() const noexcept;
    GameId game() const noexcept;
    EsmFormat format() const noexcept;
    const HEDRData& header() const noexcept;

    std::size_t record_count() const noexcept;
    RecordView record(std::size_t index) const noexcept;
    const std::vector<ESMRecord>& records() const noexcept;
    std::vector<RecordView> records_of_type(const std::string& type) const;

    /** Stream records without forcing consumers to know ESMReader internals. */
    bool for_each(const std::function<bool(RecordView)>& callback) const;

    ESMReader& reader() noexcept;
    const ESMReader& reader() const noexcept;

private:
    std::unique_ptr<ESMReader> m_reader;
    std::string m_virtual_path;
    mutable std::string m_error;
};

} // namespace keening
