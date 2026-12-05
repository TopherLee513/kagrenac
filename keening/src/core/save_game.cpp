#include "keening/core/save_game.hpp"

#include <algorithm>
#include <filesystem>

namespace keening {
namespace {
std::string lowercase(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char ch) {
        return static_cast<char>(ch >= 'A' && ch <= 'Z' ? ch + ('a' - 'A') : ch);
    });
    return value;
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
    // ESS and OMW save payloads need format-specific parsers before metadata
    // or plugin dependencies can be trusted.
    if (result.format == SaveGameFormat::Tes3Ess || result.format == SaveGameFormat::OpenMwSave)
        result.game = GameId::Tes3;
    return true;
}

} // namespace keening
