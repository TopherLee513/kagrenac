#include <keening/core/save_game.hpp>
#include <wraithguard/core/tes3_save.hpp>

#include <filesystem>
#include <fstream>

int main() {
    using namespace keening;
    const auto temp = std::filesystem::temp_directory_path() / "kagrenac-save-probe.ess";
    {
        std::ofstream file(temp, std::ios::binary);
        file << "fixture";
    }
    SaveGameDescriptor descriptor;
    std::string error;
    SaveGameReader reader;
    if (!reader.probe(temp.string(), descriptor, error)
        || descriptor.format != SaveGameFormat::Tes3Ess
        || descriptor.game != GameId::Tes3 || descriptor.file_size != 7
        || descriptor.metadata_parsed || !descriptor.required_plugins.empty()) {
        std::filesystem::remove(temp);
        return 1;
    }
    std::filesystem::remove(temp);
    if (save_game_format_from_path("slot.OMWSAVE") != SaveGameFormat::OpenMwSave
        || save_game_format_from_path("slot.kwsave") != SaveGameFormat::Godowind)
        return 2;

    const auto order = wraithguard::tes3::append_save_plugins(
        {"Morrowind.esm", "Patch.esp"}, {"morrowind.esm", "Tribunal.esm", "Extra.esp"});
    if (order.size() != 4 || order[0] != "Morrowind.esm" || order[1] != "Patch.esp"
        || order[2] != "Tribunal.esm" || order[3] != "Extra.esp")
        return 3;

    wraithguard::tes3::SaveOverlay save;
    save.required_plugins = order;
    save.elapsed_game_seconds = 98765;
    save.year = 428;
    save.month = 2;
    save.day = 7;
    save.weather_id = 4;
    save.current_cell = "Balmora, Guild of Mages";
    save.player_position = {1.0f, 2.0f, 3.0f};
    save.player_yaw = 0.5f;
    save.door_open_states.emplace_back("Morrowind.esm:17:Balmora, Guild of Mages", true);
    const auto custom_path = std::filesystem::temp_directory_path() / "kagrenac-test.kwsave";
    if (!wraithguard::tes3::write_godowind_save(save, custom_path.string(), error)) return 4;
    wraithguard::tes3::SaveOverlay restored;
    if (!wraithguard::tes3::read_godowind_save(custom_path.string(), restored, error)) {
        std::filesystem::remove(custom_path);
        return 5;
    }
    std::filesystem::remove(custom_path);
    if (restored.required_plugins != order || restored.elapsed_game_seconds != 98765
        || restored.year != 428 || restored.month != 2 || restored.day != 7
        || restored.weather_id != 4 || restored.current_cell != save.current_cell
        || restored.player_position != save.player_position || restored.player_yaw != 0.5f
        || restored.door_open_states != save.door_open_states)
        return 6;
    return 0;
}
