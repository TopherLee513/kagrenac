/**
 * @file kagrenac/kagrenac-gx/include/godowind/kagrenac_bridge.hpp
 * @brief Public API for the Godowind component.
 */

// kagrenac/kagrenac-gx/include/godowind/kagrenac_bridge.hpp
#pragma once

#include <keening/esm_reader.hpp>
#include <keening/tes3/world_data.hpp>

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>

#include <set>
#include <string>
#include <unordered_map>
#include <vector>

namespace godowind {

// Helper functions for converting between C++ and Godot types
godot::Array masters_to_array(const keening::HEDRData& h);
godot::Dictionary hedr_to_dict(const keening::HEDRData& h, bool is_master,
                               const std::string& plugin_name,
                               const std::string& path);
godot::Dictionary type_counts_to_dict(const std::unordered_map<std::string, size_t>& counts);
std::set<std::string> packed_types_to_set(const godot::PackedStringArray& types);

// Record conversion functions
godot::Dictionary record_to_dict(const keening::ESMRecord& rec);
godot::Array records_to_array(const std::vector<keening::ESMRecord>& recs);

// Initialize the bridge
void initialize_kagrenac_bridge();

} // namespace godowind
