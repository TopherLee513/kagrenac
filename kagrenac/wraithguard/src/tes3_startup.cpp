#include "wraithguard/core/tes3_startup.hpp"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <cstdlib>
#include <sstream>
#include <string_view>
#include <utility>

namespace wraithguard::tes3 {
namespace {

std::string lower_ascii(std::string_view value) {
    std::string result(value);
    std::transform(result.begin(), result.end(), result.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    return result;
}

bool parse_position_cell(const std::string& line, std::array<double, 4>& transform,
                         std::string& cell_id) {
    const auto command = lower_ascii(line);
    const auto command_at = command.find("positioncell");
    if (command_at == std::string::npos) return false;
    const auto comment_at = line.find(';');
    if (comment_at != std::string::npos && comment_at < command_at) return false;

    const char* cursor = line.c_str() + command_at + std::string_view("positioncell").size();
    for (double& value : transform) {
        while (std::isspace(static_cast<unsigned char>(*cursor))) ++cursor;
        char* end = nullptr;
        value = std::strtod(cursor, &end);
        if (end == cursor) return false;
        cursor = end;
        while (std::isspace(static_cast<unsigned char>(*cursor))) ++cursor;
        if (*cursor++ != ',') return false;
    }
    while (std::isspace(static_cast<unsigned char>(*cursor))) ++cursor;
    if (*cursor++ != '"') return false;
    const char* end = std::strchr(cursor, '"');
    if (!end || end == cursor) return false;
    cell_id.assign(cursor, static_cast<std::size_t>(end - cursor));
    return true;
}

} // namespace

std::optional<StartLocation> resolve_new_game_start(
    const std::vector<keening::tes3::ScriptRecord>& scripts) {
    const auto script = std::find_if(scripts.begin(), scripts.end(), [](const auto& candidate) {
        return lower_ascii(candidate.editor_id) == "chargen";
    });
    if (script == scripts.end()) return std::nullopt;

    std::istringstream lines(script->source_code);
    std::string line;
    while (std::getline(lines, line)) {
        std::array<double, 4> transform{};
        std::string cell_id;
        if (parse_position_cell(line, transform, cell_id)) {
            StartLocation result;
            result.script_id = script->editor_id;
            result.cell_id = std::move(cell_id);
            result.transform = transform;
            if (result.cell_id.empty()) return std::nullopt;
            return result;
        }
    }
    return std::nullopt;
}

} // namespace wraithguard::tes3
