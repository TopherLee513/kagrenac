#pragma once

#include "keening/tes4/records.hpp"

#include <vector>

namespace wraithguard::tes4 {

/** A quest's parsed metadata and the SCPT record it references, when loaded. */
struct QuestScriptBinding {
    const keening::tes4::QuestRecord* quest = nullptr;
    const keening::tes4::ScriptRecord* script = nullptr;
    bool starts_enabled = false;
};

/** Resolve QUST.SCRI FormIDs to SCPT source/bytecode records in loaded data. */
[[nodiscard]] std::vector<QuestScriptBinding> resolve_quest_scripts(
    const keening::tes4::WorldData& world);

} // namespace wraithguard::tes4
