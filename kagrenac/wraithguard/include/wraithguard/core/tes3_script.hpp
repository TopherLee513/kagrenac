#pragma once

#include <keening/tes3/records.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace wraithguard::tes3 {

/** One source-level MWScript command with an optional object receiver. */
struct ScriptCommand {
    std::size_t line = 0;
    std::string receiver;
    std::string name;
    std::vector<std::string> arguments;
    /** Whether execute_basic_script currently implements this command. */
    bool basic_executor_supported = false;
};

/** Shallow, engine-neutral view for resolving command handlers and game refs. */
struct ScriptAnalysis {
    std::string script_id;
    std::vector<std::string> referenced_objects;
    std::vector<std::string> referenced_quests;
    std::vector<ScriptCommand> commands;
};

struct ScriptContext {
    std::string event;
    /** Dialogue INFO result scripts execute unqualified object commands on their speaker. */
    std::string dialogue_speaker_id;
    std::unordered_map<std::string, double> globals;
    /** Caller-supplied TES3-native function results, keyed by function and argument. */
    std::unordered_map<std::string, double> function_values;
    std::unordered_map<std::string, int32_t> item_counts;
    std::unordered_map<std::string, int32_t> journal_indices;
    bool menu_mode = false;
    bool xbox = false;
};

/** Resolved script attached either to a placed reference or its base record. */
struct ObjectScriptBinding {
    std::string object_id;
    std::string script_id;
    bool from_reference = false;
    bool script_record_found = false;
};

/** Resolve the script for a placed reference, preferring a reference SCRI over base-record SCRI. */
[[nodiscard]] ObjectScriptBinding resolve_object_script(
    const keening::tes3::WorldData& world, const keening::tes3::CellReference& reference);

struct ScriptAction {
    enum class Kind {
        MessageBox, EnableMagicMenu, DisableMagicMenu, EnableMapMenu,
        EnablePlayerJumping, EnablePlayerFighting, EnablePlayerMagic,
        JournalUpdate, AddItem, RemoveItem, AiTravel, AiWander, ForceSneak, ClearForceSneak,
        StartScript, StopScript, AddTopic, DialogueChoice, Goodbye,
        ModDisposition, SetFight, ModifyPlayerFactionReputation, ModifyPlayerReputation,
        SetPlayerReputation, JoinPlayerFaction, LeavePlayerFaction,
        ExpelPlayerFaction, ClearPlayerFactionExpulsion,
        RaisePlayerFactionRank, LowerPlayerFactionRank
    };
    Kind kind = Kind::MessageBox;
    std::string text;
    std::vector<std::string> buttons;
    std::string quest_id;
    std::string script_id;
    std::string topic_id;
    std::string faction_id;
    std::vector<std::string> choice_labels;
    std::vector<int32_t> choice_values;
    int32_t journal_index = 0;
    bool adds_journal_entry = false;
    std::string receiver;
    std::string item_id;
    int32_t item_count = 0;
    int32_t actor_value = 0;
    /** Numeric arguments for AI package commands, in source order. */
    std::vector<double> numeric_arguments;
};

/** Execute only the initial TES3 gameplay command subset; preserve local state. */
[[nodiscard]] std::vector<ScriptAction> execute_basic_script(
    const keening::tes3::ScriptRecord& script, const ScriptContext& context,
    std::unordered_map<std::string, double>& local_state,
    std::unordered_map<std::string, int32_t>* journal_state = nullptr,
    std::unordered_map<std::string, double>* global_state = nullptr);

/** Parse a TES3 script and collect its commands plus referenced game IDs. */
[[nodiscard]] ScriptAnalysis analyze_script(const keening::tes3::ScriptRecord& script);

} // namespace wraithguard::tes3
