/**
 * @file keening/src/core/plugin.cpp
 * @brief plugin.
 */

#include "keening/core/plugin.hpp"
#include "keening/core/esm_writer.hpp"
#include <filesystem>

namespace keening {

std::vector<std::uint8_t> RecordView::raw_bytes() const {
    std::vector<std::uint8_t> out;
    if (!record) return out;
    // Generic record serialization: type + data-size + flags/form-id + subrecords.
    // This is intentionally format-neutral and is suitable for inspection/streaming.
    auto put32 = [&](std::uint32_t v) {
        out.push_back(static_cast<std::uint8_t>(v));
        out.push_back(static_cast<std::uint8_t>(v >> 8));
        out.push_back(static_cast<std::uint8_t>(v >> 16));
        out.push_back(static_cast<std::uint8_t>(v >> 24));
    };
    out.insert(out.end(), record->type.begin(), record->type.end());
    std::uint32_t payload = 0;
    for (const auto& s : record->subrecords) payload += 8u + static_cast<std::uint32_t>(s.data.size());
    put32(payload); put32(record->flags); put32(record->form_id);
    for (const auto& s : record->subrecords) {
        std::string type = s.type;
        type.resize(4, '\0');
        out.insert(out.end(), type.begin(), type.end());
        put32(static_cast<std::uint32_t>(s.data.size()));
        out.insert(out.end(), s.data.begin(), s.data.end());
    }
    return out;
}

PluginDocument::PluginDocument() : m_reader(std::make_unique<ESMReader>()) {}
PluginDocument::~PluginDocument() = default;
PluginDocument::PluginDocument(PluginDocument&&) noexcept = default;
PluginDocument& PluginDocument::operator=(PluginDocument&&) noexcept = default;

bool PluginDocument::load(const std::string& path) {
    m_error.clear();
    m_virtual_path = path;
    if (!m_reader->load(path)) { m_error = m_reader->last_error(); return false; }
    return true;
}

bool PluginDocument::save(const std::string& path, bool update_record_count) const {
    if (!loaded()) { m_error = "document is not loaded"; return false; }
    std::string err;
    if (!ESMWriter::write(path, format(), m_reader->get_header_record(), m_reader->get_records(), err, update_record_count)) {
        m_error = err;
        return false;
    }
    m_error.clear();
    return true;
}

bool PluginDocument::loaded() const noexcept { return m_reader && m_reader->is_loaded(); }
const std::string& PluginDocument::error() const noexcept { return m_error; }
const std::string& PluginDocument::path() const noexcept { return m_virtual_path; }
const std::string& PluginDocument::name() const noexcept { return m_reader->get_plugin_name(); }
GameId PluginDocument::game() const noexcept { return m_reader->game_id(); }
EsmFormat PluginDocument::format() const noexcept { return m_reader->format(); }
const HEDRData& PluginDocument::header() const noexcept { return m_reader->get_hedr(); }
std::size_t PluginDocument::record_count() const noexcept { return m_reader->get_records().size(); }
RecordView PluginDocument::record(std::size_t index) const noexcept {
    const auto& r = m_reader->get_records();
    return index < r.size() ? RecordView{&r[index], index} : RecordView{};
}
const std::vector<ESMRecord>& PluginDocument::records() const noexcept { return m_reader->get_records(); }
std::vector<RecordView> PluginDocument::records_of_type(const std::string& type) const {
    std::vector<RecordView> out;
    const auto& r = m_reader->get_records();
    for (std::size_t i = 0; i < r.size(); ++i) if (r[i].type == type) out.push_back({&r[i], i});
    return out;
}

bool PluginDocument::for_each(const std::function<bool(RecordView)>& callback) const {
    if (!callback) return true;
    const auto& r = m_reader->get_records();
    for (std::size_t i = 0; i < r.size(); ++i) if (!callback({&r[i], i})) return false;
    return true;
}

ESMReader& PluginDocument::reader() noexcept { return *m_reader; }
const ESMReader& PluginDocument::reader() const noexcept { return *m_reader; }

} // namespace keening
