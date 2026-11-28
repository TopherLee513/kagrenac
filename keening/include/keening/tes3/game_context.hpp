/** @file keening/include/keening/tes3/game_context.hpp
 *  @brief Morrowind/TES3 game context.
 */
#pragma once
#include "keening/core/game_context.hpp"

namespace keening::tes3 {

/** TES3-specific field/type and BSA policy. */
class GameContext final : public keening::GameContext {
public:
    GameId game_id() const override { return GameId::Tes3; }
    EsmFormat format() const override { return EsmFormat::TES3; }
    std::string magic() const override { return "TES3"; }
    uint32_t expected_version() const override { return 1; }
    std::string editor_id_field() const override { return "NAME"; }
    std::string model_field() const override { return "MODL"; }
    std::string texture_field() const override { return "ITEX"; }
    std::string script_field() const override { return "SCRI"; }
    std::string name_field() const override { return "FNAM"; }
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
    uint32_t bsa_version() const override { return 100; }
    std::string bsa_magic() const override { return "\0\0\0\0"; }
};

} // namespace keening::tes3
