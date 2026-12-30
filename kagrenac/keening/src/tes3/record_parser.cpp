/**
 * @file keening/src/tes3/record_parser.cpp
 * @brief record parser.
 */

// keening/src/tes3/record_parser.cpp — TES3 helpers, parse_all, indexes
#include "keening/tes3/record_parser.hpp"
#include "keening/tes3/record_registry.hpp"
#include "keening/core/esm_writer.hpp"
#include <algorithm>
#include <cctype>
#include <cstring>
#include <iostream>
#include <iterator>
#include <map>
#include <unordered_map>
#include <vector>
#include <filesystem>

namespace fs = std::filesystem;

namespace keening::tes3 {

// ─── Helpers ────────────────────────────────────────────────────────────────

std::string RecordParser::read_string(const SubRecord* sub) {
    if (!sub) return {};
    return sub->as_string();
}

Vector3 RecordParser::read_vector3(const SubRecord* sub, size_t offset) {
    Vector3 v{};
    if (!sub || sub->data.size() < offset + 12) return v;
    std::memcpy(&v.x, sub->data.data() + offset, 4);
    std::memcpy(&v.y, sub->data.data() + offset + 4, 4);
    std::memcpy(&v.z, sub->data.data() + offset + 8, 4);
    return v;
}

float RecordParser::read_float(const SubRecord* sub, size_t offset) {
    return read_value<float>(sub, offset);
}

int32_t RecordParser::read_int32(const SubRecord* sub, size_t offset) {
    return read_value<int32_t>(sub, offset);
}

uint32_t RecordParser::read_uint32(const SubRecord* sub, size_t offset) {
    return read_value<uint32_t>(sub, offset);
}

uint16_t RecordParser::read_uint16(const SubRecord* sub, size_t offset) {
    return read_value<uint16_t>(sub, offset);
}

int16_t RecordParser::read_int16(const SubRecord* sub, size_t offset) {
    return read_value<int16_t>(sub, offset);
}

uint8_t RecordParser::read_uint8(const SubRecord* sub, size_t offset) {
    return read_value<uint8_t>(sub, offset);
}

template<typename T>
T RecordParser::read_value(const SubRecord* sub, size_t offset) {
    if (!sub || sub->data.size() < offset + sizeof(T)) return T{};
    T val{};
    std::memcpy(&val, sub->data.data() + offset, sizeof(T));
    return val;
}

template int32_t RecordParser::read_value<int32_t>(const SubRecord*, size_t);
template uint32_t RecordParser::read_value<uint32_t>(const SubRecord*, size_t);
template uint16_t RecordParser::read_value<uint16_t>(const SubRecord*, size_t);
template int16_t RecordParser::read_value<int16_t>(const SubRecord*, size_t);
template uint8_t RecordParser::read_value<uint8_t>(const SubRecord*, size_t);
template float RecordParser::read_value<float>(const SubRecord*, size_t);

// ─── parse_all (registry single-pass) ───────────────────────────────────────

bool RecordParser::parse_all(const std::string& plugin_path, WorldData& world) {
    ESMReader reader;
    if (!reader.load(plugin_path)) {
        return false;
    }
    return parse_all(reader, world);
}

bool RecordParser::parse_all(const ESMReader& reader, WorldData& world) {
    world = WorldData{};
    return parse_layer(reader, world);
}

bool RecordParser::parse_load_order(const std::vector<std::string>& plugin_paths,
                                    WorldData& world, std::string* error) {
    world = WorldData{};
    if (plugin_paths.empty()) {
        if (error) *error = "TES3 load order is empty";
        return false;
    }
    for (const auto& path : plugin_paths) {
        ESMReader reader;
        if (!reader.load(path)) {
            if (error) *error = path + ": " + reader.last_error();
            return false;
        }
        if (reader.format() != EsmFormat::TES3) {
            if (error) *error = path + ": expected a TES3 plugin";
            return false;
        }
        if (!parse_layer(reader, world, false)) {
            if (error) *error = path + ": TES3 semantic record parsing failed";
            return false;
        }
    }
    build_indexes(world);
    if (error) error->clear();
    return true;
}

bool RecordParser::save_load_order(const WorldData& world, const std::string& output_dir,
                                  std::string* error) const {
    namespace fs = std::filesystem;
    if (world.plugin_layers.empty()) {
        if (error) *error = "world has no retained TES3 plugin layers";
        return false;
    }
    std::error_code ec;
    fs::create_directories(output_dir, ec);
    if (ec) {
        if (error) *error = "cannot create output directory: " + ec.message();
        return false;
    }
    for (const auto& layer : world.plugin_layers) {
        if (layer.first_record > world.raw_records.size()
            || layer.record_count > world.raw_records.size() - layer.first_record) {
            if (error) *error = "invalid retained record range for plugin: " + layer.name;
            return false;
        }
        const auto begin = world.raw_records.begin() + static_cast<std::ptrdiff_t>(layer.first_record);
        const auto end = begin + static_cast<std::ptrdiff_t>(layer.record_count);
        std::vector<ESMRecord> records(begin, end);
        const std::string filename = fs::path(layer.path).filename().string();
        std::string writer_error;
        if (!ESMWriter::write_tes3((fs::path(output_dir) / filename).string(),
                                   layer.header_record, records, writer_error, true)) {
            if (error) *error = filename + ": " + writer_error;
            return false;
        }
    }
    if (error) error->clear();
    return true;
}

static std::string plugin_key(const std::string& name) {
    std::string key = fs::path(name).filename().string();
    for (char& c : key) {
        if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    }
    return key;
}

static std::string cell_key(const CellRecord& cell) {
    if (cell.is_exterior()) return "#" + cell.grid_key();
    std::string key = cell.editor_id;
    for (char& c : key) {
        if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    }
    return ":" + key;
}

static void apply_cell_reference(CellRecord& cell, CellReference reference) {
    const auto existing = std::find_if(cell.references.begin(), cell.references.end(),
        [&](const CellReference& candidate) {
            return (candidate.refr_index & 0xffffffu) == (reference.refr_index & 0xffffffu)
                && candidate.source_plugin == reference.source_plugin;
        });
    if (existing == cell.references.end()) {
        if (!reference.deleted) cell.references.push_back(std::move(reference));
    } else if (reference.deleted) {
        cell.references.erase(existing);
    } else {
        *existing = std::move(reference);
    }
}

static void merge_layer_cells(WorldData& world, size_t first, const ESMReader& reader) {
    std::unordered_map<std::string, size_t> cells;
    std::map<std::pair<std::string, uint32_t>, size_t> relocated;
    const auto reference_key = [](const CellReference& reference) {
        return std::pair{reference.source_plugin, reference.refr_index & 0xffffffu};
    };
    for (size_t i = 0; i < first; ++i) {
        cells[cell_key(world.cells[i])] = i;
        for (const auto& reference : world.cells[i].references) {
            if (reference.moved_to_grid) relocated[reference_key(reference)] = i;
        }
    }
    std::vector<std::string> masters;
    for (const auto& sub : reader.get_header_record().subrecords) {
        if (sub.type == "MAST") masters.push_back(plugin_key(sub.as_string()));
    }
    const auto plugin = plugin_key(reader.get_file_path());
    std::vector<CellRecord> layer(std::make_move_iterator(world.cells.begin() + first),
                                  std::make_move_iterator(world.cells.end()));
    world.cells.resize(first);
    for (auto& cell : layer) {
        auto references = std::move(cell.references);
        cell.references.clear();
        const auto [entry, inserted] = cells.try_emplace(cell_key(cell), world.cells.size());
        if (inserted) {
            world.cells.push_back(std::move(cell));
        } else {
            auto& previous = world.cells[entry->second];
            if (!cell.has_ambient) {
                cell.has_ambient = previous.has_ambient;
                cell.ambient_color = previous.ambient_color;
                cell.sunlight_color = previous.sunlight_color;
                cell.fog_color = previous.fog_color;
                cell.fog_density = previous.fog_density;
            }
            if (!cell.has_water_height) {
                cell.has_water_height = previous.has_water_height;
                cell.water_height = previous.water_height;
            }
            if (cell.region.empty()) cell.region = previous.region;
            cell.references = std::move(previous.references);
            previous = std::move(cell);
        }
        const size_t source_cell = entry->second;
        for (auto& reference : references) {
            const size_t parent = reference.master_index;
            reference.source_plugin = parent > 0 && parent <= masters.size()
                ? masters[parent - 1] : plugin;
            size_t current_cell = source_cell;
            const auto key = reference_key(reference);
            if (const auto location = relocated.find(key); location != relocated.end()) {
                current_cell = location->second;
                if (!reference.moved_to_grid && !reference.deleted) {
                    const auto& current = world.cells[current_cell];
                    reference.moved_to_grid = {current.grid_x, current.grid_y};
                    apply_cell_reference(world.cells[current_cell], std::move(reference));
                    continue;
                }
                relocated.erase(location);
            }
            if (reference.moved_to_grid && !reference.deleted) {
                auto deletion = reference;
                deletion.deleted = true;
                apply_cell_reference(world.cells[current_cell], std::move(deletion));

                CellRecord target;
                target.is_interior = false;
                target.grid_x = reference.moved_to_grid->first;
                target.grid_y = reference.moved_to_grid->second;
                target.editor_id = target.grid_key();
                const auto [destination, created] = cells.try_emplace(cell_key(target), world.cells.size());
                if (created) world.cells.push_back(std::move(target));
                current_cell = destination->second;
                relocated[key] = current_cell;
            }
            apply_cell_reference(world.cells[current_cell], std::move(reference));
        }
    }
}

bool RecordParser::parse_layer(const ESMReader& reader, WorldData& world, bool rebuild_indexes) {
    // Retain the raw plugin records and merge the semantic CELL view.
    if (world.raw_header_record.type.empty()) {
        world.raw_header_record = reader.get_header_record();
        world.header = reader.get_hedr();
    }
    WorldData::PluginLayer layer;
    layer.path = reader.get_file_path();
    layer.name = reader.get_plugin_name();
    layer.header_record = reader.get_header_record();
    layer.header = reader.get_hedr();
    layer.first_record = world.raw_records.size();
    layer.record_count = reader.get_records().size();
    world.raw_records.insert(world.raw_records.end(), reader.get_records().begin(), reader.get_records().end());
    world.plugin_layers.push_back(std::move(layer));
    last_dial_type = -1;
    last_dial_topic_id.clear();
    ParseContext ctx{world, *this};
    const size_t first_cell = world.cells.size();
    const bool ok = tes3_record_registry().dispatch_all(reader.get_records(), ctx);
    merge_layer_cells(world, first_cell, reader);
    if (rebuild_indexes) build_indexes(world);
    world.total_objects = world.statics.size() + world.containers.size() +
                          world.doors.size() + world.activators.size() + world.lights.size();
    world.total_items = world.weapons.size() + world.armors.size() + world.clothings.size() +
                        world.books.size() + world.alchemies.size() + world.ingredients.size() +
                        world.misc_items.size() + world.keys.size();
    world.total_characters = world.npcs.size() + world.creatures.size();
    world.total_records = world.raw_records.size();
    return ok;
}

// ─── Indexes ────────────────────────────────────────────────────────────────

void RecordParser::build_indexes(WorldData& world) {
    world.lands_by_grid.clear();
    world.cells_by_name.clear();
    world.statics_by_id.clear();
    world.npcs_by_id.clear();
    world.weapons_by_id.clear();
    world.armors_by_id.clear();
    world.creatures_by_id.clear();
    world.containers_by_id.clear();
    world.doors_by_id.clear();
    world.scripts_by_id.clear();

    // These tables are lookup-only indexes. Reserve the final effective
    // record counts before insertion to avoid repeated bucket reallocations
    // and rehashing on large Morrowind load orders.
    world.lands_by_grid.reserve(world.lands.size());
    world.cells_by_name.reserve(world.cells.size());
    world.statics_by_id.reserve(world.statics.size());
    world.npcs_by_id.reserve(world.npcs.size());
    world.weapons_by_id.reserve(world.weapons.size());
    world.armors_by_id.reserve(world.armors.size());
    world.creatures_by_id.reserve(world.creatures.size());
    world.containers_by_id.reserve(world.containers.size());
    world.doors_by_id.reserve(world.doors.size());
    world.scripts_by_id.reserve(world.scripts.size());

    const auto folded_id = [](std::string value) {
        std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        });
        return value;
    };
    for (auto& dialogue : world.dialogues) {
        dialogue.info_ids.clear();
        dialogue.info_indices.clear();
    }
    for (auto& quest : world.quests) {
        quest.journal_indices.clear();
        quest.journals.clear();
    }
    std::unordered_map<std::string, size_t> dialogue_by_id;
    std::unordered_map<std::string, size_t> quest_by_id;
    dialogue_by_id.reserve(world.dialogues.size());
    quest_by_id.reserve(world.quests.size());
    for (size_t i = 0; i < world.dialogues.size(); ++i)
        dialogue_by_id[folded_id(world.dialogues[i].editor_id)] = i;
    for (size_t i = 0; i < world.quests.size(); ++i)
        quest_by_id[folded_id(world.quests[i].editor_id)] = i;
    for (size_t i = 0; i < world.dialogue_infos.size(); ++i) {
        const auto found = dialogue_by_id.find(folded_id(world.dialogue_infos[i].topic_id));
        if (found != dialogue_by_id.end()) {
            auto& dialogue = world.dialogues[found->second];
            dialogue.info_ids.push_back(world.dialogue_infos[i].info_id);
            dialogue.info_indices.push_back(i);
        }
    }
    for (size_t i = 0; i < world.journals.size(); ++i) {
        const auto found = quest_by_id.find(folded_id(world.journals[i].quest_name));
        if (found == quest_by_id.end()) continue;
        auto& quest = world.quests[found->second];
        quest.journal_indices.push_back(i);
        quest.journals.push_back(world.journals[i]);
    }

    for (auto& land : world.lands)
        world.lands_by_grid[land.grid_key()] = &land;
    for (auto& cell : world.cells)
        world.cells_by_name[cell.editor_id] = &cell;
    for (auto& s : world.statics)
        world.statics_by_id[s.editor_id] = &s;
    for (auto& n : world.npcs)
        world.npcs_by_id[n.editor_id] = &n;
    for (auto& w : world.weapons)
        world.weapons_by_id[w.editor_id] = &w;
    for (auto& a : world.armors)
        world.armors_by_id[a.editor_id] = &a;
    for (auto& c : world.creatures)
        world.creatures_by_id[c.editor_id] = &c;
    for (auto& c : world.containers)
        world.containers_by_id[c.editor_id] = &c;
    for (auto& d : world.doors)
        world.doors_by_id[d.editor_id] = &d;
    for (auto& s : world.scripts)
        world.scripts_by_id[s.editor_id] = &s;
}

// ─── LTEX Atlas ─────────────────────────────────────────────────────────────

LtexAtlas RecordParser::generate_ltex_atlas(
    const std::vector<LtexRecord>& ltex_records,
    const std::string& output_dir,
    int max_atlas_size,
    std::function<void(float, const std::string&)> progress) {
    
    LtexAtlas atlas;
    atlas.name = "terrain_atlas";
    atlas.width = 0;
    atlas.height = 0;
    atlas.output_path = fs::path(output_dir) / "terrain_atlas.png";
    
    if (progress) progress(0.0f, "Building LTEX atlas...");
    
    // Sort by index
    std::vector<const LtexRecord*> sorted;
    for (const auto& ltex : ltex_records) {
        sorted.push_back(&ltex);
    }
    std::sort(sorted.begin(), sorted.end(), 
        [](const LtexRecord* a, const LtexRecord* b) {
            return a->index < b->index;
        });
    
    // Simple packing algorithm - place textures in a grid
    // For a real implementation, use a proper bin packing algorithm
    int entries_per_row = 8; // Square root of max textures
    int texture_size = 256;  // Assume 256x256 textures
    
    for (size_t i = 0; i < sorted.size(); ++i) {
        const auto* ltex = sorted[i];
        LtexAtlasEntry entry;
        entry.ltex_id = ltex->editor_id;
        entry.texture_path = ltex->texture_path;
        entry.index = ltex->index;
        
        // Calculate position in atlas
        int row = static_cast<int>(i / entries_per_row);
        int col = static_cast<int>(i % entries_per_row);
        entry.atlas_x = col * texture_size;
        entry.atlas_y = row * texture_size;
        entry.atlas_width = texture_size;
        entry.atlas_height = texture_size;
        
        atlas.entries.push_back(entry);
        
        if (progress) {
            float p = static_cast<float>(i) / sorted.size() * 0.8f + 0.1f;
            progress(p, "Processing " + ltex->editor_id);
        }
    }
    
    // Calculate atlas size
    int rows = (static_cast<int>(sorted.size()) + entries_per_row - 1) / entries_per_row;
    atlas.width = entries_per_row * texture_size;
    atlas.height = rows * texture_size;
    
    if (atlas.width > max_atlas_size) {
        atlas.width = max_atlas_size;
        // Recalculate with larger grid
        entries_per_row = max_atlas_size / texture_size;
        atlas.height = ((static_cast<int>(sorted.size()) + entries_per_row - 1) / entries_per_row) * texture_size;
    }
    
    if (progress) progress(0.95f, "Atlas generated: " + std::to_string(atlas.width) + "x" + std::to_string(atlas.height));
    
    // Atlas metadata remains an in-memory semantic structure. JSON is reserved
    // for settings/configuration; no per-plugin record JSON is emitted.
    
    if (progress) progress(1.0f, "LTEX atlas complete");
    
    return atlas;
}

} // namespace keening::tes3
