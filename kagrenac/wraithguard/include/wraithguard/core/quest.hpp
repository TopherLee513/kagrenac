#pragma once

#include <keening/tes3/world_data.hpp>
#include <keening/tes4/records.hpp>

#include <cstdint>
#include <string>
#include <vector>

namespace wraithguard::core {

/** Source family retained alongside portable quest presentation data. */
enum class QuestFamily { Tes3, Tes4 };

/** Journal text attached to a portable quest stage. */
struct QuestLogEntry {
    std::string id;
    std::string text;
    uint32_t flags = 0;
};

struct QuestStage {
    int32_t id = 0;
    std::vector<QuestLogEntry> entries;
};

struct QuestObjective {
    std::string id;
    std::string description;
    std::vector<std::string> targets;
};

/**
 * Portable quest record view. It contains authored data only; progress remains
 * in the shared quest-state store, and family-specific adapters keep ownership
 * and script semantics in TES3/TES4 runtime code.
 */
struct QuestDefinition {
    QuestFamily family = QuestFamily::Tes3;
    std::string id;
    std::string title;
    std::string description;
    uint32_t flags = 0;
    int32_t priority = 0;
    std::vector<QuestStage> stages;
    std::vector<QuestObjective> objectives;
};

[[nodiscard]] std::vector<QuestDefinition> build_quest_definitions(
    const keening::tes3::WorldData& world);
[[nodiscard]] std::vector<QuestDefinition> build_quest_definitions(
    const keening::tes4::WorldData& world);

} // namespace wraithguard::core
