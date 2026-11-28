/**
 * @file keening/include/keening/tes3/validator.hpp
 * @brief validator.
 */

// keening/include/keening/tes3/validator.hpp
#pragma once

#include "keening/tes3/world_data.hpp"
#include <string>
#include <vector>

namespace keening::tes3 {

struct ValidationResult {
    bool is_valid = true;
    std::vector<std::string> warnings;
    std::vector<std::string> errors;
    
    void add_warning(const std::string& msg) { warnings.push_back(msg); }
    void add_error(const std::string& msg) { errors.push_back(msg); is_valid = false; }
};

/**
 * WorldValidator - Validates world data integrity
 * 
 * Checks:
 *   - Required records exist
 *   - References resolve correctly
 *   - Data ranges are valid
 *   - No duplicate editor IDs
 *   - Texture paths exist
 *   - Model paths are valid
 */
class WorldValidator {
public:
    WorldValidator() = default;
    ~WorldValidator() = default;

    // ─── Validation ─────────────────────────────────────────────────────────
    
    /** Validate entire world */
    ValidationResult validate(const WorldData& world);
    
    /** Validate specific record types */
    ValidationResult validate_lands(const WorldData& world);
    ValidationResult validate_cells(const WorldData& world);
    ValidationResult validate_npcs(const WorldData& world);
    ValidationResult validate_items(const WorldData& world);
    ValidationResult validate_references(const WorldData& world);

private:
    ValidationResult m_result;
    
    // ─── Helpers ────────────────────────────────────────────────────────────
    
    /** Check if a path exists in BSA or filesystem */
    bool path_exists(const std::string& path) const;
    
    /** Check if an editor ID is unique */
    bool is_unique_id(const std::string& id, const std::map<std::string, bool>& used) const;
    
    /** Validate a single land record */
    void validate_land(const LandRecord& land);
    
    /** Validate a single cell record */
    void validate_cell(const CellRecord& cell);
    
    /** Validate a single NPC record */
    void validate_npc(const NPCRecord& npc);
    
    /** Validate a single weapon record */
    void validate_weapon(const WeaponRecord& weapon);
    
    /** Validate a single armor record */
    void validate_armor(const ArmorRecord& armor);
};

} // namespace keening::tes3