/** @file keening/include/keening/tes4/game_context.hpp
 *  @brief Oblivion/TES4-family game context.
 */
#pragma once
#include "keening/core/game_context.hpp"

namespace keening::tes4 {

/** TES4-family policy shared by Oblivion and its later Fallout variants. */
class GameContext final : public keening::GameContext {
public:
    explicit GameContext(GameId game = GameId::Tes4) : m_game(game) {}
    GameId game_id() const override { return m_game; }
    EsmFormat format() const override { return EsmFormat::TES4; }
    std::string magic() const override { return "TES4"; }
    uint32_t expected_version() const override { return 100; }
    std::string editor_id_field() const override { return "EDID"; }
    std::string model_field() const override { return "MODL"; }
    std::string texture_field() const override { return "ICON"; }
    std::string script_field() const override { return "SCPT"; }
    std::string name_field() const override { return "FULL"; }
    std::string static_type() const override { return "STAT"; }
    std::string npc_type() const override { return "NPC_"; }
    std::string cell_type() const override { return "CELL"; }
    std::string land_type() const override { return "LAND"; }
    std::string gmst_type() const override { return "GMST"; }
    std::string weapon_type() const override { return "WEAP"; }
    std::string armor_type() const override { return "ARMO"; }
    std::string book_type() const override { return "BOOK"; }
    std::string ingredient_type() const override { return "INGR"; }
    std::string spell_type() const override { return "SPEL"; }
    std::string enchantment_type() const override { return "ENCH"; }
    std::string creature_type() const override { return "CREA"; }
    std::string faction_type() const override { return "FACT"; }
    std::string race_type() const override { return "RACE"; }
    std::string class_type() const override { return "CLAS"; }
    std::string dialogue_type() const override { return "DIAL"; }
    std::string info_type() const override { return "INFO"; }
    std::string script_type() const override { return "SCPT"; }
    std::string sound_type() const override { return "SOUN"; }
    uint32_t bsa_version() const override {
        switch (m_game) {
        case GameId::Fo3:
        case GameId::Fnv: return 104;
        default: return 103;
        }
    }
    std::string bsa_magic() const override { return "BSA\0"; }
private:
    GameId m_game;
};

} // namespace keening::tes4
