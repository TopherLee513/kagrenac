#include <wraithguard/core/tes3_content.hpp>
#include <wraithguard/core/tes3_inventory.hpp>

#include <sunder/tes3_units.hpp>

#include <cmath>

namespace wraithguard::tes3 {

static std::string fold_id(std::string_view id) {
    std::string result(id);
    for (char& c : result) {
        if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    }
    return result;
}

static std::string base_reference_id(std::string_view id) {
    const auto separator = id.rfind('_');
    if (separator == std::string_view::npos || separator + 1 == id.size()) return {};
    for (char c : id.substr(separator + 1)) {
        if (c < '0' || c > '9') return {};
    }
    return fold_id(id.substr(0, separator));
}

Placement placement(const keening::tes3::CellReference& reference) {
    return {
        {reference.position.x, reference.position.y, reference.position.z},
        {reference.rotation.x, reference.rotation.y, reference.rotation.z},
        reference.has_scale ? reference.scale : 1.0f
    };
}

bool has_transition(const keening::tes3::CellReference& reference) {
    return reference.has_destination || !reference.destination_cell.empty()
        || reference.has_destination_grid;
}

std::string_view marker_model_path(keening::tes3::EditorMarkerPurpose purpose) noexcept {
    using Purpose = keening::tes3::EditorMarkerPurpose;
    switch (purpose) {
        case Purpose::Generic:
        case Purpose::X:
        case Purpose::Coc: return "meshes\\editormarker.nif";
        case Purpose::Door: return "meshes\\marker_arrow.nif";
        case Purpose::North: return "meshes\\marker_north.nif";
        case Purpose::Prison: return "meshes\\marker_prison.nif";
        case Purpose::Divine: return "meshes\\marker_divine.nif";
        case Purpose::Temple: return "meshes\\marker_temple.nif";
        case Purpose::Travel: return "meshes\\marker_travel.nif";
        case Purpose::None:
        case Purpose::Sound: return {};
    }
    return {};
}

std::pair<int, int> exterior_grid(const keening::tes3::Vector3& position) {
    return {static_cast<int>(std::floor(position.x / sunder::tes3_cell_size)),
            static_cast<int>(std::floor(position.y / sunder::tes3_cell_size))};
}

template <typename Record>
static void index_records(const std::vector<Record>& records,
                          std::unordered_map<std::string, const Record*>& index) {
    index.clear();
    index.reserve(records.size());
    for (const auto& record : records) index[fold_id(record.editor_id)] = &record;
}

template <typename Record>
static const Record* lookup_record(const std::unordered_map<std::string, const Record*>& index,
                                   std::string_view id) {
    if (const auto it = index.find(fold_id(id)); it != index.end()) return it->second;
    const auto base_id = base_reference_id(id);
    if (base_id.empty()) return nullptr;
    const auto it = index.find(base_id);
    return it == index.end() ? nullptr : it->second;
}

void ModelIndex::rebuild(const keening::tes3::WorldData& world) {
    m_indexed_world = nullptr;
    m_models.clear();
    m_actor_body_parts.clear();
    m_cells_by_grid.clear();
    m_cells_by_name.clear();
    auto add = [&](const auto& records) {
        // Maintain the streaming class priority, and newest-first ordering
        // within each class. Exact spelling remains preferable within a class.
        std::unordered_map<std::string, Entry> by_id;
        for (const auto& record : records) {
            if (record.editor_id.empty()) continue;
            auto& entry = by_id[fold_id(record.editor_id)];
            entry.exact_paths[record.editor_id] = record.model_path;
            entry.fallback = record.model_path;
        }
        m_models.merge(by_id);
    };
    add(world.statics);
    add(world.containers);
    add(world.doors);
    add(world.activators);
    add(world.lights);
    add(world.weapons);
    add(world.armors);
    add(world.clothings);
    add(world.books);
    add(world.alchemies);
    add(world.ingredients);
    add(world.misc_items);
    add(world.keys);
    add(world.apparatuses);
    add(world.repair_items);
    add(world.lockpicks);
    add(world.probes);
    add(world.body_parts);
    add(world.npcs);
    add(world.creatures);

    // Construction Set fallbacks for built-in location markers. A plugin's
    // own model path always wins over this portable default.
    constexpr std::pair<std::string_view, keening::tes3::EditorMarkerPurpose> marker_models[] = {
        {"Marker", keening::tes3::EditorMarkerPurpose::Generic},
        {"DoorMarker", keening::tes3::EditorMarkerPurpose::Door},
        {"XMarker", keening::tes3::EditorMarkerPurpose::X},
        {"COCMarker", keening::tes3::EditorMarkerPurpose::Coc},
        {"NorthMarker", keening::tes3::EditorMarkerPurpose::North},
        {"PrisonMarker", keening::tes3::EditorMarkerPurpose::Prison},
        {"DivineMarker", keening::tes3::EditorMarkerPurpose::Divine},
        {"TempleMarker", keening::tes3::EditorMarkerPurpose::Temple},
        {"TravelMarker", keening::tes3::EditorMarkerPurpose::Travel},
    };
    for (const auto& [id, purpose] : marker_models) {
        auto& entry = m_models[fold_id(id)];
        if (entry.fallback.empty()) {
            const auto path = marker_model_path(purpose);
            entry.exact_paths[std::string(id)] = std::string(path);
            entry.fallback = path;
        }
    }

    CharacterCatalog characters;
    characters.rebuild(world);
    ItemCatalog items;
    items.rebuild(world);
    for (const auto& npc : world.npcs) {
        std::vector<std::string> inventory_diagnostics;
        const auto inventory = build_actor_inventory(npc, items, inventory_diagnostics);
        const auto definition = actor_definition(npc);
        const auto loadout = plan_npc_loadout(definition, characters.find_class(npc.class_id),
                                              characters.find_race(npc.race_id), inventory,
                                              items, world.spells);
        auto parts = characters.npc_body_parts(npc.editor_id, &items,
                                               &loadout.equipped_item_ids);
        if (!parts.empty()) m_actor_body_parts[fold_id(npc.editor_id)] = std::move(parts);
    }

    m_cells_by_grid.reserve(world.cells.size());
    m_cells_by_name.reserve(world.cells.size());
    for (const auto& cell : world.cells) {
        if (cell.is_exterior()) m_cells_by_grid[cell.grid_key()] = &cell;
        m_cells_by_name[fold_id(cell.editor_id)] = &cell;
    }
    index_records(world.lights, m_lights);
    index_records(world.sounds, m_sounds);
    index_records(world.creatures, m_creatures);
    index_records(world.activators, m_activators);
    m_indexed_world = &world;
}

const keening::tes3::CellRecord* ModelIndex::find_cell(std::string_view id) const {
    if (!indexes_records()) return nullptr;
    if (const auto it = m_cells_by_grid.find(std::string(id)); it != m_cells_by_grid.end())
        return it->second;
    const auto it = m_cells_by_name.find(fold_id(id));
    return it == m_cells_by_name.end() ? nullptr : it->second;
}

const keening::tes3::LightRecord* ModelIndex::find_light(std::string_view id) const {
    return indexes_records() ? lookup_record(m_lights, id) : nullptr;
}

const keening::tes3::SoundRecord* ModelIndex::find_sound(std::string_view id) const {
    return indexes_records() ? lookup_record(m_sounds, id) : nullptr;
}

const keening::tes3::CreatureRecord* ModelIndex::find_creature(std::string_view id) const {
    return indexes_records() ? lookup_record(m_creatures, id) : nullptr;
}

const keening::tes3::ActivatorRecord* ModelIndex::find_activator(std::string_view id) const {
    return indexes_records() ? lookup_record(m_activators, id) : nullptr;
}

std::string ModelIndex::model_path(std::string_view object_id) const {
    auto entry = m_models.find(fold_id(object_id));
    if (entry == m_models.end()) {
        const auto base_id = base_reference_id(object_id);
        if (!base_id.empty()) entry = m_models.find(base_id);
    }
    if (entry == m_models.end()) return {};
    const auto exact = entry->second.exact_paths.find(std::string(object_id));
    return exact == entry->second.exact_paths.end() ? entry->second.fallback : exact->second;
}

std::vector<ActorBodyPart> ModelIndex::actor_body_parts(std::string_view object_id) const {
    auto entry = m_actor_body_parts.find(fold_id(object_id));
    if (entry == m_actor_body_parts.end()) {
        const auto base_id = base_reference_id(object_id);
        if (!base_id.empty()) entry = m_actor_body_parts.find(base_id);
    }
    return entry == m_actor_body_parts.end() ? std::vector<ActorBodyPart>{} : entry->second;
}

PreparedModel ModelIndex::prepare(const sunder::AssetResolver& resolver,
                                  const keening::tes3::CellReference& reference) const {
    const auto path = model_path(reference.object_id);
    if (!path.empty()) return prepare_model(resolver, path);
    PreparedModel result;
    result.diagnostics.push_back({ContentIssue::MissingRecord, reference.object_id,
                                  "No model-bearing TES3 definition matches the cell reference"});
    return result;
}

const keening::tes3::CellRecord* find_cell(const keening::tes3::WorldData& world,
                                          std::string_view id) {
    for (auto it = world.cells.rbegin(); it != world.cells.rend(); ++it) {
        if (it->is_exterior() && it->grid_key() == id) return &*it;
    }
    const auto key = fold_id(id);
    for (auto it = world.cells.rbegin(); it != world.cells.rend(); ++it) {
        if (fold_id(it->editor_id) == key) return &*it;
    }
    return nullptr;
}

template <typename Record>
static const Record* find_record(const std::vector<Record>& records, std::string_view id) {
    auto key = fold_id(id);
    for (auto it = records.rbegin(); it != records.rend(); ++it) {
        if (fold_id(it->editor_id) == key) return &*it;
    }
    key = base_reference_id(id);
    if (!key.empty()) {
        for (auto it = records.rbegin(); it != records.rend(); ++it) {
            if (fold_id(it->editor_id) == key) return &*it;
        }
    }
    return nullptr;
}

const keening::tes3::LightRecord* find_light(const keening::tes3::WorldData& world,
                                            std::string_view id) {
    return find_record(world.lights, id);
}

const keening::tes3::SoundRecord* find_sound(const keening::tes3::WorldData& world,
                                            std::string_view id) {
    return find_record(world.sounds, id);
}

CellContent resolve_cell_content(const keening::tes3::WorldData& world,
                                const ModelIndex& model_index,
                                const keening::tes3::CellRecord& cell) {
    if (model_index.indexes_records() && !model_index.indexes_world(world)) {
        ModelIndex matching_index;
        matching_index.rebuild(world);
        return resolve_cell_content(world, matching_index, cell);
    }
    CellContent result;
    result.cell_editor_id = cell.editor_id;
    result.is_interior = cell.is_interior;
    result.grid_x = cell.grid_x;
    result.grid_y = cell.grid_y;
    result.references.reserve(cell.references.size());
    for (const auto& reference : cell.references) {
        if (reference.deleted) continue;
        CellReferenceContent content;
        content.reference = reference;
        content.object_placement = placement(reference);
        content.model_path = model_index.model_path(reference.object_id);
        content.marker_purpose = keening::tes3::editor_marker_purpose(reference.object_id);
        content.editor_marker = content.marker_purpose != keening::tes3::EditorMarkerPurpose::None;
        content.actor_body_parts = model_index.actor_body_parts(reference.object_id);
        const auto* creature = model_index.indexes_records()
            ? model_index.find_creature(reference.object_id)
            : find_record(world.creatures, reference.object_id);
        if (creature && creature->has_scale) content.model_scale = creature->scale;
        const auto* light = model_index.indexes_records()
            ? model_index.find_light(reference.object_id)
            : find_light(world, reference.object_id);
        content.has_transition = wraithguard::tes3::has_transition(reference);
        std::string_view sound_id = reference.sound_id;
        SoundTrigger trigger = SoundTrigger::Reference;
        if (sound_id.empty() && light) {
            sound_id = light->sound_id;
            trigger = SoundTrigger::Light;
        }
        if (sound_id.empty() && !light) {
            const auto* activator = model_index.indexes_records()
                ? model_index.find_activator(reference.object_id)
                : find_record(world.activators, reference.object_id);
            if (activator) {
                sound_id = activator->sound_id;
                trigger = SoundTrigger::Activator;
            }
        }
        if (light) content.light = *light;
        if (!sound_id.empty()) {
            const auto* sound = model_index.indexes_records()
                ? model_index.find_sound(sound_id)
                : find_sound(world, sound_id);
            if (sound) {
                content.sound = SoundIntent{
                    sound->editor_id,
                    sound->sound_path,
                    trigger,
                    sound->min_distance,
                    sound->max_distance,
                    sound->volume
                };
            }
        }
        result.references.push_back(std::move(content));
    }
    return result;
}

} // namespace wraithguard::tes3
