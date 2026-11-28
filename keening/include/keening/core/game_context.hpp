/** @file keening/include/keening/core/game_context.hpp
 *  @brief Format-agnostic game context interface.
 */
#pragma once

#include "keening/core/format.hpp"
#include <memory>
#include <string>

namespace keening {

/**
 * Format-agnostic policy interface used by core code.
 * Game-specific implementations live under their game module directories.
 */
class GameContext {
public:
    virtual ~GameContext() = default;
    virtual GameId game_id() const = 0;
    virtual EsmFormat format() const = 0;
    virtual std::string magic() const = 0;
    virtual uint32_t expected_version() const = 0;
    virtual std::string editor_id_field() const = 0;
    virtual std::string model_field() const = 0;
    virtual std::string texture_field() const = 0;
    virtual std::string script_field() const = 0;
    virtual std::string name_field() const = 0;
    virtual std::string static_type() const = 0;
    virtual std::string npc_type() const = 0;
    virtual std::string cell_type() const = 0;
    virtual std::string land_type() const = 0;
    virtual std::string gmst_type() const = 0;
    virtual std::string weapon_type() const = 0;
    virtual std::string armor_type() const = 0;
    virtual std::string book_type() const = 0;
    virtual std::string ingredient_type() const = 0;
    virtual std::string spell_type() const = 0;
    virtual std::string enchantment_type() const = 0;
    virtual std::string creature_type() const = 0;
    virtual std::string faction_type() const = 0;
    virtual std::string race_type() const = 0;
    virtual std::string class_type() const = 0;
    virtual std::string dialogue_type() const = 0;
    virtual std::string info_type() const = 0;
    virtual std::string script_type() const = 0;
    virtual std::string sound_type() const = 0;
    virtual uint32_t bsa_version() const = 0;
    virtual std::string bsa_magic() const = 0;

    static std::unique_ptr<GameContext> create(GameId game);
    static std::unique_ptr<GameContext> create_from_magic(const std::string& magic);
};

} // namespace keening
