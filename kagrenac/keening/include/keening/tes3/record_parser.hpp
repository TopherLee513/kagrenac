/**
 * @file keening/include/keening/tes3/record_parser.hpp
 * @brief record parser.
 */

// keening/include/keening/tes3/record_parser.hpp
#pragma once

#include "keening/core/esm_reader.hpp"
#include "keening/tes3/records.hpp"
#include "keening/tes3/world_data.hpp"
#include "keening/tes3/record_registry.hpp"

#include <functional>
#include <string>
#include <vector>

namespace keening::tes3 {

/**
 * RecordParser — full TES3 (Morrowind) ESM/ESP → WorldData.
 * parse_all() uses the TES3 record registry (single pass over records).
 * Individual parse_* methods remain for selective loading.
 */
class RecordParser {
public:
    RecordParser() = default;

    bool parse_all(const std::string& plugin_path, WorldData& world);
    bool parse_all(const ESMReader& reader, WorldData& world);

    /** Parse TES3 plugins in the supplied order, retaining each source layer. */
    bool parse_load_order(const std::vector<std::string>& plugin_paths, WorldData& world,
                          std::string* error = nullptr);

    /** Write every retained source plugin to output_dir using its original filename. */
    bool save_load_order(const WorldData& world, const std::string& output_dir,
                         std::string* error = nullptr) const;

    /**
     * Append one plugin layer to an existing WorldData for load-order builds.
     * Defer indexes while composing several layers and call build_indexes()
     * once after the final layer has been applied.
     */
    bool parse_layer(const ESMReader& reader, WorldData& world, bool rebuild_indexes = true);

    bool parse_lands(const ESMReader& reader, std::vector<LandRecord>& out);
    bool parse_cells(const ESMReader& reader, std::vector<CellRecord>& out);
    bool parse_ltex(const ESMReader& reader, std::vector<LtexRecord>& out);
    bool parse_regions(const ESMReader& reader, std::vector<RegionRecord>& out);
    bool parse_pathgrids(const ESMReader& reader, std::vector<PathGridRecord>& out);

    bool parse_statics(const ESMReader& reader, std::vector<StaticRecord>& out);
    bool parse_containers(const ESMReader& reader, std::vector<ContainerRecord>& out);
    bool parse_doors(const ESMReader& reader, std::vector<DoorRecord>& out);
    bool parse_activators(const ESMReader& reader, std::vector<ActivatorRecord>& out);
    bool parse_lights(const ESMReader& reader, std::vector<LightRecord>& out);

    bool parse_weapons(const ESMReader& reader, std::vector<WeaponRecord>& out);
    bool parse_armors(const ESMReader& reader, std::vector<ArmorRecord>& out);
    bool parse_clothings(const ESMReader& reader, std::vector<ClothingRecord>& out);
    bool parse_books(const ESMReader& reader, std::vector<BookRecord>& out);
    bool parse_alchemies(const ESMReader& reader, std::vector<AlchemyRecord>& out);
    bool parse_ingredients(const ESMReader& reader, std::vector<IngredientRecord>& out);
    bool parse_misc(const ESMReader& reader, std::vector<MiscRecord>& out);
    bool parse_keys(const ESMReader& reader, std::vector<KeyRecord>& out);
    bool parse_apparatuses(const ESMReader& reader, std::vector<ApparatusRecord>& out);
    bool parse_repair_items(const ESMReader& reader, std::vector<RepairItemRecord>& out);
    bool parse_lockpicks(const ESMReader& reader, std::vector<LockpickRecord>& out);
    bool parse_probes(const ESMReader& reader, std::vector<ProbeRecord>& out);

    bool parse_npcs(const ESMReader& reader, std::vector<NPCRecord>& out);
    bool parse_creatures(const ESMReader& reader, std::vector<CreatureRecord>& out);
    bool parse_classes(const ESMReader& reader, std::vector<ClassRecord>& out);
    bool parse_races(const ESMReader& reader, std::vector<RaceRecord>& out);
    bool parse_factions(const ESMReader& reader, std::vector<FactionRecord>& out);
    bool parse_birthsigns(const ESMReader& reader, std::vector<BirthsignRecord>& out);
    bool parse_body_parts(const ESMReader& reader, std::vector<BodyPartRecord>& out);
    bool parse_leveled_items(const ESMReader& reader, std::vector<LeveledItemRecord>& out);
    bool parse_leveled_creatures(const ESMReader& reader, std::vector<LeveledCreatureRecord>& out);

    bool parse_gmst(const ESMReader& reader, std::vector<GMSTRecord>& out);
    bool parse_globals(const ESMReader& reader, std::vector<GlobalRecord>& out);
    bool parse_skills(const ESMReader& reader, std::vector<SkillRecord>& out);
    bool parse_magic_effects(const ESMReader& reader, std::vector<MagicEffectRecord>& out);
    bool parse_spells(const ESMReader& reader, std::vector<SpellRecord>& out);
    bool parse_enchantments(const ESMReader& reader, std::vector<EnchantmentRecord>& out);

    bool parse_dialogue(const ESMReader& reader, std::vector<DialogueRecord>& out);
    bool parse_dialogue_infos(const ESMReader& reader, std::vector<DialogueInfoRecord>& out);
    bool parse_journals(const ESMReader& reader, std::vector<JournalRecord>& out);
    bool parse_quests(const ESMReader& reader, std::vector<QuestRecord>& out);

    bool parse_scripts(const ESMReader& reader, std::vector<ScriptRecord>& out);
    bool parse_start_scripts(const ESMReader& reader, std::vector<StartScriptRecord>& out);
    bool parse_sounds(const ESMReader& reader, std::vector<SoundRecord>& out);
    bool parse_sound_generators(const ESMReader& reader, std::vector<SoundGeneratorRecord>& out);

    LtexAtlas generate_ltex_atlas(
        const std::vector<LtexRecord>& ltex_records,
        const std::string& output_dir,
        int max_atlas_size = 4096,
        std::function<void(float, const std::string&)> progress = nullptr);

    static void build_indexes(WorldData& world);

    // ─── Shared binary helpers (used by registry handlers) ─────────
    std::string read_string(const SubRecord* sub);
    Vector3 read_vector3(const SubRecord* sub, size_t offset = 0);
    float read_float(const SubRecord* sub, size_t offset = 0);
    int32_t read_int32(const SubRecord* sub, size_t offset = 0);
    uint32_t read_uint32(const SubRecord* sub, size_t offset = 0);
    uint16_t read_uint16(const SubRecord* sub, size_t offset = 0);
    int16_t read_int16(const SubRecord* sub, size_t offset = 0);
    uint8_t read_uint8(const SubRecord* sub, size_t offset = 0);

    template<typename T>
    T read_value(const SubRecord* sub, size_t offset = 0);

    void parse_inventory(const ESMRecord& rec, std::vector<std::pair<EditorID, int32_t>>& inv);
    void parse_ai_data(const ESMRecord& rec, NPCRecord& actor);
    void parse_container_items(const ESMRecord& rec, std::vector<ContainerItem>& items);
    void parse_spell_effects(const ESMRecord& rec, const char* sub_type, std::vector<SpellEffect>& effects);
    void parse_cell_references(const ESMRecord& rec, CellRecord& cell);
    void parse_full_reference(const ESMRecord& rec, CellReference& ref);

    // ─── Per-record ingest (registry + selective parse_*) ──────────
    bool ingest_land(const ESMRecord& rec, std::vector<LandRecord>& out);
    bool ingest_cell(const ESMRecord& rec, std::vector<CellRecord>& out);
    bool ingest_ltex(const ESMRecord& rec, std::vector<LtexRecord>& out);
    bool ingest_region(const ESMRecord& rec, std::vector<RegionRecord>& out);
    bool ingest_pathgrid(const ESMRecord& rec, std::vector<PathGridRecord>& out);
    bool ingest_static(const ESMRecord& rec, std::vector<StaticRecord>& out);
    bool ingest_container(const ESMRecord& rec, std::vector<ContainerRecord>& out);
    bool ingest_door(const ESMRecord& rec, std::vector<DoorRecord>& out);
    bool ingest_activator(const ESMRecord& rec, std::vector<ActivatorRecord>& out);
    bool ingest_light(const ESMRecord& rec, std::vector<LightRecord>& out);
    bool ingest_weapon(const ESMRecord& rec, std::vector<WeaponRecord>& out);
    bool ingest_armor(const ESMRecord& rec, std::vector<ArmorRecord>& out);
    bool ingest_clothing(const ESMRecord& rec, std::vector<ClothingRecord>& out);
    bool ingest_book(const ESMRecord& rec, std::vector<BookRecord>& out);
    bool ingest_alchemy(const ESMRecord& rec, std::vector<AlchemyRecord>& out);
    bool ingest_ingredient(const ESMRecord& rec, std::vector<IngredientRecord>& out);
    bool ingest_misc(const ESMRecord& rec, std::vector<MiscRecord>& out);
    bool ingest_key(const ESMRecord& rec, std::vector<KeyRecord>& out);
    bool ingest_apparatus(const ESMRecord& rec, std::vector<ApparatusRecord>& out);
    bool ingest_repair(const ESMRecord& rec, std::vector<RepairItemRecord>& out);
    bool ingest_lockpick(const ESMRecord& rec, std::vector<LockpickRecord>& out);
    bool ingest_probe(const ESMRecord& rec, std::vector<ProbeRecord>& out);
    bool ingest_npc(const ESMRecord& rec, std::vector<NPCRecord>& out);
    bool ingest_creature(const ESMRecord& rec, std::vector<CreatureRecord>& out);
    bool ingest_class(const ESMRecord& rec, std::vector<ClassRecord>& out);
    bool ingest_race(const ESMRecord& rec, std::vector<RaceRecord>& out);
    bool ingest_faction(const ESMRecord& rec, std::vector<FactionRecord>& out);
    bool ingest_birthsign(const ESMRecord& rec, std::vector<BirthsignRecord>& out);
    bool ingest_body_part(const ESMRecord& rec, std::vector<BodyPartRecord>& out);
    bool ingest_leveled_item(const ESMRecord& rec, std::vector<LeveledItemRecord>& out);
    bool ingest_leveled_creature(const ESMRecord& rec, std::vector<LeveledCreatureRecord>& out);
    bool ingest_gmst(const ESMRecord& rec, std::vector<GMSTRecord>& out);
    bool ingest_global(const ESMRecord& rec, std::vector<GlobalRecord>& out);
    bool ingest_skill(const ESMRecord& rec, std::vector<SkillRecord>& out);
    bool ingest_magic_effect(const ESMRecord& rec, std::vector<MagicEffectRecord>& out);
    bool ingest_spell(const ESMRecord& rec, std::vector<SpellRecord>& out);
    bool ingest_enchantment(const ESMRecord& rec, std::vector<EnchantmentRecord>& out);
    bool ingest_dialogue(const ESMRecord& rec, std::vector<DialogueRecord>& out);
    bool ingest_dialogue_info(const ESMRecord& rec, std::vector<DialogueInfoRecord>& out);
    bool ingest_journal(const ESMRecord& rec, std::vector<JournalRecord>& out);
    bool ingest_quest(const ESMRecord& rec, std::vector<QuestRecord>& out);
    bool ingest_script(const ESMRecord& rec, std::vector<ScriptRecord>& out);
    bool ingest_start_script(const ESMRecord& rec, std::vector<StartScriptRecord>& out);
    bool ingest_sound(const ESMRecord& rec, std::vector<SoundRecord>& out);
    bool ingest_sound_generator(const ESMRecord& rec, std::vector<SoundGeneratorRecord>& out);

    /** Set during DIAL ingest; used to route INFO exclusively to journals vs dialogue. */
    int last_dial_type = -1;
    /** Parent DIAL editor ID for following INFO records in the TES3 stream. */
    EditorID last_dial_topic_id;
};


} // namespace keening::tes3
