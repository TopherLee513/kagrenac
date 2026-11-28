/**
 * @file keening/include/keening/core/record_api.hpp
 * @brief record api.
 */

// keening/include/keening/core/record_api.hpp
#pragma once

#include "keening/core/esm_reader.hpp"
#include "keening/tes3/record_serializer.hpp"
#include "keening/core/game_reader.hpp"
#include <nlohmann/json.hpp>

namespace keening {

/**
 * High-level API for returning JSON objects
 * Used by CLI, GDExtension, and external tools
 * Supports all game versions via GameAwareReader
 */
class RecordAPI {
public:
    /**
     * Load plugin and return record as JSON
     * @param path Plugin file path
     * @param type Record type (e.g., "LAND", "NPC_")
     * @param index Record index (0-based)
     * @return JSON object or null
     */
    static json get_record(const std::string& path, 
                          const std::string& type, 
                          size_t index = 0);
    
    /**
     * Load plugin and return all records of a type as JSON array
     * @param path Plugin file path
     * @param type Record type
     * @return JSON array of records
     */
    static json get_records_by_type(const std::string& path, 
                                   const std::string& type);
    
    /**
     * Load plugin and return all records as JSON
     * @param path Plugin file path
     * @return JSON object with all record types
     */
    static json get_all_records(const std::string& path);
    
    /**
     * Load plugin and return header info as JSON
     * @param path Plugin file path
     * @return JSON object with header data
     */
    static json get_header(const std::string& path);
    
    /**
     * Get type counts as JSON
     * @param path Plugin file path
     * @return JSON object with counts by type
     */
    static json get_type_counts(const std::string& path);
};

} // namespace keening