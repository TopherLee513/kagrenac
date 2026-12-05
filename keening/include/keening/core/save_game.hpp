#pragma once

#include "keening/core/format.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace keening {

/** Recognition metadata only. Save payload parsing is intentionally separate
 * from ESMReader because ESS and OMW save containers are not plugins. */
struct SaveGameDescriptor {
    SaveGameFormat format = SaveGameFormat::Unknown;
    GameId game = GameId::Unknown;
    std::string path;
    std::uint64_t file_size = 0;
    std::string character_name;
    std::vector<std::string> required_plugins;
    bool metadata_parsed = false;
};

/** Identifies supported save-family extensions without misreading them as ESM. */
class SaveGameReader {
public:
    bool probe(const std::string& path, SaveGameDescriptor& result,
               std::string& error) const;
};

} // namespace keening
