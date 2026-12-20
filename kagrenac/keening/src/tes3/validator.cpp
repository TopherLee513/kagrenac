/**
 * @file keening/src/tes3/validator.cpp
 * @brief validator.
 */

// keening/src/tes3/validator.cpp
#include "keening/tes3/validator.hpp"
#include <iostream>
#include <set>
#include <regex>

namespace keening::tes3 {

ValidationResult WorldValidator::validate(const WorldData& world) {
    m_result = ValidationResult{};
    
    // Check each record type
    validate_lands(world);
    validate_cells(world);
    validate_npcs(world);
    validate_items(world);
    validate_references(world);
    
    // Check for empty world
    if (world.total_records == 0) {
        m_result.add_error("World has no records");
    }
    
    // Check for missing required data
    if (world.lands.empty()) {
        m_result.add_warning("No LAND records found - terrain will be missing");
    }
    
    if (world.cells.empty()) {
        m_result.add_warning("No CELL records found - world cells will be missing");
    }
    
    if (world.lands.empty() && world.cells.empty()) {
        m_result.add_error("No terrain or cell data found - world is empty");
    }
    
    return m_result;
}

ValidationResult WorldValidator::validate_lands(const WorldData& world) {
    std::map<std::string, bool> used_grids;
    
    for (const auto& land : world.lands) {
        validate_land(land);
        
        // Check for duplicate grid coordinates
        std::string grid_key = std::to_string(land.grid_x) + "_" + std::to_string(land.grid_y);
        if (used_grids.find(grid_key) != used_grids.end()) {
            m_result.add_error("Duplicate LAND grid: " + grid_key);
        }
        used_grids[grid_key] = true;
        
        // Check heightmap validity
        if (land.has_heights) {
            if (land.heights.size() != 65 * 65) {
                m_result.add_error("LAND " + grid_key + " has invalid heights size: " + 
                    std::to_string(land.heights.size()));
            }
            if (land.heightmap.size() != 65 * 65) {
                m_result.add_error("LAND " + grid_key + " has invalid heightmap size: " + 
                    std::to_string(land.heightmap.size()));
            }
            
            // Check height range
            for (float h : land.heightmap) {
                if (h < -10000 || h > 10000) {
                    m_result.add_warning("LAND " + grid_key + " has extreme height value: " + 
                        std::to_string(h));
                    break;
                }
            }
        }
        
        // Check texture indices
        if (land.has_textures) {
            if (land.texture_indices.size() != 16 * 16) {
                m_result.add_error("LAND " + grid_key + " has invalid texture indices size: " + 
                    std::to_string(land.texture_indices.size()));
            }
        }
    }
    
    return m_result;
}

ValidationResult WorldValidator::validate_cells(const WorldData& world) {
    std::map<std::string, bool> used_names;
    std::map<std::string, bool> used_grids;
    
    for (const auto& cell : world.cells) {
        validate_cell(cell);
        
        // Check for duplicate cell names
        if (!cell.editor_id.empty()) {
            if (used_names.find(cell.editor_id) != used_names.end()) {
                m_result.add_warning("Duplicate CELL name: " + cell.editor_id);
            }
            used_names[cell.editor_id] = true;
        }
        
        // Check exterior cells have grid coordinates
        if (!cell.is_interior) {
            std::string grid_key = std::to_string(cell.grid_x) + "_" + std::to_string(cell.grid_y);
            if (used_grids.find(grid_key) != used_grids.end()) {
                m_result.add_warning("Duplicate exterior CELL grid: " + grid_key);
            }
            used_grids[grid_key] = true;
        }
        
        // Check references
        for (const auto& ref : cell.references) {
            if (ref.object_id.empty()) {
                m_result.add_warning("Cell " + cell.editor_id + " has reference with empty object ID");
            }
        }
    }
    
    return m_result;
}

ValidationResult WorldValidator::validate_npcs(const WorldData& world) {
    std::map<std::string, bool> used_ids;
    
    for (const auto& npc : world.npcs) {
        validate_npc(npc);
        
        // Check for duplicate NPC IDs
        if (!npc.editor_id.empty()) {
            if (used_ids.find(npc.editor_id) != used_ids.end()) {
                m_result.add_warning("Duplicate NPC ID: " + npc.editor_id);
            }
            used_ids[npc.editor_id] = true;
        }
        
        // Check attribute ranges
        if (npc.attributes.level < 1 || npc.attributes.level > 100) {
            m_result.add_warning("NPC " + npc.editor_id + " has invalid level: " + 
                std::to_string(npc.attributes.level));
        }
        
        if (npc.attributes.health < 1 || npc.attributes.health > 10000) {
            m_result.add_warning("NPC " + npc.editor_id + " has invalid health: " + 
                std::to_string(npc.attributes.health));
        }
        
        // Check skill ranges
        for (int i = 0; i < 27; ++i) {
            if (npc.skills[i] < 0 || npc.skills[i] > 100) {
                m_result.add_warning("NPC " + npc.editor_id + " has invalid skill " + 
                    std::to_string(i) + ": " + std::to_string(npc.skills[i]));
                break;
            }
        }
    }
    
    return m_result;
}

ValidationResult WorldValidator::validate_items(const WorldData& world) {
    // Validate weapons
    for (const auto& weapon : world.weapons) {
        validate_weapon(weapon);
        
        if (weapon.weight < 0 || weapon.weight > 1000) {
            m_result.add_warning("Weapon " + weapon.editor_id + " has invalid weight: " + 
                std::to_string(weapon.weight));
        }
        
        if (weapon.value < 0 || weapon.value > 100000) {
            m_result.add_warning("Weapon " + weapon.editor_id + " has invalid value: " + 
                std::to_string(weapon.value));
        }
    }
    
    // Validate armor
    for (const auto& armor : world.armors) {
        validate_armor(armor);
        
        if (armor.weight < 0 || armor.weight > 1000) {
            m_result.add_warning("Armor " + armor.editor_id + " has invalid weight: " + 
                std::to_string(armor.weight));
        }
        
        if (armor.armor_value > 100) {
            m_result.add_warning("Armor " + armor.editor_id + " has invalid armor value: " + 
                std::to_string(armor.armor_value));
        }
    }
    
    return m_result;
}

ValidationResult WorldValidator::validate_references(const WorldData& world) {
    // Build sets of valid IDs
    std::set<std::string> valid_ids;
    
    for (const auto& stat : world.statics) {
        valid_ids.insert(stat.editor_id);
    }
    for (const auto& npc : world.npcs) {
        valid_ids.insert(npc.editor_id);
    }
    for (const auto& weapon : world.weapons) {
        valid_ids.insert(weapon.editor_id);
    }
    for (const auto& armor : world.armors) {
        valid_ids.insert(armor.editor_id);
    }
    for (const auto& container : world.containers) {
        valid_ids.insert(container.editor_id);
    }
    for (const auto& door : world.doors) {
        valid_ids.insert(door.editor_id);
    }
    
    // Check references in cells
    for (const auto& cell : world.cells) {
        for (const auto& ref : cell.references) {
            if (!ref.object_id.empty() && valid_ids.find(ref.object_id) == valid_ids.end()) {
                m_result.add_warning("Cell " + cell.editor_id + " references unknown object: " + 
                    ref.object_id);
            }
        }
    }
    
    return m_result;
}

// ─── Individual Record Validation ────────────────────────────────────────

void WorldValidator::validate_land(const LandRecord& land) {
    // Check grid coordinates
    if (land.grid_x < -100 || land.grid_x > 100) {
        m_result.add_warning("LAND has extreme grid_x: " + std::to_string(land.grid_x));
    }
    if (land.grid_y < -100 || land.grid_y > 100) {
        m_result.add_warning("LAND has extreme grid_y: " + std::to_string(land.grid_y));
    }
}

void WorldValidator::validate_cell(const CellRecord& cell) {
    // Check cell name
    if (cell.editor_id.empty()) {
        m_result.add_warning("CELL has empty editor ID");
    }
    
    // Check water height
    if (cell.has_water_height && (cell.water_height < -1000 || cell.water_height > 1000)) {
        m_result.add_warning("CELL " + cell.editor_id + " has extreme water height: " + 
            std::to_string(cell.water_height));
    }
}

void WorldValidator::validate_npc(const NPCRecord& npc) {
    // Check display name
    if (npc.display_name.empty()) {
        m_result.add_warning("NPC " + npc.editor_id + " has empty display name");
    }
}

void WorldValidator::validate_weapon(const WeaponRecord& weapon) {
    // Check weapon stats
    if (weapon.health == 0) {
        m_result.add_warning("Weapon " + weapon.editor_id + " has zero health");
    }
}

void WorldValidator::validate_armor(const ArmorRecord& armor) {
    // Check armor stats
    if (armor.health == 0) {
        m_result.add_warning("Armor " + armor.editor_id + " has zero health");
    }
}

} // namespace keening::tes3