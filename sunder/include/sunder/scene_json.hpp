#pragma once

/**
 * @file sunder/include/sunder/scene_json.hpp
 * @brief JSON serialization for Sunder scene and asset data.
 */

#include "sunder/scene.hpp"
#include <string>
#include <vector>
#include <cstdint>
#include <nlohmann/json.hpp>

namespace sunder::scene {

nlohmann::json to_json(const Scene& scene);
bool from_json(const nlohmann::json& json, Scene& scene, std::string& error);
bool load_json_file(const std::string& path, Scene& scene, std::string& error);

} // namespace sunder::scene
