#pragma once

#include <wraithguard/core/model_assets.hpp>
#include <keening/tes3/world_data.hpp>

#include <unordered_map>

namespace wraithguard::tes3 {

/** Source-space placement. Rotation stores the original TES3 Euler angles in radians. */
struct Placement {
    keening::tes3::Vector3 position;
    keening::tes3::Vector3 rotation;
    float scale;
};

Placement placement(const keening::tes3::CellReference& reference);
bool has_transition(const keening::tes3::CellReference& reference);
std::pair<int, int> exterior_grid(const keening::tes3::Vector3& position);

/**
 * Owns an index of effective TES3 model paths derived from Keening records.
 * Rebuild after changing the world. Concurrent const queries are safe.
 */
class ModelIndex {
public:
    void rebuild(const keening::tes3::WorldData& world);
    std::string model_path(std::string_view object_id) const;

    /** Resolve a cell reference to a decoded model and its Sunder dependencies. */
    PreparedModel prepare(const sunder::AssetResolver& resolver,
                          const keening::tes3::CellReference& reference) const;

private:
    struct Entry {
        std::unordered_map<std::string, std::string> exact_paths;
        std::string fallback;
    };
    std::unordered_map<std::string, Entry> m_models;
};

/** Borrowed results remain valid while the corresponding world vectors stay unchanged. */
const keening::tes3::CellRecord* find_cell(const keening::tes3::WorldData& world,
                                          std::string_view id);
const keening::tes3::LightRecord* find_light(const keening::tes3::WorldData& world,
                                            std::string_view id);
const keening::tes3::SoundRecord* find_sound(const keening::tes3::WorldData& world,
                                            std::string_view id);

} // namespace wraithguard::tes3
