#pragma once

#include "keening/core/esm_reader.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace keening {

/** Result of exporting BOOK and SCPT readable text from a plugin. */
struct TextExportResult {
    std::size_t books_written = 0;
    std::size_t scripts_written = 0;
    std::vector<std::string> errors;

    [[nodiscard]] std::size_t total_written() const {
        return books_written + scripts_written;
    }
};

/** Write one UTF-8 .txt file for each BOOK and SCPT record in a loaded plugin. */
class TextExporter {
public:
    [[nodiscard]] static TextExportResult export_books_and_scripts(
        const ESMReader& reader, const std::string& output_directory);
};

} // namespace keening
