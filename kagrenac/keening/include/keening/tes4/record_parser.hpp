/**
 * @file keening/include/keening/tes4/record_parser.hpp
 * @brief record parser.
 */

// keening/include/keening/tes4/record_parser.hpp
#pragma once

#include "keening/core/esm_reader.hpp"
#include "keening/tes4/records.hpp"
#include "keening/tes4/record_registry.hpp"

#include <cstring>
#include <functional>
#include <string>
#include <type_traits>
#include <vector>

namespace keening::tes4 {

/**
 * RecordParser — TES4 (Oblivion) ESM/ESP → WorldData.
 * parse_all() uses the TES4 record registry (single pass).
 * Unimplemented record types are retained by ESMReader and reported through
 * WorldData::unhandled_type_counts rather than being silently lost.
 */
class RecordParser {
public:
    RecordParser() = default;

    bool parse_all(const std::string& plugin_path, WorldData& world);
    bool parse_all(const ESMReader& reader, WorldData& world);
    /** Append one plugin layer to existing records and rebuild lookup indexes. */
    bool parse_layer(const ESMReader& reader, WorldData& world,
                     bool index_all_reference_parents = true);

    // World Building
    bool parse_worldspaces(const ESMReader& reader, std::vector<WorldspaceRecord>& out);
    bool parse_cells(const ESMReader& reader, std::vector<CellRecord>& out);
    bool parse_lands(const ESMReader& reader, std::vector<LandRecord>& out);
    bool parse_texture_sets(const ESMReader& reader, std::vector<TextureSetRecord>& out);
    bool parse_regions(const ESMReader& reader, std::vector<RegionRecord>& out);

    // Objects
    bool parse_statics(const ESMReader& reader, std::vector<StaticRecord>& out);
    bool parse_containers(const ESMReader& reader, std::vector<ContainerRecord>& out);
    bool parse_doors(const ESMReader& reader, std::vector<DoorRecord>& out);
    bool parse_activators(const ESMReader& reader, std::vector<ActivatorRecord>& out);
    bool parse_lights(const ESMReader& reader, std::vector<LightRecord>& out);

    // Items
    bool parse_weapons(const ESMReader& reader, std::vector<WeaponRecord>& out);
    bool parse_ammunition(const ESMReader& reader, std::vector<AmmunitionRecord>& out);
    bool parse_armors(const ESMReader& reader, std::vector<ArmorRecord>& out);
    bool parse_clothings(const ESMReader& reader, std::vector<ClothingRecord>& out);
    bool parse_books(const ESMReader& reader, std::vector<BookRecord>& out);
    bool parse_alchemies(const ESMReader& reader, std::vector<AlchemyRecord>& out);
    bool parse_ingredients(const ESMReader& reader, std::vector<IngredientRecord>& out);
    bool parse_misc(const ESMReader& reader, std::vector<MiscRecord>& out);
    bool parse_leveled_lists(const ESMReader& reader, std::vector<LeveledListRecord>& out);

    // Actors / character definitions
    bool parse_npcs(const ESMReader& reader, std::vector<NPCRecord>& out);
    bool parse_creatures(const ESMReader& reader, std::vector<CreatureRecord>& out);
    bool parse_classes(const ESMReader& reader, std::vector<ClassRecord>& out);
    bool parse_races(const ESMReader& reader, std::vector<RaceRecord>& out);
    bool parse_factions(const ESMReader& reader, std::vector<FactionRecord>& out);
    bool parse_birthsigns(const ESMReader& reader, std::vector<BirthsignRecord>& out);

    // Game Systems
    bool parse_gmst(const ESMReader& reader, std::vector<GMSTRecord>& out);
    bool parse_globals(const ESMReader& reader, std::vector<GlobalRecord>& out);
    bool parse_skills(const ESMReader& reader, std::vector<SkillRecord>& out);
    bool parse_magic_effects(const ESMReader& reader, std::vector<MagicEffectRecord>& out);
    bool parse_spells(const ESMReader& reader, std::vector<SpellRecord>& out);
    bool parse_enchantments(const ESMReader& reader, std::vector<EnchantmentRecord>& out);

    // Dialogue / quests
    bool parse_dialogue(const ESMReader& reader, std::vector<DialogueRecord>& out);
    bool parse_dialogue_infos(const ESMReader& reader, std::vector<DialogueInfoRecord>& out);
    bool parse_quests(const ESMReader& reader, std::vector<QuestRecord>& out);

    // Scripts / audio / extras
    bool parse_scripts(const ESMReader& reader, std::vector<ScriptRecord>& out);
    bool parse_sounds(const ESMReader& reader, std::vector<SoundRecord>& out);
    bool parse_sound_generators(const ESMReader& reader, std::vector<SoundGeneratorRecord>& out);
    bool parse_pathgrids(const ESMReader& reader, std::vector<PathgridRecord>& out);
    bool parse_ltex(const ESMReader& reader, std::vector<LtexRecord>& out);

    LtexAtlas generate_ltex_atlas(
        const std::vector<LtexRecord>& ltex_records,
        const std::string& output_dir,
        int max_atlas_size = 4096,
        std::function<void(float, const std::string&)> progress = nullptr);

    static void build_indexes(WorldData& world);

    // ─── Binary helpers (used by registry handlers) ────────────────
    static std::string read_string(const SubRecord* sub);
    static std::string read_string_at_offset(const SubRecord* sub, size_t offset);
    static Vector3 read_vector3(const SubRecord* sub, size_t offset = 0);
    static float read_float(const SubRecord* sub, size_t offset = 0);
    static int32_t read_int32(const SubRecord* sub, size_t offset = 0);
    static uint32_t read_uint32(const SubRecord* sub, size_t offset = 0);
    static uint16_t read_uint16(const SubRecord* sub, size_t offset = 0);
    static int16_t read_int16(const SubRecord* sub, size_t offset = 0);
    static uint8_t read_uint8(const SubRecord* sub, size_t offset = 0);
    static FormID read_script_id(const ESMRecord& record);
    static FormID read_formid(const SubRecord* sub, size_t offset = 0);

    template<typename T>
    static T read_value(const SubRecord* sub, size_t offset = 0);

    bool parse_full_reference(const SubRecord& ref_sub, CellReference& ref);

    // ─── Per-record ingest (registry + selective parse_*) ──────────
    bool ingest_worldspace(const ESMRecord& rec, std::vector<WorldspaceRecord>& out);
    bool ingest_cell(const ESMRecord& rec, std::vector<CellRecord>& out,
                     GameId game_id = GameId::Tes4);
    bool ingest_land(const ESMRecord& rec, std::vector<LandRecord>& out);
    bool ingest_texture_set(const ESMRecord& rec, std::vector<TextureSetRecord>& out);
    bool ingest_region(const ESMRecord& rec, std::vector<RegionRecord>& out);
    bool ingest_weather(const ESMRecord& rec, std::vector<WeatherRecord>& out);
    bool ingest_climate(const ESMRecord& rec, std::vector<ClimateRecord>& out);
    bool ingest_water(const ESMRecord& rec, std::vector<WaterRecord>& out);
    bool ingest_grass(const ESMRecord& rec, std::vector<GrassRecord>& out);
    bool ingest_tree(const ESMRecord& rec, std::vector<TreeRecord>& out);
    bool ingest_static(const ESMRecord& rec, std::vector<StaticRecord>& out);
    bool ingest_static_collection(const ESMRecord& rec, std::vector<StaticCollectionRecord>& out);
    bool ingest_movable_static(const ESMRecord& rec, std::vector<MovableStaticRecord>& out);
    bool ingest_form_list(const ESMRecord& rec, std::vector<FormListRecord>& out);
    bool ingest_key_item(const ESMRecord& rec, std::vector<KeyItemRecord>& out);
    bool ingest_furniture(const ESMRecord& rec, std::vector<FurnitureRecord>& out);
    bool ingest_container(const ESMRecord& rec, std::vector<ContainerRecord>& out);
    bool ingest_door(const ESMRecord& rec, std::vector<DoorRecord>& out);
    bool ingest_activator(const ESMRecord& rec, std::vector<ActivatorRecord>& out);
    bool ingest_light(const ESMRecord& rec, std::vector<LightRecord>& out);
    bool ingest_weapon(const ESMRecord& rec, std::vector<WeaponRecord>& out,
                       GameId game_id = GameId::Tes4);
    bool ingest_ammunition(const ESMRecord& rec, std::vector<AmmunitionRecord>& out,
                           GameId game_id);
    bool ingest_armor(const ESMRecord& rec, std::vector<ArmorRecord>& out,
                      GameId game_id = GameId::Tes4);
    bool ingest_armor_addon(const ESMRecord& rec, std::vector<ArmorAddonRecord>& out);
    bool ingest_eyes(const ESMRecord& rec, std::vector<EyesRecord>& out);
    bool ingest_head_part(const ESMRecord& rec, std::vector<HeadPartRecord>& out);
    bool ingest_body_part_data(const ESMRecord& rec, std::vector<BodyPartDataRecord>& out);
    bool ingest_impact_dataset(const ESMRecord& rec, std::vector<ImpactDatasetRecord>& out);
    bool ingest_impact(const ESMRecord& rec, std::vector<ImpactRecord>& out);
    bool ingest_hair(const ESMRecord& rec, std::vector<HairRecord>& out);
    bool ingest_clothing(const ESMRecord& rec, std::vector<ClothingRecord>& out,
                         GameId game_id = GameId::Tes4);
    bool ingest_book(const ESMRecord& rec, std::vector<BookRecord>& out,
                     GameId game_id = GameId::Tes4);
    bool ingest_alchemy(const ESMRecord& rec, std::vector<AlchemyRecord>& out,
                        GameId game_id = GameId::Tes4);
    bool ingest_ingredient(const ESMRecord& rec, std::vector<IngredientRecord>& out);
    bool ingest_misc(const ESMRecord& rec, std::vector<MiscRecord>& out);
    bool ingest_leveled_list(const ESMRecord& rec, std::vector<LeveledListRecord>& out,
                             GameId game_id = GameId::Tes4);

    bool ingest_npc(const ESMRecord& rec, std::vector<NPCRecord>& out,
                    GameId game_id = GameId::Tes4);
    bool ingest_creature(const ESMRecord& rec, std::vector<CreatureRecord>& out,
                         GameId game_id = GameId::Tes4);
    bool ingest_class(const ESMRecord& rec, std::vector<ClassRecord>& out);
    bool ingest_race(const ESMRecord& rec, std::vector<RaceRecord>& out,
                     GameId game = GameId::Unknown);
    bool ingest_faction(const ESMRecord& rec, std::vector<FactionRecord>& out);
    bool ingest_birthsign(const ESMRecord& rec, std::vector<BirthsignRecord>& out);

    bool ingest_gmst(const ESMRecord& rec, std::vector<GMSTRecord>& out);
    bool ingest_global(const ESMRecord& rec, std::vector<GlobalRecord>& out);
    bool ingest_skill(const ESMRecord& rec, std::vector<SkillRecord>& out);
    bool ingest_magic_effect(const ESMRecord& rec, std::vector<MagicEffectRecord>& out);
    bool ingest_spell(const ESMRecord& rec, std::vector<SpellRecord>& out);
    bool ingest_enchantment(const ESMRecord& rec, std::vector<EnchantmentRecord>& out);

    bool ingest_dialogue(const ESMRecord& rec, std::vector<DialogueRecord>& out,
                         GameId game_id = GameId::Tes4);
    bool ingest_dialogue_info(const ESMRecord& rec, std::vector<DialogueInfoRecord>& out,
                              GameId game_id = GameId::Tes4);
    bool ingest_quest(const ESMRecord& rec, std::vector<QuestRecord>& out,
                      GameId game_id = GameId::Tes4);

    bool ingest_script(const ESMRecord& rec, std::vector<ScriptRecord>& out);
    bool ingest_sound(const ESMRecord& rec, std::vector<SoundRecord>& out);
    bool ingest_sound_generator(const ESMRecord& rec, std::vector<SoundGeneratorRecord>& out);
    bool ingest_pathgrid(const ESMRecord& rec, std::vector<PathgridRecord>& out);
    bool ingest_navmesh(const ESMRecord& rec, std::vector<NavmeshRecord>& out);
    bool ingest_idle_animation(const ESMRecord& rec, std::vector<IdleAnimationRecord>& out);
    bool ingest_note(const ESMRecord& rec, std::vector<NoteRecord>& out);
    bool ingest_terminal(const ESMRecord& rec, std::vector<TerminalRecord>& out);
    bool ingest_idle_marker(const ESMRecord& rec, std::vector<IdleMarkerRecord>& out);
    bool ingest_actor_value_info(const ESMRecord& rec, std::vector<ActorValueInfoRecord>& out);
    bool ingest_voice_type(const ESMRecord& rec, std::vector<VoiceTypeRecord>& out);
    bool ingest_animated_object(const ESMRecord& rec, std::vector<AnimatedObjectRecord>& out);
    bool ingest_ltex(const ESMRecord& rec, std::vector<LtexRecord>& out);

    // Placed references — attach into parent CELL via rec.parent_form_id
    bool ingest_refr(const ESMRecord& rec, WorldData& world);
    bool ingest_achr(const ESMRecord& rec, WorldData& world);
    bool ingest_acre(const ESMRecord& rec, WorldData& world);

    bool ingest_package(const ESMRecord& rec, std::vector<PackageRecord>& out);
    bool parse_packages(const ESMReader& reader, std::vector<PackageRecord>& out);
};


template<typename T>
T RecordParser::read_value(const SubRecord* sub, size_t offset) {
    if (!sub || offset > sub->data.size() || sizeof(T) > sub->data.size() - offset) return T{};
    uint64_t raw = 0;
    for (size_t byte = 0; byte < sizeof(T); ++byte)
        raw |= static_cast<uint64_t>(sub->data[offset + byte]) << (byte * 8);

    if constexpr (std::is_floating_point_v<T>) {
        static_assert(sizeof(T) == sizeof(uint32_t), "TES4 float fields are 32-bit");
        const uint32_t bits = static_cast<uint32_t>(raw);
        T out{};
        // NDK r25 libc++ <bit> does not declare std::bit_cast. The integer was
        // assembled little-endian above; copy its object representation.
        std::memcpy(&out, &bits, sizeof(T));
        return out;
    } else {
        static_assert(std::is_integral_v<T> && sizeof(T) <= sizeof(uint64_t));
        using Unsigned = std::make_unsigned_t<T>;
        const Unsigned value = static_cast<Unsigned>(raw);
        if constexpr (std::is_signed_v<T>) {
            T out{};
            std::memcpy(&out, &value, sizeof(T));
            return out;
        } else {
            return value;
        }
    }
}

} // namespace keening::tes4
