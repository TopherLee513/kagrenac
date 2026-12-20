/**
 * @file keening/include/keening/core/game_reader.hpp
 * @brief Game-aware facade for opening and reading supported plugin formats.
 */

// keening/include/keening/core/game_reader.hpp
#pragma once

#include "keening/core/esm_reader.hpp"
#include "keening/core/game_context.hpp"
#include <memory>
#include <set>

namespace keening {

class GameAwareReader {
public:
    GameAwareReader();
    ~GameAwareReader();

    // ─── Load ──────────────────────────────────────────────────
    bool load(const std::string& path);
    /** Load with an explicit game identity for ambiguous TES4-family files. */
    bool load(const std::string& path, GameId game_hint);
    bool load_header_only(const std::string& path);
    bool load_header_only(const std::string& path, GameId game_hint);
    bool load_types(const std::string& path, const std::set<std::string>& types);
    bool load_types(const std::string& path, const std::set<std::string>& types,
                    GameId game_hint);
    
    // ─── Query ─────────────────────────────────────────────────
    GameId game_id() const { return m_context ? m_context->game_id() : GameId::Unknown; }
    EsmFormat format() const { return m_context ? m_context->format() : EsmFormat::Unknown; }
    const GameContext* context() const { return m_context.get(); }
    
    // ─── Record Access ────────────────────────────────────────
    const std::vector<ESMRecord>& get_records() const { return m_reader.get_records(); }
    std::vector<const ESMRecord*> records_of_type(const std::string& type) const;
    
    // ─── Stats ─────────────────────────────────────────────────
    size_t count_of(const std::string& type) const { return m_reader.count_of(type); }
    const std::unordered_map<std::string, size_t>& get_type_counts() const {
        return m_reader.get_type_counts(); 
    }
    
    // ─── Error ─────────────────────────────────────────────────
    const std::string& last_error() const { return m_error; }
    bool is_loaded() const { return m_loaded; }
    
    // ─── Delegated Methods ────────────────────────────────────
    const HEDRData& get_hedr() const { return m_reader.get_hedr(); }
    const std::string& get_plugin_name() const { return m_reader.get_plugin_name(); }
    bool is_master() const { return m_reader.is_master(); }
    const std::string& get_file_path() const { return m_reader.get_file_path(); }
    const ESMReader& esm_reader() const { return m_reader; }
    ESMReader& esm_reader() { return m_reader; }

private:
    std::unique_ptr<GameContext> m_context;
    ESMReader m_reader;
    std::string m_error;
    bool m_loaded = false;
    
    bool detect_game(const std::string& path, GameId game_hint = GameId::Unknown);
};

} // namespace keening
