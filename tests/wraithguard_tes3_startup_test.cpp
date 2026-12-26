#include <wraithguard/core/tes3_startup.hpp>
#include <wraithguard/core/tes3_script.hpp>

#include <cassert>
#include <vector>

int main() {
    using keening::tes3::ScriptRecord;
    using wraithguard::tes3::resolve_new_game_start;

    ScriptRecord unrelated;
    unrelated.editor_id = "AnotherScript";
    unrelated.source_code = "begin AnotherScript\nPositionCell 1, 2, 3, 4, \"Wrong Cell\"\nend\n";
    assert(!resolve_new_game_start({unrelated}));

    ScriptRecord chargen;
    chargen.editor_id = "cHaRgEn";
    chargen.source_code =
        "begin CharGen\n"
        "; the initial placement is part of the game script\n"
        "DisablePlayerControls\n"
        "Player->PositionCell 61,-135, 24, 340, \"Imperial Prison Ship\"\n"
        "ChangeWeather \"Bitter Coast Region\" 1\n"
        "end CharGen\n";
    const auto start = resolve_new_game_start({unrelated, chargen});
    assert(start.has_value());
    assert(start->script_id == "cHaRgEn");
    assert(start->cell_id == "Imperial Prison Ship");
    assert(start->transform[0] == 61.0);
    assert(start->transform[1] == -135.0);
    assert(start->transform[2] == 24.0);
    assert(start->transform[3] == 340.0);

    chargen.source_code = "begin CharGen\nPlayer->PositionCell 1, 2, 3, 4\nend CharGen\n";
    assert(!resolve_new_game_start({chargen}));

    ScriptRecord ring;
    ring.editor_id = "CharGen_ring_keley";
    ring.source_code =
        "begin CharGen_ring_keley\n"
        "short OnPCAdd\n"
        "if ( OnPCAdd == 1 )\n"
        "  EnableMagicMenu\n"
        "  MessageBox \"You now have a Magic Menu.\" \"Ok\"\n"
        "  set state to 10\n"
        "endif\n"
        "end CharGen_ring_keley\n";
    const auto analysis = wraithguard::tes3::analyze_script(ring);
    assert(analysis.script_id == "CharGen_ring_keley");
    assert(analysis.commands.size() == 2);
    assert(analysis.commands[0].name == "EnableMagicMenu");
    assert(analysis.commands[1].name == "MessageBox");
    assert(analysis.commands[1].arguments.size() == 2);
    wraithguard::tes3::ScriptContext ring_context;
    ring_context.event = "OnPCAdd";
    ring_context.globals["chargenstate"] = 10.0;
    std::unordered_map<std::string, double> ring_state{{"state", 0.0}};
    const auto ring_actions = wraithguard::tes3::execute_basic_script(ring, ring_context, ring_state);
    assert(ring_actions.size() == 2);
    assert(ring_actions[0].kind == wraithguard::tes3::ScriptAction::Kind::EnableMagicMenu);
    assert(ring_actions[1].kind == wraithguard::tes3::ScriptAction::Kind::MessageBox);
    assert(ring_actions[1].text == "You now have a Magic Menu.");
    assert(ring_state["state"] == 10.0);

    ring.source_code = "begin Barrel\nMessageBox \"Leave the ring.\" \"Ok\"\nend Barrel\n";
    const auto barrel_analysis = wraithguard::tes3::analyze_script(ring);
    assert(barrel_analysis.commands.size() == 1);
    assert(barrel_analysis.commands.front().name == "MessageBox");
    const auto barrel_actions = wraithguard::tes3::execute_basic_script(ring, {}, ring_state);
    assert(barrel_actions.size() == 1);
    assert(barrel_actions.front().text == "Leave the ring.");
}
