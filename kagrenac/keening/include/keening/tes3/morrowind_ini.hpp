/**
 * @file keening/include/keening/tes3/morrowind_ini.hpp
 * @brief morrowind ini.
 */

#pragma once

#include <map>
#include <string>
#include <vector>

namespace keening::tes3 {

/**
 * Lossless-enough Morrowind.ini reader for the installation layer.
 * Values are retained as strings because Bethesda's INI mixes booleans,
 * numbers, paths, and engine-specific tokens. Conversion into Godot settings
 * belongs to the Godowind layer, not the file reader.
 */
class MorrowindIni {
public:
    using Section = std::map<std::string, std::string>;

    bool load(const std::string& path);
    bool save(const std::string& path) const;
    bool load_text(const std::string& text);

    const std::map<std::string, Section>& sections() const { return m_sections; }
    const std::vector<std::string>& comments() const { return m_comments; }
    std::string get(const std::string& section, const std::string& key,
                    const std::string& fallback = {}) const;
    bool has(const std::string& section, const std::string& key) const;

private:
    std::map<std::string, Section> m_sections;
    std::vector<std::string> m_comments;
};

} // namespace keening::tes3
