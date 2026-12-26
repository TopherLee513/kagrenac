#pragma once

#include <keening/tes3/records.hpp>

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace wraithguard::tes3 {

/** A new-game placement recovered from a TES3 CharGen script command. */
struct StartLocation {
    std::string script_id;
    std::string cell_id;
    // TES3 game units: X, Y, Z, and heading in degrees.
    std::array<double, 4> transform{};
};

/**
 * Resolve the vanilla TES3 new-game placement from the CharGen script's
 * Player->PositionCell command. Returns empty when the script or command is
 * missing or malformed; callers may then present an explicit exploration
 * start instead of silently choosing a hardcoded cell origin.
 */
[[nodiscard]] std::optional<StartLocation> resolve_new_game_start(
    const std::vector<keening::tes3::ScriptRecord>& scripts);

} // namespace wraithguard::tes3
