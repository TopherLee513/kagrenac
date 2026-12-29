#include "keening/text_exporter.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace keening {
namespace {

std::string utf8_from_plugin_text(const std::string& input) {
    // Morrowind strings are commonly Windows-1252. Bytes in the C1 range are
    // mapped through CP1252; other high bytes use their Latin-1 code points.
    static constexpr std::array<std::uint16_t, 32> cp1252 = {
        0x20ac, 0x0081, 0x201a, 0x0192, 0x201e, 0x2026, 0x2020, 0x2021,
        0x02c6, 0x2030, 0x0160, 0x2039, 0x0152, 0x008d, 0x017d, 0x008f,
        0x0090, 0x2018, 0x2019, 0x201c, 0x201d, 0x2022, 0x2013, 0x2014,
        0x02dc, 0x2122, 0x0161, 0x203a, 0x0153, 0x009d, 0x017e, 0x0178
    };
    std::string output;
    output.reserve(input.size() * 2);
    for (const unsigned char byte : input) {
        const std::uint32_t codepoint = byte >= 0x80 && byte <= 0x9f
            ? cp1252[byte - 0x80] : byte;
        if (codepoint < 0x80) {
            output.push_back(static_cast<char>(codepoint));
        } else if (codepoint < 0x800) {
            output.push_back(static_cast<char>(0xc0 | (codepoint >> 6)));
            output.push_back(static_cast<char>(0x80 | (codepoint & 0x3f)));
        } else {
            output.push_back(static_cast<char>(0xe0 | (codepoint >> 12)));
            output.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3f)));
            output.push_back(static_cast<char>(0x80 | (codepoint & 0x3f)));
        }
    }
    return output;
}

std::string field_text(const ESMRecord& record, const std::string& type) {
    for (const auto& subrecord : record.subrecords) {
        if (subrecord.type == type) return subrecord.as_string();
    }
    return {};
}

std::string record_name(const ESMRecord& record) {
    if (record.type == "SCPT") {
        auto editor_id = field_text(record, "EDID");
        if (!editor_id.empty()) return editor_id;
        for (const auto& subrecord : record.subrecords) {
            if (subrecord.type != "SCHD" || subrecord.data.empty()) continue;
            const auto length = std::min<std::size_t>(32, subrecord.data.size());
            std::string name(reinterpret_cast<const char*>(subrecord.data.data()), length);
            if (const auto terminator = name.find('\0'); terminator != std::string::npos)
                name.resize(terminator);
            if (!name.empty()) return name;
        }
    }
    for (const char* field : {"FULL", "FNAM", "EDID", "NAME"}) {
        auto value = field_text(record, field);
        if (!value.empty()) return value;
    }
    return record.type;
}

std::string safe_filename(std::string value) {
    std::string result;
    result.reserve(value.size());
    bool previous_separator = false;
    for (const unsigned char byte : value) {
        const bool allowed = (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z')
            || (byte >= '0' && byte <= '9') || byte == '-' || byte == '_';
        if (allowed) {
            result.push_back(static_cast<char>(byte));
            previous_separator = false;
        } else if (!previous_separator && !result.empty()) {
            result.push_back('_');
            previous_separator = true;
        }
        if (result.size() >= 72) break;
    }
    while (!result.empty() && result.back() == '_') result.pop_back();
    return result.empty() ? "record" : result;
}

std::string record_identifier(const ESMRecord& record) {
    std::ostringstream out;
    out << "0x" << std::uppercase << std::hex << std::setw(8) << std::setfill('0')
        << record.form_id;
    return out.str();
}

bool write_record_text(const ESMRecord& record, const std::string& plugin_name,
                       std::size_t record_index, const std::filesystem::path& path,
                       std::string& error) {
    std::string content;
    if (record.type == "BOOK") {
        content = field_text(record, "TEXT");
        if (content.empty()) content = field_text(record, "DESC");
    } else if (record.type == "SCPT") {
        content = field_text(record, "SCTX");
    }

    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output) {
        error = "cannot open " + path.string();
        return false;
    }
    const std::string name = record_name(record);
    output << (record.type == "BOOK" ? "Book: " : "Script: ")
           << utf8_from_plugin_text(name) << "\n"
           << "Plugin: " << utf8_from_plugin_text(plugin_name) << "\n"
           << "Record: " << record.type << " " << record_identifier(record)
           << " (index " << record_index << ")\n\n";
    if (content.empty()) {
        output << (record.type == "SCPT"
            ? "[No source text (SCTX) is present in this script record.]\n"
            : "[No book text (TEXT/DESC) is present in this record.]\n");
    } else {
        output << utf8_from_plugin_text(content);
        if (content.back() != '\n') output << '\n';
    }
    if (!output) {
        error = "failed while writing " + path.string();
        return false;
    }
    return true;
}

} // namespace

TextExportResult TextExporter::export_books_and_scripts(
    const ESMReader& reader, const std::string& output_directory) {
    TextExportResult result;
    if (!reader.is_loaded()) {
        result.errors.push_back("plugin reader is not loaded");
        return result;
    }
    const std::filesystem::path root(output_directory);
    std::error_code ec;
    std::filesystem::create_directories(root / "BOOK", ec);
    if (ec) {
        result.errors.push_back("cannot create BOOK output directory: " + ec.message());
        return result;
    }
    std::filesystem::create_directories(root / "SCPT", ec);
    if (ec) {
        result.errors.push_back("cannot create SCPT output directory: " + ec.message());
        return result;
    }

    const auto& records = reader.get_records();
    for (std::size_t index = 0; index < records.size(); ++index) {
        const auto& record = records[index];
        if (record.type != "BOOK" && record.type != "SCPT") continue;
        std::ostringstream filename;
        filename << std::setw(8) << std::setfill('0') << index << '_'
                 << safe_filename(record_name(record)) << ".txt";
        std::string error;
        if (!write_record_text(record, reader.get_plugin_name(), index,
                               root / record.type / filename.str(), error)) {
            result.errors.push_back(std::move(error));
            continue;
        }
        if (record.type == "BOOK") ++result.books_written;
        else ++result.scripts_written;
    }
    return result;
}

} // namespace keening
