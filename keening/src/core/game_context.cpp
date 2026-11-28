/**
 * @file keening/src/core/game_context.cpp
 * @brief game context.
 */

// keening/src/core/game_context.cpp
#include "keening/core/game_context.hpp"
#include "keening/tes3/game_context.hpp"
#include "keening/tes4/game_context.hpp"
#include <stdexcept>

namespace keening {

std::unique_ptr<GameContext> GameContext::create(GameId game) {
    switch (game) {
        case GameId::Tes3:
            return std::make_unique<tes3::GameContext>();
        case GameId::Tes4:
            return std::make_unique<tes4::GameContext>(GameId::Tes4);
        case GameId::Fo3:
            return std::make_unique<tes4::GameContext>(GameId::Fo3);
        case GameId::Fnv:
            return std::make_unique<tes4::GameContext>(GameId::Fnv);
        case GameId::Tes5:
            return nullptr;
        default:
            return nullptr;
    }
}

std::unique_ptr<GameContext> GameContext::create_from_magic(const std::string& magic) {
    if (magic == "TES3") {
        return std::make_unique<tes3::GameContext>();
    } else if (magic == "TES4") {
        return std::make_unique<tes4::GameContext>(GameId::Tes4);
    } else if (magic == "TES5") {
        return nullptr;
    }
    return nullptr;
}

} // namespace keening