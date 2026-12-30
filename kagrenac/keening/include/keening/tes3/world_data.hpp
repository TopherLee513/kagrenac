/**
 * @file keening/include/keening/tes3/world_data.hpp
 * @brief Decoded TES3 world collections and lookup indexes.
 */

// keening/include/keening/tes3/world_data.hpp
#pragma once

#include "keening/tes3/records.hpp"
#include "keening/core/types.hpp"
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

namespace keening::tes3 {

struct GameSettings {
    // Time
    float timescale = 30.0f;
    float days_per_month = 30.0f;
    float months_per_year = 12.0f;
    
    // Weather
    float fog_distance = 0.8f;
    float fog_density = 0.0f;
    float cloud_speed = 1.0f;
    
    // Water
    float water_alpha = 0.5f;
    float water_reflectivity = 0.8f;
    float water_wave_speed = 1.0f;
    
    // Combat
    float combat_hit_chance = 0.8f;
    float combat_damage_multiplier = 1.0f;
    float armor_rating_multiplier = 1.0f;
    
    // Magic
    float spell_cost_multiplier = 1.0f;
    float magicka_regen_rate = 1.0f;
    float enchantment_chance = 0.8f;
    
    // NPC
    float npc_detection_radius = 800.0f;
    float npc_hearing_radius = 400.0f;
    float npc_aggression_range = 200.0f;
    
    // UI
    float ui_scale = 1.0f;
    bool show_compass = true;
    bool show_health_bar = true;
    bool show_magicka_bar = true;
    bool show_fatigue_bar = true;
};

struct WorldData {
    // Exact source records. The semantic vectors below are derived views;
    // retaining these records makes export lossless even for unknown/future TES3 types.
    // Lossless source representation. The header record is separate because
    // TES3 stores HEDR/MAST/DATA before the ordinary record stream.
    keening::ESMRecord raw_header_record;
    std::vector<keening::ESMRecord> raw_records;
    /**
     * Source-plugin boundaries into `raw_records`, in load order. Each range
     * preserves the complete header and raw records, including unknown
     * record/subrecord types, for lossless per-plugin export and provenance.
     */
    struct PluginLayer {
        std::string path;
        std::string name;
        keening::ESMRecord header_record;
        keening::HEDRData header;
        size_t first_record = 0;
        size_t record_count = 0;
    };
    std::vector<PluginLayer> plugin_layers;
    keening::HEDRData header;
    // World Building
    std::vector<LandRecord> lands;
    std::vector<CellRecord> cells;
    std::vector<LtexRecord> ltex;
    std::vector<RegionRecord> regions;
    std::vector<PathGridRecord> pathgrids;
    
    // Objects
    std::vector<StaticRecord> statics;
    std::vector<ContainerRecord> containers;
    std::vector<DoorRecord> doors;
    std::vector<ActivatorRecord> activators;
    std::vector<LightRecord> lights;
    
    // Items
    std::vector<WeaponRecord> weapons;
    std::vector<ArmorRecord> armors;
    std::vector<ClothingRecord> clothings;
    std::vector<BookRecord> books;
    std::vector<AlchemyRecord> alchemies;
    std::vector<IngredientRecord> ingredients;
    std::vector<MiscRecord> misc_items;
    std::vector<KeyRecord> keys;
    std::vector<ApparatusRecord> apparatuses;
    std::vector<RepairItemRecord> repair_items;
    std::vector<LockpickRecord> lockpicks;
    std::vector<ProbeRecord> probes;
    std::vector<BodyPartRecord> body_parts;
    std::vector<LeveledItemRecord> leveled_items;
    std::vector<LeveledCreatureRecord> leveled_creatures;
    std::vector<StartScriptRecord> start_scripts;
    
    // Characters
    std::vector<NPCRecord> npcs;
    std::vector<CreatureRecord> creatures;
    std::vector<ClassRecord> classes;
    std::vector<RaceRecord> races;
    std::vector<FactionRecord> factions;
    std::vector<BirthsignRecord> birthsigns;
    
    // Game Systems
    std::vector<GMSTRecord> gmst;
    std::vector<GlobalRecord> globals;
    std::vector<SkillRecord> skills;
    std::vector<AttributeRecord> attributes;
    std::vector<MagicEffectRecord> magic_effects;
    std::vector<SpellRecord> spells;
    std::vector<EnchantmentRecord> enchantments;
    
    // Dialogue
    std::vector<DialogueRecord> dialogues;
    std::vector<DialogueInfoRecord> dialogue_infos;
    std::vector<JournalRecord> journals;
    std::vector<QuestRecord> quests;
    
    // Scripting
    std::vector<ScriptRecord> scripts;
    
    // Audio
    std::vector<SoundRecord> sounds;
    std::vector<SoundGeneratorRecord> sound_generators;
    
    // Lookup maps
    std::unordered_map<std::string, LandRecord*> lands_by_grid;
    std::unordered_map<std::string, CellRecord*> cells_by_name;
    std::unordered_map<std::string, StaticRecord*> statics_by_id;
    std::unordered_map<std::string, NPCRecord*> npcs_by_id;
    std::unordered_map<std::string, WeaponRecord*> weapons_by_id;
    std::unordered_map<std::string, ArmorRecord*> armors_by_id;
    std::unordered_map<std::string, CreatureRecord*> creatures_by_id;
    std::unordered_map<std::string, ContainerRecord*> containers_by_id;
    std::unordered_map<std::string, DoorRecord*> doors_by_id;
    std::unordered_map<std::string, ScriptRecord*> scripts_by_id;
    std::map<std::string, std::vector<CellReference*>> refs_by_object;
    
    // Counts
    size_t total_records = 0;
    size_t total_objects = 0;
    size_t total_items = 0;
    size_t total_characters = 0;
    
    // Extended data
    GameSettings game_settings;
    std::string ini_path;
    
    // Sky data
    struct SkyData {
        std::string texture_path;
        float rotation_speed = 0.001f;
        float star_density = 1.0f;
        float moon_size = 1.0f;
        float sun_size = 1.0f;
        std::vector<std::string> layers;
    };
    SkyData sky;
    
    // SFX data
    struct SFXData {
        std::map<std::string, std::string> sounds;
        float master_volume = 1.0f;
        float music_volume = 0.8f;
        float sfx_volume = 1.0f;
        float voice_volume = 0.9f;
    };
    SFXData sfx;
};

} // namespace keening::tes3
