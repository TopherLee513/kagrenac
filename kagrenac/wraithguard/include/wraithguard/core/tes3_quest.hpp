#pragma once

#include "keening/tes3/world_data.hpp"

#include <string_view>
#include <vector>

namespace wraithguard::tes3 {

/** TES3 quest metadata, ordered journal entries, and scripts that address it. */
struct QuestScriptBinding {
    const keening::tes3::QuestRecord* quest = nullptr;
    std::vector<const keening::tes3::ScriptRecord*> scripts;
};

/** A quest journal entry resolved by quest editor ID and authored stage index. */
struct JournalEntryView {
    const keening::tes3::QuestRecord* quest = nullptr;
    const keening::tes3::JournalRecord* entry = nullptr;
};

/** Resolve quest IDs used by Journal/SetJournalIndex script commands. */
[[nodiscard]] std::vector<QuestScriptBinding> resolve_quest_scripts(
    const keening::tes3::WorldData& world);

[[nodiscard]] JournalEntryView resolve_journal_entry(
    const keening::tes3::WorldData& world, std::string_view quest_id, int32_t index);

} // namespace wraithguard::tes3
