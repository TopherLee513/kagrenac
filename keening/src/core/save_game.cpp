#include "keening/core/save_game.hpp"

#include "keening/core/esm_reader.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstring>
#include <filesystem>

namespace keening {
namespace {
std::string lowercase(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char ch) {
        return static_cast<char>(ch >= 'A' && ch <= 'Z' ? ch + ('a' - 'A') : ch);
    });
    return value;
}

template <typename T>
T little_value(const std::vector<std::uint8_t>& bytes, std::size_t offset) {
    T value{};
    if (offset + sizeof(T) <= bytes.size())
        std::memcpy(&value, bytes.data() + offset, sizeof(T));
    return value;
}

std::string fixed_string(const std::vector<std::uint8_t>& bytes,
                         std::size_t offset, std::size_t length) {
    if (offset >= bytes.size()) return {};
    const std::size_t available = std::min(length, bytes.size() - offset);
    const auto* begin = reinterpret_cast<const char*>(bytes.data() + offset);
    const auto* end = std::find(begin, begin + available, '\0');
    std::string result(begin, end);
    while (!result.empty() && (result.back() == ' ' || result.back() == '\t')) result.pop_back();
    return result;
}

const SubRecord* first_subrecord(const ESMRecord& record, const std::string& name) {
    return record.find(name);
}

void read_openmw_metadata(const std::string& path, SaveGameDescriptor& result,
                          std::string& error) {
    ESMReader reader;
    if (!reader.load_type(path, "SAVE")) {
        error = "Could not read OpenMW save metadata: " + reader.last_error();
        return;
    }
    if (reader.get_records().empty()) {
        error = "OpenMW save has no SAVE metadata record";
        return;
    }

    const ESMRecord& save = reader.get_records().front();
    const auto text = [&](const char* tag) -> std::string {
        const SubRecord* item = first_subrecord(save, tag);
        return item ? item->as_string() : std::string{};
    };
    const auto integer = [&](const char* tag) -> std::int32_t {
        const SubRecord* item = first_subrecord(save, tag);
        return item && item->data.size() >= sizeof(std::int32_t)
            ? little_value<std::int32_t>(item->data, 0) : 0;
    };
    const auto real = [&](const char* tag) -> float {
        const SubRecord* item = first_subrecord(save, tag);
        return item && item->data.size() >= sizeof(float)
            ? little_value<float>(item->data, 0) : 0.0f;
    };

    result.character_name = text("PLNA");
    result.level = integer("PLLE");
    result.class_name = text("PLCN");
    if (result.class_name.empty()) result.class_name = text("PLCL");
    result.current_cell = text("PLCE");
    result.description = text("DESC");
    result.current_health = real("CHLT");
    result.maximum_health = real("MHLT");

    if (const SubRecord* stamp = first_subrecord(save, "TSTM"); stamp && stamp->data.size() >= 16) {
        result.game_hour = little_value<float>(stamp->data, 0);
        result.day = little_value<std::int32_t>(stamp->data, 4);
        result.month = little_value<std::int32_t>(stamp->data, 8);
        result.year = little_value<std::int32_t>(stamp->data, 12);
    }
    if (const SubRecord* played = first_subrecord(save, "TIME"); played && played->data.size() >= 8)
        result.time_played_seconds = little_value<double>(played->data, 0);
    if (const SubRecord* screenshot = first_subrecord(save, "SCRN"); screenshot
        && screenshot->data.size() <= 16u * 1024u * 1024u)
        result.screenshot = screenshot->data;

    for (const SubRecord& item : save.subrecords)
        if (item.type == "DEPE" && !item.as_string().empty())
            result.required_plugins.push_back(item.as_string());
    if (result.required_plugins.empty())
        for (const MasterInfo& master : reader.get_hedr().masters)
            result.required_plugins.push_back(master.name);

    result.metadata_parsed = !result.character_name.empty() || !result.current_cell.empty()
        || result.level > 0 || !result.required_plugins.empty();
    if (!result.metadata_parsed)
        error = "OpenMW save metadata record did not contain recognized fields";
}

void read_vanilla_ess_metadata(const std::string& path, SaveGameDescriptor& result,
                               std::string& error) {
    // Bethesda's original save payload is not fully specified. Read only the
    // stable fixed-width GMDT name and cell fields used by known TES3 saves.
    ESMReader reader;
    if (!reader.load_types(path, {"SAVE", "GMDT", "NPC_", "NPCC", "REFR", "CELL", "PCDT"})) {
        error = "Could not read Morrowind save metadata: " + reader.last_error();
        return;
    }
    for (const MasterInfo& master : reader.get_hedr().masters)
        result.required_plugins.push_back(master.name);
    for (const ESMRecord& record : reader.get_records()) {
        const SubRecord* data = record.type == "GMDT"
            ? (record.subrecords.empty() ? nullptr : &record.subrecords.front())
            : record.find("GMDT");
        if (!data) continue;
        result.current_cell = fixed_string(data->data, 24, 64);
        result.character_name = fixed_string(data->data, 92, 32);
        break;
    }
    // Vanilla Morrowind stores the live player as a saved REFR, followed by
    // ACDT's dynamic attributes. The containing CELL immediately precedes its
    // saved references in the ESS record stream.
    std::string containing_cell;
    std::int32_t containing_grid_x = 0;
    std::int32_t containing_grid_y = 0;
    bool containing_cell_is_interior = false;
    for (const ESMRecord& record : reader.get_records()) {
        if (record.type == "CELL") {
            containing_cell = record.get_string("NAME");
            containing_cell_is_interior = !containing_cell.empty();
            if (const SubRecord* cell_data = record.find("DATA"); cell_data && cell_data->data.size() >= 12) {
                containing_grid_x = little_value<std::int32_t>(cell_data->data, 4);
                containing_grid_y = little_value<std::int32_t>(cell_data->data, 8);
            }
            continue;
        }
        if (record.type == "NPC_" && lowercase(record.get_string("NAME")) == "player") {
            if (result.character_name.empty()) result.character_name = record.get_string("FNAM");
            result.class_name = record.get_string("CNAM");
            if (const SubRecord* npdt = record.find("NPDT"); npdt && npdt->data.size() >= 52)
                result.level = little_value<std::int16_t>(npdt->data, 0);
            continue;
        }
        if (record.type != "REFR" || lowercase(record.get_string("NAME")) != "playersavegame")
            continue;
        if (const SubRecord* transform = record.find("DATA"); transform && transform->data.size() >= 24) {
            result.position_x = little_value<float>(transform->data, 0);
            result.position_y = little_value<float>(transform->data, 4);
            result.position_z = little_value<float>(transform->data, 8);
            result.rotation_x = little_value<float>(transform->data, 12);
            result.rotation_y = little_value<float>(transform->data, 16);
            result.rotation_z = little_value<float>(transform->data, 20);
            result.has_player_transform = true;
            result.is_interior = containing_cell_is_interior;
            result.grid_x = containing_grid_x;
            result.grid_y = containing_grid_y;
            if (result.current_cell.empty()) result.current_cell = containing_cell;
        }
        if (const SubRecord* actor = record.find("ACDT"); actor && actor->data.size() >= 112) {
            result.current_health = little_value<float>(actor->data, 40);
            result.maximum_health = little_value<float>(actor->data, 44);
            result.current_fatigue = little_value<float>(actor->data, 48);
            result.maximum_fatigue = little_value<float>(actor->data, 52);
            result.current_magicka = little_value<float>(actor->data, 56);
            result.maximum_magicka = little_value<float>(actor->data, 60);
            for (std::size_t i = 0; i < 8; ++i) {
                result.attributes.push_back(little_value<float>(actor->data, 80 + i * 8));
                result.maximum_attributes.push_back(little_value<float>(actor->data, 84 + i * 8));
            }
        }
        break;
    }
    result.metadata_parsed = !result.character_name.empty() || !result.current_cell.empty()
        || !result.required_plugins.empty();
    if (!result.metadata_parsed)
        error = "Morrowind save did not contain recognized character metadata";
    else if (!result.has_player_transform)
        error = "Morrowind save metadata was read, but its saved player transform was not found";
}
} // namespace

SaveGameFormat save_game_format_from_path(const std::string& path) {
    const auto extension = lowercase(std::filesystem::path(path).extension().string());
    if (extension == ".ess") return SaveGameFormat::Tes3Ess;
    if (extension == ".omwsave") return SaveGameFormat::OpenMwSave;
    if (extension == ".kwsave") return SaveGameFormat::Godowind;
    return SaveGameFormat::Unknown;
}

bool SaveGameReader::probe(const std::string& path, SaveGameDescriptor& result,
                           std::string& error) const {
    result = {};
    error.clear();
    result.format = save_game_format_from_path(path);
    if (result.format == SaveGameFormat::Unknown) {
        error = "Unrecognized save-game extension";
        return false;
    }
    std::error_code ec;
    const std::filesystem::path source(path);
    if (!std::filesystem::is_regular_file(source, ec) || ec) {
        error = "Save-game path is not a readable regular file";
        return false;
    }
    result.path = source.string();
    result.file_size = std::filesystem::file_size(source, ec);
    if (ec) {
        error = "Could not read save-game file size";
        result = {};
        return false;
    }
    if (result.format == SaveGameFormat::Tes3Ess || result.format == SaveGameFormat::OpenMwSave) {
        result.game = GameId::Tes3;
        if (result.format == SaveGameFormat::Tes3Ess)
            read_vanilla_ess_metadata(path, result, error);
        else
            read_openmw_metadata(path, result, error);
    }
    return true;
}

} // namespace keening
