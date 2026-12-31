#include <wraithguard/core/tes3_script.hpp>
#include <keening/tes3/world_data.hpp>

int main() {
    using namespace wraithguard::tes3;
    keening::tes3::WorldData world;
    auto& activator = world.activators.emplace_back();
    activator.editor_id = "barrel_behind_office";
    activator.script_id = "barrel_magic_menu";
    auto& script = world.scripts.emplace_back();
    script.editor_id = "barrel_magic_menu";
    script.source_code = "begin barrel_magic_menu\n"
        "messagebox \"A message\"\n"
        "playsound \"barrel_open\"\n"
        "end\n";

    const auto analysis = analyze_script(script);
    if (analysis.commands.size() != 2
        || !analysis.commands[0].basic_executor_supported
        || analysis.commands[1].basic_executor_supported) return 4;

    keening::tes3::CellReference reference;
    reference.object_id = "BARREL_BEHIND_OFFICE";
    auto resolved = resolve_object_script(world, reference);
    if (resolved.object_id != reference.object_id || resolved.script_id != "barrel_magic_menu"
        || resolved.from_reference || !resolved.script_record_found) return 1;

    reference.script_id = "reference_override";
    resolved = resolve_object_script(world, reference);
    if (resolved.script_id != "reference_override" || !resolved.from_reference
        || resolved.script_record_found) return 2;

    reference.script_id.clear();
    reference.object_id = "unscripted_crate";
    resolved = resolve_object_script(world, reference);
    if (!resolved.script_id.empty() || resolved.from_reference || resolved.script_record_found) return 3;

    script.editor_id = "reputation_commands";
    script.source_code = "begin reputation_commands\n"
        "Player->ModReputation 2\n"
        "Player->SetReputation 35\n"
        "end\n";
    const auto reputation_analysis = analyze_script(script);
    if (reputation_analysis.commands.size() != 2
        || !reputation_analysis.commands[0].basic_executor_supported
        || !reputation_analysis.commands[1].basic_executor_supported) return 5;
    std::unordered_map<std::string, double> locals;
    const auto actions = execute_basic_script(script, {}, locals);
    if (actions.size() != 2
        || actions[0].kind != ScriptAction::Kind::ModifyPlayerReputation
        || actions[0].actor_value != 2
        || actions[1].kind != ScriptAction::Kind::SetPlayerReputation
        || actions[1].actor_value != 35) return 6;
    return 0;
}
