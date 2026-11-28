/**
 * @file keening/src/tes3/record_parser.cpp
 * @brief record parser.
 */

// keening/src/tes3/record_parser.cpp — TES3 helpers, parse_all, indexes
#include "keening/tes3/record_parser.hpp"
#include "keening/tes3/record_registry.hpp"
#include <algorithm>
#include <cstring>
#include <iostream>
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
    world.raw_header_record = reader.get_header_record();
    world.raw_records = reader.get_records();
    world.header = reader.get_hedr();
    last_dial_type = -1;
    ParseContext ctx{world, *this};
    bool ok = tes3_record_registry().dispatch_all(reader.get_records(), ctx);

    build_indexes(world);

    world.total_objects = world.statics.size() + world.containers.size() +
                          world.doors.size() + world.activators.size() + world.lights.size();
    world.total_items = world.weapons.size() + world.armors.size() + world.clothings.size() +
                        world.books.size() + world.alchemies.size() + world.ingredients.size() +
                        world.misc_items.size() + world.keys.size();
    world.total_characters = world.npcs.size() + world.creatures.size();
    world.total_records = reader.get_records().size();
    return ok;
}

bool RecordParser::parse_layer(const ESMReader& reader, WorldData& world) {
    // Preserve the existing vectors and raw records. The resolver uses the
    // resulting indexes' last definition for duplicate IDs, matching normal
    // load-order override semantics without throwing away provenance.
    if (world.raw_header_record.type.empty()) {
        world.raw_header_record = reader.get_header_record();
    }
    world.raw_records.insert(world.raw_records.end(), reader.get_records().begin(), reader.get_records().end());
    last_dial_type = -1;
    ParseContext ctx{world, *this};
    const bool ok = tes3_record_registry().dispatch_all(reader.get_records(), ctx);
    build_indexes(world);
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
