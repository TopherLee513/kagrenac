/**
 * @file keening/include/keening/tes3/world_serializer.hpp
 * @brief Binary serialization for cached TES3 world records and indexes.
 */

// keening/include/keening/tes3/world_serializer.hpp
// TES3 (Morrowind) world cache serializer.
// Parallel types will live in tes4::, fo3::, fnv::, etc.
#pragma once

#include "keening/tes3/world_data.hpp"
#include <string>
#include <fstream>

namespace keening::tes3 {

class WorldSerializer {
public:
    WorldSerializer() = default;
    ~WorldSerializer() = default;

    // ─── Binary Serialization ──────────────────────────────────
    bool serialize_binary(const WorldData& world, const std::string& path);
    bool deserialize_binary(const std::string& path, WorldData& world);

    // Optimized spatial stores. Each file contains all records of its kind,
    // with an indexed table rather than one file per exterior cell.
    bool serialize_land_binary(const WorldData& world, const std::string& path);
    bool deserialize_land_binary(const std::string& path, WorldData& world);
    bool serialize_refs_binary(const WorldData& world, const std::string& path);
    bool deserialize_refs_binary(const std::string& path, WorldData& world);
    bool serialize_pathgrid_binary(const WorldData& world, const std::string& path);
    bool deserialize_pathgrid_binary(const std::string& path, WorldData& world);

    // ─── Constants ─────────────────────────────────────────────
    static constexpr uint32_t MAGIC = 0x4B414752;  // "KAGR"
    static constexpr uint32_t VERSION = 0x00040000; // 4.0: compact byte-oriented TES3 record store

public:
    // Hex helpers are public so tools can use the same lossless representation.
    static std::string bytes_to_hex(const std::vector<uint8_t>& data);
    static bool hex_to_bytes(const std::string& text, std::vector<uint8_t>& data);

private:
    // Binary helpers
    template<typename T>
    void write_value(std::ofstream& file, const T& value) {
        file.write(reinterpret_cast<const char*>(&value), sizeof(T));
    }
    
    template<typename T>
    void read_value(std::ifstream& file, T& value) {
        file.read(reinterpret_cast<char*>(&value), sizeof(T));
    }
    
    bool write_raw_records(std::ofstream& file, const WorldData& world);
    bool read_raw_records(std::ifstream& file, uint32_t count, WorldData& world);
};

} // namespace keening::tes3