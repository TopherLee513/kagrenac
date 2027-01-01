/**
 * @file keening/include/keening/tes3/records.hpp
 * @brief records.
 */

// keening/include/keening/tes3/records.hpp
#pragma once

#include <optional>
#include "keening/core/types.hpp"

/**
 * Complete TES3 (Morrowind) record definitions - ALL record types supported
 */

#include "keening/tes3/types.hpp"
#include "keening/tes3/mwscript/parser.hpp"
#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace keening::tes3 {

// ─── FORWARD DECLARATIONS ──────────────────────────────────────────────────
struct WorldData;

// ─── WORLD BUILDING ─────────────────────────────────────────────────────────

struct LandRecord {
    int32_t grid_x = 0;
    int32_t grid_y = 0;
    uint32_t flags = 0;
    float height_offset = 0.0f;
    std::array<uint8_t, 3> height_trailer{}; // VHGT trailing bytes after the 65x65 delta grid
    std::vector<int8_t> heights;         // VHGT deltas
    std::vector<int8_t> normals;         // VNML
    std::vector<uint8_t> colors;         // VCLR
    std::vector<uint16_t> texture_indices; // VTEX
    std::vector<int8_t> world_map;       // WNAM
    bool has_heights = false;
    bool has_normals = false;
    bool has_colors = false;
    bool has_textures = false;
    bool has_world_map = false;
    std::vector<float> heightmap;        // Reconstructed absolute heights

    std::string grid_key() const {
        return std::to_string(grid_x) + "_" + std::to_string(grid_y);
    }
};

enum class EditorMarkerPurpose : uint8_t {
    None, Generic, Door, X, Coc, Sound, North, Prison, Divine, Temple, Travel
};

/** Classify TES3 editor-only marker reference IDs without treating arbitrary
 * meshes whose filenames contain "marker" as editor markers. */
inline EditorMarkerPurpose editor_marker_purpose(std::string_view id) {
    std::string folded;
    folded.reserve(id.size());
    for (const unsigned char c : id) {
        if (c == ' ' || c == '_' || c == '-') continue;
        folded.push_back(static_cast<char>(c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c));
    }
    if (folded == "doormarker") return EditorMarkerPurpose::Door;
    if (folded == "xmarker") return EditorMarkerPurpose::X;
    if (folded == "cocmarker") return EditorMarkerPurpose::Coc;
    if (folded == "soundmarker") return EditorMarkerPurpose::Sound;
    if (folded == "northmarker") return EditorMarkerPurpose::North;
    if (folded == "prisonmarker") return EditorMarkerPurpose::Prison;
    if (folded == "divinemarker") return EditorMarkerPurpose::Divine;
    if (folded == "templemarker") return EditorMarkerPurpose::Temple;
    if (folded == "travelmarker") return EditorMarkerPurpose::Travel;
    if (folded == "marker" || folded == "editormarker") return EditorMarkerPurpose::Generic;
    return EditorMarkerPurpose::None;
}

struct CellReference {
    uint32_t refr_index = 0;             // FRMR - object index
    uint8_t master_index = 0;            // FRMR - parent/master index byte (TES3)
    std::string source_plugin;            // Resolved FRMR namespace in a layered world
    std::optional<std::pair<int32_t, int32_t>> moved_to_grid; // MVRF/CNDT
    bool deleted = false;                 // DELE
    bool blocked = false;                 // UNAM
    uint32_t nam9 = 0;                    // NAM9 auxiliary value
    float enchantment_charge_float = 0.0f; // XCHG
    EditorID soul_id;                     // XSOL
    EditorID object_id;                  // NAME - object being referenced
    EditorMarkerPurpose marker_purpose = EditorMarkerPurpose::None; // derived from NAME, not mesh filename
    Vector3 position;                    // DATA - position in cell
    Vector3 rotation;                    // DATA - rotation in cell
    float scale = 1.0f;                 // XSCL - scale
    bool has_scale = false;
    uint32_t flags = 0;                 // FLAG - reference flags
    EditorID owner;                     // ANAM/ONAM - owner faction or NPC
    int32_t owner_rank = -1;            // RNAM - rank in faction
    int32_t uses_remaining = 0;          // INTV
    bool has_uses_remaining = false;
    int32_t lock_level_fl_tv = 0;        // FLTV
    bool has_lock_level_fl_tv = false;
    EditorID global_variable;           // GNAM - global variable
    EditorID script_id;                 // SCRI - script attached
    EditorID sound_id;                  // SNAM - sound attached
    std::vector<std::pair<EditorID, int32_t>> inventory; // NPCO - items in container
    EditorID destination_cell;          // DNAM - teleport destination cell
    Vector3 destination_position;       // DODT - teleport destination position
    Vector3 destination_rotation;       // DODT - teleport destination rotation
    bool has_destination = false;       // DODT present
    int32_t destination_grid_x = 0;     // CNDT
    int32_t destination_grid_y = 0;
    bool has_destination_grid = false;
    EditorID lock_id;                   // LKID - lock ID
    int32_t lock_level = 0;             // LKDT - lock level
    EditorID trap_id;                   // TNAM - trap spell
    EditorID key_id;                    // KNAM - key required
    float health = 0.0f;                // HNAM - health of object
    EditorID enchantment_id;            // ENAM - enchantment
    int32_t enchantment_charge = 0;     // XNAM - enchantment charge
    EditorID owner_faction;             // FNAM - owning faction
    float owner_disposition = 0.0f;     // DNAM - disposition with owner
};

struct CellRecord {
    EditorID editor_id;                 // NAME
    uint32_t flags = 0;                 // DATA - cell flags
    bool is_interior = true;
    bool has_water = false;
    bool illegal_to_sleep = false;
    bool behave_like_exterior = false;
    int32_t grid_x = 0;
    int32_t grid_y = 0;
    EditorID region;                    // RGNN - region name
    uint32_t reference_count = 0;       // NAM0
    uint32_t map_color = 0;              // NAM5
    uint32_t nam9 = 0;                   // NAM9 when present
    bool has_reference_count = false;
    bool has_map_color = false;
    float water_height = 0.0f;         // WHGT - water height
    bool has_water_height = false;
    uint32_t ambient_color = 0x404040;  // AMBI - ambient color
    uint32_t sunlight_color = 0xFFFFFF; // AMBI - sunlight color
    uint32_t fog_color = 0x808080;      // AMBI - fog color
    float fog_density = 0.0f;          // AMBI - fog density
    bool has_ambient = false;
    std::vector<CellReference> references; // REFR records in this cell
    std::vector<EditorID> dialogue_list; // DIAL - dialogues in this cell
    
    bool is_exterior() const { return !is_interior; }
    std::string grid_key() const { 
        return std::to_string(grid_x) + "_" + std::to_string(grid_y); 
    }
};

struct LtexRecord {
    EditorID editor_id;                 // NAME
    int32_t index = -1;                 // INTV - texture index
    TexturePath texture_path;           // DATA - texture file path
};

struct LtexAtlasEntry {
    EditorID ltex_id;
    TexturePath texture_path;
    int32_t index = -1;
    int32_t atlas_x = 0;
    int32_t atlas_y = 0;
    int32_t atlas_width = 0;
    int32_t atlas_height = 0;
};

struct LtexAtlas {
    std::string name;
    int32_t width = 0;
    int32_t height = 0;
    std::vector<LtexAtlasEntry> entries;
    std::string output_path;
};

struct RegionRecord {
    EditorID editor_id;                 // NAME
    std::string display_name;           // FNAM
    std::vector<EditorID> weather_list; // SNAM - weather IDs
    float climate_temperature = 0.0f;   // CNAM - climate data
    float climate_humidity = 0.0f;
    float climate_cloudiness = 0.0f;
    std::string map_name;               // BNAM - map name / sleep creature in TES3
    std::array<uint8_t, 8> weather_chances{}; // WEAT
    bool has_weather_chances = false;
    std::vector<std::string> sounds;    // SNAM - region sounds
    std::vector<uint8_t> sound_chances; // SNAM byte 32, percent chance per sound
};

struct PathGridRecord {
    EditorID editor_id;                 // NAME
    int32_t width = 0;                  // DATA - grid width
    int32_t height = 0;                 // DATA - grid height
    struct PathPoint {
        Vector3 position;               // PGRP - integer TES3 world coordinates
        uint32_t connections = 0;        // PGRP trailing bytes, retained for compatibility
        uint8_t connection_count = 0;    // PGRP byte 13; number of PGRC point indices
        uint8_t flags = 0;               // PGRP byte 12
        uint16_t unknown = 0;            // PGRP bytes 14-15
    };
    std::vector<PathPoint> points;
    std::vector<uint32_t> edges;        // PGRC - edge connections
};

// ─── OBJECTS ────────────────────────────────────────────────────────────────

struct StaticRecord {
    EditorID editor_id;                 // NAME
    ModelPath model_path;               // MODL
    std::string display_name;           // FNAM
    EditorID script_id;                 // SCRI - script
};

struct ContainerItem {
    EditorID item_id;                   // NPCO - item reference
    uint32_t count = 1;                 // NPCO - count
    bool restocking = false;             // Negative NPCO count means restock this item
    bool is_organic = false;            // Organic flag
};

struct ContainerRecord {
    EditorID editor_id;                 // NAME
    ModelPath model_path;               // MODL
    uint32_t flags = 0;                 // FLAG - container flags
    float weight = 0.0f;                // CNDT - weight
    uint32_t capacity = 0;              // DATA - capacity
    uint32_t organic = 0;               // DATA - organic flag
    EditorID script_id;                 // SCRI - script
    std::vector<ContainerItem> items;   // NPCO - contained items
};

struct DoorRecord {
    EditorID editor_id;                 // NAME
    ModelPath model_path;               // MODL
    float open_delay = 0.0f;            // DATA - open delay
    uint32_t flags = 0;                 // DATA - door flags
    std::string teleport_destination;   // TNAM - teleport target
    EditorID script_id;                 // SCRI - script
    EditorID sound_open;                // SNAM - open sound
    EditorID sound_close;               // SNAM - close sound
    EditorID lock_id;                   // LKID - lock ID
    int32_t lock_level = 0;             // LKDT - lock level
    EditorID key_id;                    // KNAM - key required
    EditorID trap_id;                   // TNAM - trap spell
    EditorID destination_cell;          // DNAM - destination cell
    Vector3 destination_position;       // DNAM - destination position
};

struct ActivatorRecord {
    EditorID editor_id;                 // NAME
    ModelPath model_path;               // MODL
    EditorID script_id;                 // SCRI - script
    EditorID sound_id;                  // SNAM - sound
    std::string display_name;           // FNAM
};

struct LightRecord {
    EditorID editor_id;                 // NAME
    ModelPath model_path;               // MODL
    TexturePath texture_path;           // ITEX - icon texture
    uint32_t flags = 0;                 // LHDT - flags
    float radius = 0.0f;               // LHDT - light radius
    Color3 color;                       // LHDT - light color
    float time = 0.0f;                 // LHDT - time
    float weight = 0.0f;               // LHDT - weight
    float value = 0.0f;                // LHDT - value
    EditorID script_id;                 // SCRI - script
    EditorID sound_id;                  // SNAM - sound
};

// ─── ITEMS ──────────────────────────────────────────────────────────────────

struct WeaponRecord {
    EditorID editor_id;                 // NAME
    ModelPath model_path;               // MODL
    TexturePath texture_path;           // ITEX - icon
    TexturePath icon_path;              // ITEX - icon
    float weight = 0.0f;               // WPDT - weight
    float value = 0.0f;                // WPDT - value
    int16_t health = 0;                // WPDT - health
    float speed = 0.0f;                // WPDT - speed
    float reach = 0.0f;                // WPDT - reach
    uint16_t enchantment = 0;          // WPDT - enchantment points
    uint8_t chop_min = 0;              // WPDT - chop min damage
    uint8_t chop_max = 0;              // WPDT - chop max damage
    uint8_t slash_min = 0;             // WPDT - slash min damage
    uint8_t slash_max = 0;             // WPDT - slash max damage
    uint8_t thrust_min = 0;            // WPDT - thrust min damage
    uint8_t thrust_max = 0;            // WPDT - thrust max damage
    uint32_t flags = 0;                // WPDT - flags
    EditorID enchantment_id;            // ENAM - enchantment
    EditorID script_id;                 // SCRI - script
    uint16_t weapon_type = 0;          // WPDT - weapon type
    std::string display_name;           // FNAM
    ModelPath projectile;               // PNAM - projectile model
};

struct ArmorRecord {
    EditorID editor_id;                 // NAME
    ModelPath model_path;               // MODL
    TexturePath texture_path;           // ITEX - icon
    TexturePath icon_path;              // ITEX - icon
    float weight = 0.0f;               // AODT - weight
    float value = 0.0f;                // AODT - value
    int32_t health = 0;                // AODT - health
    int32_t armor_value = 0;           // AODT - armor rating
    int32_t enchantment = 0;           // AODT - enchantment points
    uint32_t flags = 0;                // not present in AODT (reserved for compatibility)
    EditorID enchantment_id;            // ENAM - enchantment
    int32_t armor_type = 0;            // AODT - armor class
    uint8_t body_part = 0;             // compatibility: first INDX, if present
    struct BodyPart {
        uint32_t index = 0;            // INDX
        std::string male_model;        // BNAM
        std::string female_model;      // CNAM
    };
    std::vector<BodyPart> body_parts;
    EditorID script_id;                 // SCRI - script
    std::string display_name;           // FNAM
};

struct ClothingRecord {
    EditorID editor_id;                 // NAME
    ModelPath model_path;               // MODL
    TexturePath texture_path;           // ITEX - icon
    TexturePath icon_path;              // ITEX - icon
    float weight = 0.0f;               // CTDT - weight
    float value = 0.0f;                // CTDT - value
    int16_t enchantment = 0;           // CTDT - enchantment points
    uint32_t flags = 0;                // not present in CTDT (reserved for compatibility)
    EditorID enchantment_id;            // ENAM - enchantment
    EditorID script_id;                 // SCRI - script
    std::string display_name;           // FNAM
    int32_t clothing_type = 0;         // CTDT - clothing type
    uint8_t body_part = 0;             // compatibility: first INDX, if present
    struct BodyPart {
        uint32_t index = 0;            // INDX
        std::string male_model;        // BNAM
        std::string female_model;      // CNAM
    };
    std::vector<BodyPart> body_parts;
};

struct BookRecord {
    EditorID editor_id;                 // NAME
    ModelPath model_path;               // MODL
    TexturePath texture_path;           // ITEX - icon
    float weight = 0.0f;               // BKDT - weight
    float value = 0.0f;                // BKDT - value
    uint32_t flags = 0;                // BKDT - flags
    uint32_t skill_id = 0;             // BKDT - skill
    uint32_t enchantment = 0;          // BKDT - enchantment
    EditorID enchantment_id;            // ENAM - enchantment
    EditorID script_id;                 // SCRI - script
    std::string text;                   // TEXT - book text
    std::string display_name;           // FNAM
};

struct AlchemyEffect {
    uint32_t effect_id = 0;             // ENAM - effect ID
    uint8_t magnitude = 0;              // ENAM - effect magnitude
    uint8_t area = 0;                  // ENAM - effect area
    uint8_t duration = 0;              // ENAM - effect duration
};

struct AlchemyRecord {
    EditorID editor_id;                 // NAME
    ModelPath model_path;               // MODL
    TexturePath texture_path;           // ITEX - icon
    float weight = 0.0f;               // ALDT - weight
    float value = 0.0f;                // ALDT - value
    uint32_t flags = 0;                // ALDT - flags
    EditorID script_id;                 // SCRI - script
    std::vector<AlchemyEffect> effects; // ENAM - effects
    std::string display_name;           // FNAM
};

struct IngredientRecord {
    EditorID editor_id;                 // NAME
    ModelPath model_path;               // MODL
    TexturePath texture_path;           // ITEX - icon
    float weight = 0.0f;               // IRDT - weight
    float value = 0.0f;                // IRDT - value
    uint32_t flags = 0;                // IRDT - flags
    EditorID script_id;                 // SCRI - script
    std::vector<AlchemyEffect> effects; // ENAM - effects
    std::string display_name;           // FNAM
};

struct MiscRecord {
    EditorID editor_id;                 // NAME
    ModelPath model_path;               // MODL
    TexturePath texture_path;           // ITEX - icon
    float weight = 0.0f;               // MCDT - weight
    float value = 0.0f;                // MCDT - value
    uint32_t flags = 0;                // MCDT - flags
    EditorID script_id;                 // SCRI - script
    std::string display_name;           // FNAM
};

struct KeyRecord {
    EditorID editor_id;                 // NAME
    ModelPath model_path;               // MODL
    TexturePath texture_path;           // ITEX - icon
    float weight = 0.0f;               // DATA - weight
    float value = 0.0f;                // DATA - value
    uint32_t flags = 0;                // DATA - flags
    uint32_t key_id = 0;               // DATA - key ID
    EditorID script_id;                 // SCRI - script
    std::string display_name;           // FNAM
};

// ─── CHARACTERS ─────────────────────────────────────────────────────────────

struct NPCAttributes {
    int32_t level = 1;
    int32_t health = 100;
    int32_t magicka = 100;
    int32_t fatigue = 100;
    int32_t strength = 50;
    int32_t intelligence = 50;
    int32_t willpower = 50;
    int32_t agility = 50;
    int32_t speed = 50;
    int32_t endurance = 50;
    int32_t personality = 50;
    int32_t luck = 50;
    int32_t reputation = 0;
    int32_t disposition = 0;
    int32_t gold = 0;
};

struct AIPackage {
    enum Type { 
        Wander, Follow, Escort, Travel, Activate, 
        Fight, Flee, Patrol, Stay, Door, Alert
    };
    Type type = Wander;
    float distance = 0.0f;
    float duration = 0.0f;
    Vector3 target_position;
    EditorID target_id;
    EditorID cell_name;
    uint8_t time_of_day = 0;
    std::array<uint8_t, 8> idle_chances{};
    bool repeat = false;
    uint32_t flags = 0;
    float chance = 100.0f;
};

struct NPCRecord {
    EditorID editor_id;                 // NAME
    std::string display_name;           // FNAM
    ModelPath model_path;               // MODL
    EditorID script_id;                 // SCRI
    NPCAttributes attributes;           // NPDT
    std::array<int32_t, 27> skills = {}; // NPDT
    uint32_t ai_services = 0;          // AIDT
    uint16_t ai_hello = 0;             // AIDT
    uint8_t ai_fight = 30;             // AIDT
    uint8_t ai_flee = 30;              // AIDT
    uint8_t ai_alarm = 0;              // AIDT
    uint32_t ai_flags = 0;             // Reserved compatibility field; TES3 AIDT has no flags word
    uint8_t ai_unknown1 = 0;
    uint8_t ai_unknown2 = 0;
    uint8_t ai_unknown3 = 0;
    std::vector<AIPackage> ai_packages; // AI_* subrecords
    EditorID death_item;                // ANAM - death item
    EditorID parent;                    // PNAM - parent
    EditorID combat_style;              // CNAM - combat style
    std::vector<std::pair<EditorID, int32_t>> inventory; // NPCO
    std::vector<EditorID> spells;       // NPCS - spells
    EditorID head_id;                    // BNAM - NPC-specific head BODY record
    EditorID hair_id;                    // KNAM - NPC-specific hair BODY record
    EditorID class_id;                  // CLAS - class
    EditorID race_id;                   // RNAM - race
    EditorID faction_id;                // FACT - faction
    int32_t faction_rank = -1;          // RNAM - faction rank
    uint32_t flags = 0;                 // FLAG - actor flags (bit 0: female)
    bool female = false;
    std::string hair_color;             // HCOL - hair color
    std::string eye_color;              // ECOL - eye color
    EditorID head_texture;              // HNAM - head texture
    EditorID hair_texture;              // HNAM - hair texture
};

struct CreatureRecord : public NPCRecord {
    float combat_reach = 0.0f;         // NPDT - reach
    float combat_angle = 0.0f;         // NPDT - angle
    uint32_t creature_flags = 0;       // FLAG - creature flags
    uint32_t sound_flags = 0;          // FLAG - sound flags
    std::vector<EditorID> spell_list;   // NPCS - spells
    float scale = 1.0f;               // XSCL - scale
    bool has_scale = false;
    uint32_t soul = 0;                 // SOUL - soul value
    uint32_t blood_type = 0;           // BLDT - blood type
};

struct ClassRecord {
    EditorID editor_id;                 // NAME
    std::string display_name;           // FNAM
    std::string description;            // DESC
    struct AttributeWeights {
        int32_t strength = 1;
        int32_t intelligence = 1;
        int32_t willpower = 1;
        int32_t agility = 1;
        int32_t speed = 1;
        int32_t endurance = 1;
        int32_t personality = 1;
        int32_t luck = 1;
    };
    // TES3 CLDT contains two attribute IDs, specialization, five minor/major
    // skill ID pairs, class flags, and autocalc flags (all little-endian u32).
    std::array<uint32_t, 2> attribute_ids{};
    std::array<uint32_t, 5> major_skill_ids{};
    std::array<uint32_t, 5> minor_skill_ids{};
    uint32_t skill_count = 0;
    std::vector<uint32_t> major_skills;  // CLDT - major skills
    std::vector<uint32_t> minor_skills;  // CLDT - minor skills
    std::vector<uint32_t> misc_skills;   // CLDT - misc skills
    uint32_t flags = 0;                 // CLDT - class flags
    uint32_t specialization = 0;        // CLDT - specialization
    uint32_t playable = 0;              // derived from CLDT class flags
    uint32_t auto_calc_flags = 0;       // CLDT
};

struct RaceRecord {
    EditorID editor_id;                 // NAME
    std::string display_name;           // FNAM
    std::string description;            // DESC
    struct AttributeBonuses {
        int32_t strength = 0;
        int32_t intelligence = 0;
        int32_t willpower = 0;
        int32_t agility = 0;
        int32_t speed = 0;
        int32_t endurance = 0;
        int32_t personality = 0;
        int32_t luck = 0;
    };
    AttributeBonuses attribute_bonuses; // RACD
    std::map<uint32_t, int32_t> skill_bonuses; // RACD - skill bonuses
    struct GenderAttributes {
        std::array<int32_t, 8> male{};   // RADT attribute bonuses, STR..LCK
        std::array<int32_t, 8> female{}; // RADT attribute bonuses, STR..LCK
    };
    GenderAttributes gender_attributes;
    std::array<float, 2> heights{};     // RADT male, female
    std::array<float, 2> weights{};     // RADT male, female
    uint32_t flags = 0;                 // RADT race flags
    std::string male_body;              // BNAM - male body
    std::string female_body;            // BNAM - female body
    std::string male_hair;              // MNAM - male hair
    std::string female_hair;            // FNAM - female hair
    std::vector<EditorID> powers;       // NPCS - racial powers
};

struct FactionRank {
    std::string name;                   // RNAM - rank name
    int32_t advancement = 0;            // legacy field; TES3 FADT does not store advancement
    std::vector<int32_t> attribute_requirements; // RANK - requirements
    std::vector<int32_t> skill_requirements;     // RANK - requirements
    int32_t skill1_requirement = 0;      // FADT - one faction skill must reach this
    int32_t skill2_requirement = 0;      // FADT - two faction skills must reach this
    int32_t faction_reputation_requirement = 0; // FADT - reputation required for this rank
};

struct FactionRecord {
    EditorID editor_id;                 // NAME
    std::string display_name;           // FNAM
    std::vector<FactionRank> ranks;     // RNAM + FADT rank requirements
    int32_t flags = 0;                 // FADT
    int32_t hidden = 0;                // FADT - hidden flag
    std::array<int32_t, 2> favored_attributes{}; // FADT
    std::array<int32_t, 7> faction_skills{{-1, -1, -1, -1, -1, -1, -1}}; // FADT
    std::map<EditorID, int32_t> faction_relations; // PNAM - relations
    EditorID reaction_faction;          // RNAM - reaction faction
    int32_t reaction_value = 0;         // RNAM - reaction value
};

struct BirthsignRecord {
    EditorID editor_id;                 // NAME
    std::string display_name;           // FNAM
    std::string description;            // DESC
    int32_t flags = 0;                 // DATA - flags
    std::vector<EditorID> powers;       // NPCS - birthsign powers
    std::vector<EditorID> spells;       // NPCS - spells
    EditorID texture;                   // TNAM - texture
};

// ─── GAME SYSTEMS ──────────────────────────────────────────────────────────

struct GMSTRecord {
    EditorID editor_id;                 // NAME
    enum Type { String, Integer, Float } type = String;
    std::string string_value;           // STRV
    int32_t int_value = 0;             // INTV
    float float_value = 0.0f;          // FLTV
};

struct GlobalRecord {
    EditorID editor_id;                 // NAME
    std::string display_name;           // FNAM
    float value = 0.0f;               // FLTV - global value
    uint8_t type = 'f';                // Type: 'f', 'l', 's'
    int16_t short_value = 0;            // FLTV for type 's'
    int32_t integer_value = 0;          // FLTV for type 'l'
    std::string string_value;           // reserved for forward-compatible data
};

struct SkillRecord {
    EditorID editor_id;                 // NAME
    int32_t index = 0;                 // INDX
    std::string description;            // DESC
    int32_t specialization = 0;        // SKDT
    int32_t attribute = 0;             // SKDT - governing attribute
    float progress = 0.0f;             // SKDT - progress value
};

struct AttributeRecord {
    EditorID editor_id;                 // NAME
    std::string description;            // DESC
    int32_t index = 0;                 // INDX
    int32_t value = 0;                 // DATA - attribute value
};

struct MagicEffectRecord {
    EditorID editor_id;                 // NAME
    std::string display_name;           // FNAM
    std::string description;            // DESC
    int32_t index = 0;                 // INDX - effect index
    int32_t flags = 0;                 // MEDT - effect flags
    int32_t school = 0;                // MEDT - magic school
    float base_cost = 0.0f;            // MEDT - base cost
    int32_t red = 0;                   // MEDT
    int32_t green = 0;                 // MEDT
    int32_t blue = 0;                  // MEDT
    float speed = 0.0f;                // MEDT
    float size = 0.0f;                 // MEDT
    float size_cap = 0.0f;             // MEDT
    int32_t effect_name = 0;           // EFID - effect ID
    int32_t icon_index = 0;            // ICON - icon index
    std::string icon_path;              // ITEX
    std::string particle_texture;       // PTEX - particle texture
    std::string bolt_texture;           // BTEX - bolt texture
    std::string hit_texture;            // HTEX - hit texture
    std::string area_texture;           // ATEX - area texture
    EditorID cast_sound;                // CSND
    EditorID bolt_sound;                // BSND
    EditorID hit_sound;                 // HSND
    EditorID area_sound;                // ASND
    EditorID casting_visual;            // CVFX
    EditorID bolt_visual;               // BVFX
    EditorID hit_visual;                // HVFX
    EditorID area_visual;               // AVFX
};

struct SpellEffect {
    int32_t effect_id = 0;             // ENCH/ENAM - effect ID
    int32_t magnitude_min = 0;         // ENCH/ENAM - min magnitude
    int32_t magnitude_max = 0;         // ENCH/ENAM - max magnitude
    int32_t area = 0;                 // ENCH/ENAM - area
    int32_t duration = 0;              // ENCH/ENAM - duration
    uint32_t flags = 0;               // ENCH/ENAM - effect flags
    int32_t range = 0;                // ENCH/ENAM - range type
    int32_t skill_id = 0;             // ENCH/ENAM - skill
    int32_t attribute_id = 0;         // ENCH/ENAM - attribute
};

struct SpellRecord {
    EditorID editor_id;                 // NAME
    std::string display_name;           // FNAM
    int32_t type = 0;                  // SPDT - spell type
    int32_t cost = 0;                  // SPDT - casting cost
    int32_t flags = 0;                 // SPDT - spell flags
    std::vector<SpellEffect> effects;   // ENCH/ENAM - spell effects
    EditorID script_id;                 // SCRI - script
};

struct EnchantmentRecord {
    EditorID editor_id;                 // NAME
    std::string display_name;           // FNAM
    std::vector<SpellEffect> effects;   // ENCH/ENAM - enchantment effects
    int32_t type = 0;                  // ENDT - enchantment type
    int32_t cost = 0;                  // ENDT - cost
    int32_t flags = 0;                 // ENDT - flags
    int32_t charge = 0;                // ENDT - charge
    int32_t max_charge = 0;            // compatibility field; TES3 ENDT has no max-charge member
    int32_t auto_calc = 0;             // ENDT - auto-calculate
};

// ─── DIALOGUE ──────────────────────────────────────────────────────────────

struct DialogueRecord {
    EditorID editor_id;                 // NAME
    int32_t type = 0;                  // DATA - dialogue type
    EditorID topic_id;                  // DATA - topic ID
    int32_t priority = 0;              // DATA - priority
    std::vector<EditorID> info_ids;     // INFO - info record IDs
    std::vector<std::size_t> info_indices; // resolved INFO records, in source order
};

/** Decoded TES3 INFO condition; raw SCVR bytes are retained for forward support. */
struct DialogueCondition {
    std::vector<std::uint8_t> raw_scv;
    char index_code = 0;
    char type_code = 0;
    std::string function_code;
    char comparison_code = 0;
    std::string name;
    bool has_int_value = false;
    std::int32_t int_value = 0;
    bool has_float_value = false;
    float float_value = 0.0f;
};

struct DialogueInfoRecord {
    EditorID info_id;                   // INAM - unique INFO identifier
    EditorID topic_id;                  // Parent DIAL NAME
    EditorID speaker;                   // Compatibility alias for ONAM actor
    EditorID previous_info;             // PNAM - previous info
    uint32_t next_info = 0;            // NNAM - next info
    std::string result_script;          // BNAM - result script
    EditorID cell;                      // ANAM - cell filter
    EditorID faction;                   // FNAM - faction
    EditorID actor;                     // ONAM - actor
    EditorID race;                      // RNAM - speaker race filter
    EditorID class_id;                  // CNAM - speaker class filter
    EditorID player_faction;            // DNAM - player faction filter
    EditorID topic;                     // TNAM - topic
    EditorID sound;                     // SNAM - sound
    std::string response_text;          // NAME - response text
    std::string previous_text;          // PNAM - previous text
    int32_t flags = 0;                 // INFO record-header flags
    int32_t type = 0;                  // Parent DIAL type
    int32_t data_type = 0;             // DATA offset 0 (TESCS stores parent DIAL type here)
    int32_t disposition = 0;            // DATA offset 4
    int32_t speaker_rank = -1;         // DATA byte 8; 0xFF means unrestricted
    int32_t speaker_gender = -1;       // DATA byte 9; 0xFF means unrestricted
    int32_t player_rank = -1;          // DATA byte 10; 0xFF means unrestricted
    uint8_t data_unknown = 0;          // DATA byte 11
    float condition_value = 0.0f;      // Legacy alias for disposition
    int32_t condition_function = 0;    // DATA - condition function
    std::vector<std::string> conditions; // Legacy textual condition values
    std::vector<DialogueCondition> parsed_conditions; // SCVR + INTV/FLTV condition chain
    uint8_t quest_stage_flags = 0;       // QSTF
    std::string quest_result;             // QSTR

    [[nodiscard]] mwscript::ParseResult parse_result_script() const {
        return mwscript::Parser{}.parse_fragment(result_script);
    }
};

struct JournalRecord {
    EditorID info_id;                   // INAM - unique journal INFO identifier
    int32_t index = 0;                 // DATA - journal index
    std::string text;                   // NAME - journal text
    EditorID sound;                     // SNAM - sound
    std::string quest_name;             // Parent Journal DIAL NAME
    std::string quest_text;             // QSTN - quest text
    int32_t quest_index = 0;           // QSTI - quest index
    EditorID previous_info;             // PNAM - previous journal INFO
    uint32_t next_info = 0;            // NNAM - next journal INFO
};

struct QuestRecord {
    EditorID editor_id;                 // NAME
    std::string display_name;           // FNAM
    int32_t flags = 0;                 // DATA - quest flags
    int32_t priority = 0;              // DATA - priority
    std::vector<JournalRecord> journals; // INFO - journal entries
    std::vector<std::size_t> journal_indices; // resolved journal entries, in source order
    std::string quest_text;             // QSTN - quest text
    std::vector<SubRecord> source_subrecords; // Preserve unmodeled QUST fields.
};

// ─── SCRIPTING ─────────────────────────────────────────────────────────────

struct ScriptVariable {
    std::string name;                   // SCVR - variable name
    std::string type;                   // SCVR - variable type
    float value = 0.0f;                // SCVR - value
    int32_t index = 0;                 // SCVR - variable index
};

struct ScriptRecord {
    EditorID editor_id;                 // SCHD - script name
    uint32_t script_flags = 0;         // SCHD - flags
    uint32_t script_type = 0;          // SCHD - type
    uint32_t num_variables = 0;        // SCHD - variable count
    uint32_t num_refs = 0;             // SCHD - reference count
    uint32_t num_shorts = 0;            // SCHD
    uint32_t num_longs = 0;             // SCHD
    uint32_t num_floats = 0;            // SCHD
    uint32_t script_data_size = 0;      // SCHD
    uint32_t local_variable_size = 0;   // SCHD
    std::vector<uint8_t> bytecode;     // SCDT - compiled bytecode
    std::string source_code;           // SCTX - source code
    std::vector<ScriptVariable> variables; // SCVR - variables
    std::vector<EditorID> references;   // SCDT - references
    std::vector<SubRecord> source_subrecords; // Preserve unmodeled SCPT fields.

    [[nodiscard]] mwscript::ParseResult parse_source() const {
        return mwscript::Parser{}.parse(source_code);
    }
};

// ─── AUDIO ─────────────────────────────────────────────────────────────────

struct SoundRecord {
    EditorID editor_id;                 // NAME
    std::string display_name;           // FNAM
    SoundPath sound_path;               // FNAM - sound file path
    uint32_t flags = 0;                // DATA - sound flags
    uint32_t max_distance = 0;         // DATA - max distance
    uint32_t min_distance = 0;         // DATA - min distance
    float volume = 1.0f;               // DATA - volume
    uint8_t volume_byte = 255;          // DATA byte 0
    uint8_t min_range = 0;              // DATA byte 1
    uint8_t max_range = 0;              // DATA byte 2
};

struct SoundGeneratorRecord {
    EditorID editor_id;                 // NAME
    uint32_t type = 0;                 // DATA - generator type
    uint32_t flags = 0;                // DATA - flags
    EditorID sound_id;                  // SNAM - sound ID
    EditorID creature_id;               // CNAM - creature ID
    float volume = 1.0f;               // DATA - volume
};

// ─── EXTRA / SPECIALIZED ──────────────────────────────────────────────────

struct ApparatusRecord {
    EditorID editor_id;                 // NAME
    ModelPath model_path;               // MODL
    TexturePath icon_path;              // ITEX - icon
    std::string display_name;           // FNAM
    float weight = 0.0f;               // AADT - weight
    float value = 0.0f;                // AADT - value
    uint32_t type = 0;                 // AADT - apparatus type
    float quality = 0.0f;              // AADT - quality
    EditorID script_id;                 // SCRI - script
};

struct RepairItemRecord {
    EditorID editor_id;                 // NAME
    ModelPath model_path;               // MODL
    TexturePath icon_path;              // ITEX - icon
    std::string display_name;           // FNAM
    float weight = 0.0f;               // RIDT - weight
    float value = 0.0f;                // RIDT - value
    uint32_t uses = 0;                 // RIDT - uses
    float quality = 0.0f;              // RIDT - quality
    EditorID script_id;                 // SCRI - script
};

struct LockpickRecord {
    EditorID editor_id;                 // NAME
    ModelPath model_path;               // MODL
    TexturePath icon_path;              // ITEX - icon
    std::string display_name;           // FNAM
    float weight = 0.0f;               // LKDT - weight
    float value = 0.0f;                // LKDT - value
    uint32_t uses = 0;                 // LKDT - uses
    float quality = 0.0f;              // LKDT - quality
    EditorID script_id;                 // SCRI - script
};

struct ProbeRecord {
    EditorID editor_id;                 // NAME
    ModelPath model_path;               // MODL
    TexturePath icon_path;              // ITEX - icon
    std::string display_name;           // FNAM
    float weight = 0.0f;               // PBDT - weight
    float value = 0.0f;                // PBDT - value
    uint32_t uses = 0;                 // PBDT - uses
    float quality = 0.0f;              // PBDT - quality
    EditorID script_id;                 // SCRI - script
};

struct BodyPartRecord {
    EditorID editor_id;                 // NAME
    ModelPath model_path;               // MODL
    std::string race_name;              // FNAM - race
    uint8_t part = 0;                  // BYDT - body part
    uint8_t vampire = 0;               // BYDT - vampire flag
    uint8_t flags = 0;                 // BYDT - flags
    uint8_t part_type = 0;             // BYDT - part type
};

struct LeveledItemRecord {
    EditorID editor_id;                 // NAME
    uint32_t flags = 0;                // DATA - flags
    uint8_t chance_none = 0;           // NNAM - chance none
    struct Entry {
        uint16_t level = 0;            // INTV - level
        EditorID item_id;              // INAM - item ID
    };
    std::vector<Entry> entries;         // INAM + INTV pairs
};

struct LeveledCreatureRecord {
    EditorID editor_id;                 // NAME
    uint32_t flags = 0;                // DATA - flags
    uint8_t chance_none = 0;           // NNAM - chance none
    struct Entry {
        uint16_t level = 0;            // INTV - level
        EditorID creature_id;           // CNAM - creature ID
    };
    std::vector<Entry> entries;         // CNAM + INTV pairs
};

struct StartScriptRecord {
    EditorID editor_id;                 // DATA - script ID
    std::string data;                   // NAME - script data
    EditorID script_id;                 // NAME - script ID
};

// ─── WorldData is now in world_data.hpp ──────────────────────────────────

} // namespace keening::tes3
