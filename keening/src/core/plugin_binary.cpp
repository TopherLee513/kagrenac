/**
 * @file keening/src/core/plugin_binary.cpp
 * @brief Implementation of the complete ESM/ESP binary export container.
 */
#include "keening/core/plugin_binary.hpp"

#include <filesystem>
#include <fstream>

namespace keening {
namespace {
namespace fs = std::filesystem;
constexpr char kMagic[] = "KPLG";
constexpr std::uint32_t kHeaderVersion = 2;

void write_u8(std::ofstream& out, std::uint8_t value) {
    out.write(reinterpret_cast<const char*>(&value), sizeof(value));
}
void write_u16(std::ofstream& out, std::uint16_t value) {
    out.write(reinterpret_cast<const char*>(&value), sizeof(value));
}
void write_u32(std::ofstream& out, std::uint32_t value) {
    out.write(reinterpret_cast<const char*>(&value), sizeof(value));
}
void write_u64(std::ofstream& out, std::uint64_t value) {
    out.write(reinterpret_cast<const char*>(&value), sizeof(value));
}
void write_string(std::ofstream& out, const std::string& value) {
    write_u32(out, static_cast<std::uint32_t>(value.size()));
    if (!value.empty()) out.write(value.data(), static_cast<std::streamsize>(value.size()));
}
void write_record(std::ofstream& out, const ESMRecord& record) {
    out.write(record.type.data(), 4);
    write_u32(out, record.form_id);
    write_u32(out, record.auxiliary);
    write_u32(out, record.flags);
    write_u32(out, record.parent_form_id);
    write_u32(out, static_cast<std::uint32_t>(record.group_path.size()));
    for (const auto& group : record.group_path) {
        write_u32(out, group.label);
        write_u32(out, group.type);
        write_u16(out, group.stamp);
        write_u16(out, group.unknown);
    }
    write_u32(out, static_cast<std::uint32_t>(record.subrecords.size()));
    for (const auto& sub : record.subrecords) {
        out.write(sub.type.data(), 4);
        write_u32(out, static_cast<std::uint32_t>(sub.data.size()));
        if (!sub.data.empty())
            out.write(reinterpret_cast<const char*>(sub.data.data()),
                      static_cast<std::streamsize>(sub.data.size()));
    }
}
} // namespace

const char* PluginBinarySerializer::extension(bool is_master) noexcept {
    return is_master ? ".km" : ".kp";
}

bool PluginBinarySerializer::write(const ESMReader& reader, const std::string& path) const {
    if (!reader.is_loaded()) return false;

    const fs::path output(path);
    std::error_code ec;
    if (!output.parent_path().empty()) fs::create_directories(output.parent_path(), ec);
    if (ec) return false;

    std::ofstream out(output, std::ios::binary | std::ios::trunc);
    if (!out) return false;

    out.write(kMagic, 4);
    write_u32(out, kHeaderVersion);
    write_u8(out, static_cast<std::uint8_t>(reader.format()));
    write_u8(out, static_cast<std::uint8_t>(reader.game_id()));
    write_u8(out, reader.is_master() ? 1u : 0u);
    write_u8(out, 0u);
    write_string(out, reader.get_plugin_name());
    write_u32(out, static_cast<std::uint32_t>(reader.get_hedr().masters.size()));
    for (const auto& master : reader.get_hedr().masters) {
        write_string(out, master.name);
        write_u64(out, master.size);
    }

    // The complete TES3/TES4 header record is retained before the ordinary
    // record stream. This includes unknown header subrecords.
    write_record(out, reader.get_header_record());
    write_u32(out, static_cast<std::uint32_t>(reader.get_records().size()));
    for (const auto& record : reader.get_records()) write_record(out, record);

    return static_cast<bool>(out);
}

bool PluginBinarySerializer::write_plugin(const std::string& plugin_path,
                                          const std::string& path) const {
    ESMReader reader;
    return reader.load(plugin_path) && write(reader, path);
}

} // namespace keening
