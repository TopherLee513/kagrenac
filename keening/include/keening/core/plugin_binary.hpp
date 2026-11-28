/**
 * @file keening/core/plugin_binary.hpp
 * @brief Lossless engine-neutral binary storage for ESM/ESP record streams.
 */
#pragma once

#include "keening/core/esm_reader.hpp"

#include <cstdint>
#include <string>

namespace keening {

/**
 * Writes the complete record content of a loaded ESM/ESP into a compact
 * Kagrenac binary container. Unlike the TES3 world serializer, this format is
 * not limited to CELL/LAND/world data and is suitable for every record type
 * exposed by ESMReader, including TES4 records.
 */
class PluginBinarySerializer {
public:
    /** Current on-disk container version. */
    static constexpr std::uint32_t VERSION = 1;

    /** Write every loaded header and record to @p path. */
    bool write(const ESMReader& reader, const std::string& path) const;

    /** Convenience overload that loads @p plugin_path before writing. */
    bool write_plugin(const std::string& plugin_path, const std::string& path) const;

    /** Return the canonical extension for a master or plugin file. */
    static const char* extension(bool is_master) noexcept;
};

} // namespace keening
