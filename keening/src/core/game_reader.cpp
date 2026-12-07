/**
 * @file keening/src/core/game_reader.cpp
 * @brief game reader.
 */

// keening/src/core/game_reader.cpp
#include "keening/core/game_reader.hpp"
#include "keening/core/game_context.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

namespace keening {

GameAwareReader::GameAwareReader() = default;
GameAwareReader::~GameAwareReader() = default;

bool GameAwareReader::detect_game(const std::string& path, GameId game_hint) {
    std::ifstream f(path, std::ios::binary);
    if (!f) {
        m_error = "Cannot open: " + path;
        return false;
    }
    
    char magic[5] = {};
    f.read(magic, 4);
    if (!f) {
        m_error = "File too short";
        return false;
    }
    
    std::string mag(magic, 4);
    if (game_hint != GameId::Unknown) {
        m_context = GameContext::create(game_hint);
    } else if (mag == "TES4") {
        // TES4 is shared by Oblivion, Fallout 3, and New Vegas. Prefer the
        // legacy path hint when available; callers can pass an explicit hint
        // for renamed plugins or ambiguous directories.
        m_context = GameContext::create(detect_game_id(path));
    } else {
        m_context = GameContext::create_from_magic(mag);
    }
    
    if (!m_context) {
        // Try fallback: detect game from extension/path
        auto ext = fs::path(path).extension().string();
        std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
        
        if (ext == ".esm" || ext == ".esp") {
            // Try to detect from filename
            std::string name = fs::path(path).stem().string();
            std::transform(name.begin(), name.end(), name.begin(), ::tolower);
            
            if (name.find("morrowind") != std::string::npos) {
                m_context = GameContext::create(GameId::Tes3);
            } else if (name.find("oblivion") != std::string::npos) {
                m_context = GameContext::create(GameId::Tes4);
            } else if (name.find("fallout3") != std::string::npos) {
                m_context = GameContext::create(GameId::Fo3);
            } else if (name.find("falloutnv") != std::string::npos) {
                m_context = GameContext::create(GameId::Fnv);
            } else if (name.find("skyrim") != std::string::npos) {
                m_context = GameContext::create(GameId::Tes5);
            }
        }
    }
    
    if (!m_context) {
        m_error = "Unknown game format";
        return false;
    }
    
    return true;
}

bool GameAwareReader::load(const std::string& path) {
    return load(path, GameId::Unknown);
}

bool GameAwareReader::load(const std::string& path, GameId game_hint) {
    m_error.clear();
    m_loaded = false;
    
    if (!detect_game(path, game_hint)) {
        return false;
    }
    
    if (!m_reader.load(path, game_hint)) {
        m_error = m_reader.last_error();
        return false;
    }
    
    m_loaded = true;
    return true;
}

bool GameAwareReader::load_header_only(const std::string& path) {
    return load_header_only(path, GameId::Unknown);
}

bool GameAwareReader::load_header_only(const std::string& path, GameId game_hint) {
    m_error.clear();
    m_loaded = false;
    
    if (!detect_game(path, game_hint)) {
        return false;
    }
    
    if (!m_reader.load_header_only(path, game_hint)) {
        m_error = m_reader.last_error();
        return false;
    }
    
    m_loaded = true;
    return true;
}

bool GameAwareReader::load_types(const std::string& path, const std::set<std::string>& types) {
    return load_types(path, types, GameId::Unknown);
}

bool GameAwareReader::load_types(const std::string& path, const std::set<std::string>& types,
                                 GameId game_hint) {
    m_error.clear();
    m_loaded = false;
    
    if (!detect_game(path, game_hint)) {
        return false;
    }
    
    if (!m_reader.load_types(path, types, game_hint)) {
        m_error = m_reader.last_error();
        return false;
    }
    
    m_loaded = true;
    return true;
}

std::vector<const ESMRecord*> GameAwareReader::records_of_type(const std::string& type) const {
    return m_reader.records_of_type(type);
}

} // namespace keening
