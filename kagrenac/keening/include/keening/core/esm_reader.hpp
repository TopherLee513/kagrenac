// keening/include/keening/core/esm_reader.hpp
// Format-agnostic ESM/ESP container reader.
// Produces raw ESMRecord / SubRecord views. Semantic decoding lives in game modules.
#pragma once

/** @file
 * @brief Format-independent reader for TES3 and TES4-family plugin files.
 */

#include "keening/core/format.hpp"
#include "keening/core/types.hpp"

#include <cstdint>
#include <fstream>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

namespace keening {

/**
 * Independent ESM/ESP reader.
 * One ESMReader handles container versions via probe → branch:
 *   TES3 — full record path
 *   TES4 — header + GRUP-aware walk + type counts
 * Higher layers (RecordParser, WorldData) own meaning.
 */
class ESMReader {
public:
    struct ReferenceParent {
        uint32_t parent_form_id = 0;
        uint32_t record_flags = 0;
    };

    ESMReader() = default;

    /** Header only — TES3 HEDR/MAST or TES4 HEDR/CNAM/SNAM/MAST/DATA. */
    bool load_header_only(const std::string& file_path);
    /** Load a plugin with an explicit game identity (needed for TES4-family files). */
    bool load_header_only(const std::string& file_path, GameId game_hint);

    /** All records (TES3) or GRUP-aware scan (TES4 type counts + optional bodies). */
    bool load(const std::string& file_path);
    /** Load with an explicit game identity when the container magic is ambiguous. */
    bool load(const std::string& file_path, GameId game_hint);
    bool load_types(const std::string& file_path, const std::set<std::string>& types);
    bool load_types(const std::string& file_path, const std::set<std::string>& types,
                    GameId game_hint);
    /** Load shared record types and placed references for one TES4-family CELL EDID. */
    bool load_types_for_cell(const std::string& file_path, const std::set<std::string>& types,
                             const std::string& cell_editor_id, GameId game_hint);
    /** Load shared types and placed references for a batch of TES4-family CELL EDIDs in one GRUP scan. */
    bool load_types_for_cells(const std::string& file_path, const std::set<std::string>& types,
                              const std::set<std::string>& cell_editor_ids, GameId game_hint);
    /** Load all CELL records, shared types, and selected placed references in one GRUP scan.
     * References that precede their CELL record are reread directly by saved offset.
     */
    bool load_types_for_cell_with_all_cells(const std::string& file_path,
                                            const std::set<std::string>& types,
                                            const std::string& cell_editor_id,
                                            GameId game_hint);
    /** Load shared types and placed references for known TES4-family CELL FormIDs in one scan. */
    bool load_types_for_cell_ids(const std::string& file_path, const std::set<std::string>& types,
                                 const std::set<uint32_t>& cell_form_ids, GameId game_hint);
    bool load_type(const std::string& file_path, const std::string& type) {
        return load_types(file_path, std::set<std::string>{type});
    }

    bool is_loaded() const { return m_loaded; }
    bool is_master() const { return m_is_master; }
    EsmFormat format() const { return m_format; }
    GameId game_id() const { return m_game_id; }
    const std::string& get_file_path() const { return m_file_path; }
    const std::string& get_plugin_name() const { return m_plugin_name; }
    const HEDRData& get_hedr() const { return m_hedr; }
    /** Complete TES3 or TES4 header record, including unknown subrecords. */
    const ESMRecord& get_header_record() const { return m_header_record; }
    const std::vector<ESMRecord>& get_records() const { return m_records; }
    /** Lightweight TES4 index collected from record headers, including filtered-out REFR/ACHR/ACRE bodies. */
    const std::unordered_map<uint32_t, ReferenceParent>& reference_parent_index() const {
        return m_reference_parent_index;
    }
    const std::string& last_error() const { return m_error; }

    std::vector<const ESMRecord*> records_of_type(const std::string& type) const;
    const std::unordered_map<std::string, size_t>& get_type_counts() const { return m_type_counts; }
    size_t count_of(const std::string& type) const;

    void print_info() const;
    void print_type_summary() const;
    bool save_header_json(const std::string& output_path) const;

private:
    struct DeferredPlacedReference {
        std::streamoff record_offset = 0;
        uint32_t data_size = 0;
        uint32_t parent_form_id = 0;
        std::size_t parsed_record_index = 0;
        std::string type;
        std::vector<Tes4GroupHeader> group_path;
    };

    std::string m_file_path;
    std::string m_plugin_name;
    HEDRData m_hedr;
    ESMRecord m_header_record;
    std::vector<ESMRecord> m_records;
    mutable std::unordered_map<std::string, std::vector<const ESMRecord*>> m_records_by_type;
    mutable bool m_records_by_type_dirty = true;
    std::unordered_map<std::string, size_t> m_type_counts;
    std::unordered_map<uint32_t, ReferenceParent> m_reference_parent_index;
    bool m_loaded = false;
    bool m_is_master = false;
    EsmFormat m_format = EsmFormat::Unknown;
    GameId m_game_id = GameId::Unknown;
    std::string m_error;
    std::set<std::string> m_cell_editor_id_filters;
    std::set<std::string> m_cell_filter_matched_editor_ids;
    std::set<uint32_t> m_cell_filter_form_ids;
    std::vector<DeferredPlacedReference> m_deferred_cell_references;
    bool m_collecting_cell_filter_ids = false;
    bool m_collect_all_cell_metadata = false;

    bool read_exact(std::ifstream& f, void* buf, size_t n);

    // Container-level parsing (still format-specific, but produces only raw records)
    bool parse_tes3_header_record(std::ifstream& f, uint32_t size);
    bool parse_tes3_record_body(std::ifstream& f, ESMRecord& rec, uint32_t size);

    bool parse_tes4_header_record(std::ifstream& f, uint32_t data_size);
    bool parse_tes4_record_body(std::ifstream& f, ESMRecord& rec, uint32_t data_size);

    void invalidate_record_index() { m_records_by_type_dirty = true; }
    bool load_filtered(const std::string& file_path, const std::set<std::string>* filter,
                       GameId game_hint = GameId::Unknown);
    bool load_types_for_cells_impl(const std::string& file_path,
                                   const std::set<std::string>& types,
                                   const std::set<std::string>& cell_editor_ids,
                                   GameId game_hint, bool include_all_cells);
    bool walk_tes4(std::ifstream& f, const std::set<std::string>* filter, int depth,
                  std::streamoff end_pos = -1, uint32_t parent_form_id = 0,
                  std::vector<Tes4GroupHeader> group_path = {},
                  std::streamoff file_end = -1);
};

} // namespace keening
