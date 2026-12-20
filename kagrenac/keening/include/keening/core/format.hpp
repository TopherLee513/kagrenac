/**
 * @file keening/include/keening/core/format.hpp
 * @brief Plugin format identifiers and format-name conversion helpers.
 */

// keening/include/keening/core/format.hpp
// Core format / game identity — no record semantics.
#pragma once

#include <cstdint>
#include <string>

namespace keening {

enum class EsmFormat : uint8_t {
    Unknown = 0,
    TES3,
    TES4,
    TES5,
};

/** Recognized save-container families; these are not plugin formats. */
enum class SaveGameFormat : uint8_t {
    Unknown = 0,
    Tes3Ess,
    OpenMwSave,
    Godowind,
};

SaveGameFormat save_game_format_from_path(const std::string& path);

enum class GameId : uint8_t {
    Unknown = 0,
    Tes3,
    Tes4,
    Fo3,
    Fnv,
    Tes5,
};

inline const char* esm_format_string(EsmFormat f) {
    switch (f) {
    case EsmFormat::TES3: return "TES3";
    case EsmFormat::TES4: return "TES4";
    case EsmFormat::TES5: return "TES5";
    default:              return "Unknown";
    }
}

inline const char* game_id_to_string(GameId id) {
    switch (id) {
    case GameId::Tes3: return "tes3";
    case GameId::Tes4: return "tes4";
    case GameId::Fo3:  return "fo3";
    case GameId::Fnv:  return "fnv";
    case GameId::Tes5: return "tes5";
    default:           return "unknown";
    }
}

GameId game_id_from_string(const std::string& s);
bool game_id_supported(GameId id);

} // namespace keening
