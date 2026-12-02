#include <wraithguard/core/tes3_content.hpp>

#include <sunder/world_scale.hpp>

#include <cmath>

namespace wraithguard::tes3 {

static std::string fold_id(std::string_view id) {
    std::string result(id);
    for (char& c : result) {
        if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    }
    return result;
}

Placement placement(const keening::tes3::CellReference& reference) {
    return {reference.position, reference.rotation, reference.has_scale ? reference.scale : 1.0f};
}

bool has_transition(const keening::tes3::CellReference& reference) {
    return reference.has_destination || !reference.destination_cell.empty()
        || reference.has_destination_grid;
}

std::pair<int, int> exterior_grid(const keening::tes3::Vector3& position) {
    return {static_cast<int>(std::floor(position.x / sunder::tes3_cell_size)),
            static_cast<int>(std::floor(position.y / sunder::tes3_cell_size))};
}

void ModelIndex::rebuild(const keening::tes3::WorldData& world) {
    m_models.clear();
    auto add = [&](const auto& records) {
        // Maintain the streaming class priority, and newest-first ordering
        // within each class. Exact spelling remains preferable within a class.
        std::unordered_map<std::string, Entry> by_id;
        for (const auto& record : records) {
            if (record.editor_id.empty() || record.model_path.empty()) continue;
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
}

std::string ModelIndex::model_path(std::string_view object_id) const {
    const auto entry = m_models.find(fold_id(object_id));
    if (entry == m_models.end()) return {};
    const auto exact = entry->second.exact_paths.find(std::string(object_id));
    return exact == entry->second.exact_paths.end() ? entry->second.fallback : exact->second;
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
        if (it->editor_id == id || (it->is_exterior() && it->grid_key() == id)) return &*it;
    }
    const auto key = fold_id(id);
    for (auto it = world.cells.rbegin(); it != world.cells.rend(); ++it) {
        if (fold_id(it->editor_id) == key) return &*it;
    }
    return nullptr;
}

template <typename Record>
static const Record* find_record(const std::vector<Record>& records, std::string_view id) {
    const auto key = fold_id(id);
    for (auto it = records.rbegin(); it != records.rend(); ++it) {
        if (fold_id(it->editor_id) == key) return &*it;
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

} // namespace wraithguard::tes3
