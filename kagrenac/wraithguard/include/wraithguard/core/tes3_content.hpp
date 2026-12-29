#pragma once

#include <wraithguard/core/model_assets.hpp>
#include <wraithguard/core/tes3_actor.hpp>
#include <wraithguard/core/types.hpp>
#include <keening/tes3/world_data.hpp>

#include <unordered_map>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include <optional>

namespace wraithguard::tes3 {

/** Source-space placement. Rotation stores the original TES3 Euler angles in radians. */
struct Placement {
    types::Vector3 translation;
    types::EulerAngles rotation;
    float scale;
};

enum class SoundTrigger : uint8_t { Reference, Light, Activator };

/** Portable sound playback intent selected from a reference or its base record. */
struct SoundIntent {
    std::string sound_id;
    std::string asset_path;
    SoundTrigger trigger = SoundTrigger::Reference;
    uint32_t min_distance = 0;
    uint32_t max_distance = 0;
    float volume = 1.0f;
};

/**
 * Owning portable interpretation of one placed object in a TES3 cell.
 * The copied Keening records and strings remain valid independently of the
 * source WorldData. `model_path` is the requested mesh; when empty the target
 * adapter should use the engine-neutral missing-mesh fallback.
 */
struct CellReferenceContent {
    keening::tes3::CellReference reference;
    Placement object_placement;
    std::string model_path;
    keening::tes3::EditorMarkerPurpose marker_purpose = keening::tes3::EditorMarkerPurpose::None;
    bool editor_marker = false;
    std::vector<ActorBodyPart> actor_body_parts;
    float model_scale = 1.0f;
    std::optional<keening::tes3::LightRecord> light;
    std::optional<SoundIntent> sound;
    bool has_transition = false;
};

inline constexpr std::string_view kMissingMeshFallbackPath = "meshes\\marker_error.nif";

/** Owning cell content snapshot; safe to retain after the source world changes. */
struct CellContent {
    std::string cell_editor_id;
    bool is_interior = true;
    int32_t grid_x = 0;
    int32_t grid_y = 0;
    std::vector<CellReferenceContent> references;
};

Placement placement(const keening::tes3::CellReference& reference);
bool has_transition(const keening::tes3::CellReference& reference);
std::string_view marker_model_path(keening::tes3::EditorMarkerPurpose purpose) noexcept;
std::pair<int, int> exterior_grid(const keening::tes3::Vector3& position);

/**
 * Owns an index of effective TES3 model paths derived from Keening records.
 * Rebuild after changing the world. Concurrent const queries are safe.
 */
class ModelIndex {
public:
    void rebuild(const keening::tes3::WorldData& world);
    std::string model_path(std::string_view object_id) const;
    std::vector<ActorBodyPart> actor_body_parts(std::string_view object_id) const;

    /** Resolve a cell reference to a decoded model and its Sunder dependencies. */
    PreparedModel prepare(const sunder::AssetResolver& resolver,
                          const keening::tes3::CellReference& reference) const;

    /**
     * True after rebuild(). Cell and record lookups then borrow pointers from
     * that world and stay valid until its vectors are modified or rebuilt.
     */
    bool indexes_records() const noexcept { return m_indexed_world != nullptr; }
    bool indexes_world(const keening::tes3::WorldData& world) const noexcept {
        return m_indexed_world == &world;
    }
    const keening::tes3::CellRecord* find_cell(std::string_view id) const;
    const keening::tes3::LightRecord* find_light(std::string_view id) const;
    const keening::tes3::SoundRecord* find_sound(std::string_view id) const;
    const keening::tes3::CreatureRecord* find_creature(std::string_view id) const;
    const keening::tes3::ActivatorRecord* find_activator(std::string_view id) const;

private:
    struct Entry {
        std::unordered_map<std::string, std::string> exact_paths;
        std::string fallback;
    };
    std::unordered_map<std::string, Entry> m_models;
    std::unordered_map<std::string, std::vector<ActorBodyPart>> m_actor_body_parts;
    std::unordered_map<std::string, const keening::tes3::CellRecord*> m_cells_by_grid;
    std::unordered_map<std::string, const keening::tes3::CellRecord*> m_cells_by_name;
    std::unordered_map<std::string, const keening::tes3::LightRecord*> m_lights;
    std::unordered_map<std::string, const keening::tes3::SoundRecord*> m_sounds;
    std::unordered_map<std::string, const keening::tes3::CreatureRecord*> m_creatures;
    std::unordered_map<std::string, const keening::tes3::ActivatorRecord*> m_activators;
    const keening::tes3::WorldData* m_indexed_world = nullptr;
};

/** Borrowed results remain valid while the corresponding world vectors stay unchanged. */
const keening::tes3::CellRecord* find_cell(const keening::tes3::WorldData& world,
                                          std::string_view id);
const keening::tes3::LightRecord* find_light(const keening::tes3::WorldData& world,
                                            std::string_view id);
const keening::tes3::SoundRecord* find_sound(const keening::tes3::WorldData& world,
                                            std::string_view id);

/** Resolve record-to-model/light/sound associations without creating engine objects.
 * The returned content owns its cell/reference/light/sound data and can outlive
 * the source world. Rebuild an index after modifying its world; a supplied index
 * for another world is ignored.
 */
CellContent resolve_cell_content(const keening::tes3::WorldData& world,
                                 const ModelIndex& model_index,
                                 const keening::tes3::CellRecord& cell);

} // namespace wraithguard::tes3
