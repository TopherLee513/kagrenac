#include <keening/core/save_game.hpp>
#include <wraithguard/core/tes3_save.hpp>
#include <nlohmann/json.hpp>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <array>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace {
void put_u32(std::ostream& out, std::uint32_t value) {
    for (int i = 0; i < 4; ++i) out.put(static_cast<char>((value >> (i * 8)) & 0xff));
}

void put_subrecord(std::ostream& out, const std::string& type,
                   const std::vector<std::uint8_t>& data) {
    out.write(type.data(), 4);
    put_u32(out, static_cast<std::uint32_t>(data.size()));
    if (!data.empty()) out.write(reinterpret_cast<const char*>(data.data()), data.size());
}

template <typename T>
std::vector<std::uint8_t> scalar(T value) {
    std::vector<std::uint8_t> bytes(sizeof(T));
    std::memcpy(bytes.data(), &value, sizeof(T));
    return bytes;
}

std::vector<std::uint8_t> bytes_of(const std::string& value) {
    return {value.begin(), value.end()};
}

void put_tes3_save_header(std::ostream& out,
                          const std::vector<std::string>& masters = {}) {
    std::ostringstream payload(std::ios::binary);
    std::array<char, 300> hedr{};
    const std::vector<std::uint8_t> hedr_data(hedr.begin(), hedr.end());
    put_subrecord(payload, "HEDR", hedr_data);
    const std::array<std::uint8_t, 8> master_size{};
    for (const auto& master : masters) {
        auto name = bytes_of(master);
        name.push_back(0);
        put_subrecord(payload, "MAST", name);
        const std::vector<std::uint8_t> master_data(master_size.begin(), master_size.end());
        put_subrecord(payload, "DATA", master_data);
    }
    const std::string bytes = payload.str();
    out.write("TES3", 4);
    put_u32(out, static_cast<std::uint32_t>(bytes.size()));
    put_u32(out, 0);
    put_u32(out, 0);
    out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
}

void put_save_record(std::ostream& out, const std::vector<std::uint8_t>& payload) {
    out.write("SAVE", 4);
    put_u32(out, static_cast<std::uint32_t>(payload.size()));
    put_u32(out, 0);
    put_u32(out, 0);
    out.write(reinterpret_cast<const char*>(payload.data()), payload.size());
}

std::vector<std::uint8_t> subrecords(const std::vector<std::pair<std::string, std::vector<std::uint8_t>>>& fields) {
    std::ostringstream out(std::ios::binary);
    for (const auto& [type, data] : fields) put_subrecord(out, type, data);
    const std::string bytes = out.str();
    return {bytes.begin(), bytes.end()};
}
} // namespace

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

    const auto openmw = std::filesystem::temp_directory_path() / "kagrenac-save-metadata.omwsave";
    {
        std::ofstream file(openmw, std::ios::binary);
        put_tes3_save_header(file);
        const auto time = [&]() {
            auto bytes = scalar(13.5f);
            for (std::int32_t value : {4, 6, 428}) {
                auto part = scalar(value);
                bytes.insert(bytes.end(), part.begin(), part.end());
            }
            return bytes;
        }();
        put_save_record(file, subrecords({
            {"PLNA", bytes_of("Nerevar")}, {"PLLE", scalar<std::int32_t>(11)},
            {"PLCN", bytes_of("Wanderer")}, {"PLCE", bytes_of("Vivec, Foreign Quarter")},
            {"TSTM", time}, {"TIME", scalar(3600.5)}, {"DESC", bytes_of("Test save")},
            {"DEPE", bytes_of("Morrowind.esm")}, {"CHLT", scalar(87.0f)},
            {"MHLT", scalar(100.0f)}, {"SCRN", {0xff, 0xd8, 0xff}}
        }));
    }
    if (!reader.probe(openmw.string(), descriptor, error)
        || !descriptor.metadata_parsed || descriptor.character_name != "Nerevar"
        || descriptor.class_name != "Wanderer" || descriptor.level != 11
        || descriptor.current_cell != "Vivec, Foreign Quarter"
        || descriptor.year != 428 || descriptor.month != 6 || descriptor.day != 4
        || descriptor.game_hour != 13.5f || descriptor.time_played_seconds != 3600.5
        || descriptor.current_health != 87.0f || descriptor.maximum_health != 100.0f
        || descriptor.required_plugins != std::vector<std::string>{"Morrowind.esm"}
        || descriptor.screenshot.size() != 3) {
        std::filesystem::remove(openmw);
        return 7;
    }
    std::filesystem::remove(openmw);

    const auto vanilla = std::filesystem::temp_directory_path() / "kagrenac-save-metadata.ess";
    {
        std::ofstream file(vanilla, std::ios::binary);
        put_tes3_save_header(file, {"Morrowind.esm", "Tribunal.esm", "custom.esp"});
        std::vector<std::uint8_t> game_data(124);
        const std::string cell = "Balmora";
        const std::string player = "Nerevar";
        std::copy(cell.begin(), cell.end(), game_data.begin() + 24);
        std::copy(player.begin(), player.end(), game_data.begin() + 92);
        put_save_record(file, subrecords({{"GMDT", game_data}}));
    }
    if (!reader.probe(vanilla.string(), descriptor, error)
        || !descriptor.metadata_parsed || descriptor.character_name != "Nerevar"
        || descriptor.current_cell != "Balmora"
        || descriptor.required_plugins != std::vector<std::string>{
            "Morrowind.esm", "Tribunal.esm", "custom.esp"}) {
        std::cerr << "vanilla ESS fixture: parsed=" << descriptor.metadata_parsed
                  << " name=" << descriptor.character_name << " cell=" << descriptor.current_cell
                  << " plugins=" << descriptor.required_plugins.size() << " error=" << error << '\n';
        for (const auto& plugin : descriptor.required_plugins) std::cerr << '[' << plugin << "]\n";
        std::filesystem::remove(vanilla);
        return 8;
    }
    std::filesystem::remove(vanilla);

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
    save.game_hour = 13.25f;
    save.year = 428;
    save.month = 2;
    save.day = 7;
    save.weather_id = 4;
    save.current_cell = "Balmora, Guild of Mages";
    save.player_position = {1.0f, 2.0f, 3.0f};
    save.player_yaw = 0.5f;
    save.is_interior = true;
    save.grid_x = -3;
    save.grid_y = 7;
    save.runtime_state_json = R"({"script_state":{"player_reputation":12},"player_state":{"level":4}})";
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
        || restored.game_hour != 13.25f || !restored.is_interior
        || restored.grid_x != -3 || restored.grid_y != 7
        || restored.weather_id != 4 || restored.current_cell != save.current_cell
        || restored.player_position != save.player_position || restored.player_yaw != 0.5f
        || nlohmann::json::parse(restored.runtime_state_json)
            != nlohmann::json::parse(save.runtime_state_json)
        || restored.door_open_states != save.door_open_states)
        return 6;

    const auto legacy_path = std::filesystem::temp_directory_path() / "kagrenac-test-v1.kwsave";
    {
        std::ofstream legacy(legacy_path);
        legacy << R"({"format":"KagrenacGodowindSave","version":1,"game":"tes3",
                      "required_plugins":["Morrowind.esm"],"current_cell":"Seyda Neen",
                      "player_position":[1.0,2.0,3.0],"player_yaw":0.0})";
    }
    wraithguard::tes3::SaveOverlay legacy_save;
    const bool legacy_read = wraithguard::tes3::read_godowind_save(
        legacy_path.string(), legacy_save, error);
    std::filesystem::remove(legacy_path);
    if (!legacy_read || legacy_save.required_plugins != std::vector<std::string>{"Morrowind.esm"}
        || legacy_save.current_cell != "Seyda Neen" || legacy_save.runtime_state_json != "{}")
        return 7;
    return 0;
}
