/**
 * @file keening/include/keening/core/records_api.hpp
 * @brief records api.
 */

// keening/include/keening/core/records_api.hpp
// Consistent record surface for CLI + external apps.
#pragma once

#include <map>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

namespace keening {

struct RecordCounts {
    std::map<std::string, std::size_t> by_type; // "LAND" → N
};

/** show-records */
RecordCounts show_records(const std::string& plugin_path);

/** show-record TYPE → short listing JSON array */
nlohmann::json show_record(const std::string& plugin_path, const std::string& type);

/** get-record TYPE → structured array */
nlohmann::json get_record(const std::string& plugin_path, const std::string& type);

/** save-record TYPE → write json file; returns path written */
bool save_record(const std::string& plugin_path, const std::string& type,
                 const std::string& output_json_path);

/** save-all-records → directory of TYPE.json */
bool save_all_records(const std::string& plugin_path, const std::string& output_dir);

/** get-all-records → { "LAND": [...], "CELL": [...], ... } */
nlohmann::json get_all_records(const std::string& plugin_path);

} // namespace keening
