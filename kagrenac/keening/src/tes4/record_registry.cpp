/**
 * @file keening/src/tes4/record_registry.cpp
 * @brief record registry.
 */

// keening/src/tes4/record_registry.cpp
// TES4 fourCC → handler table. Single-pass dispatch into WorldData.
#include "keening/tes4/record_registry.hpp"
#include "keening/tes4/record_parser.hpp"

namespace keening::tes4 {

namespace {

Tes4RecordRegistry build_tes4_registry() {
    Tes4RecordRegistry reg;

    auto add = [&](const char* type, auto fn) {
        reg.add(type, [fn](const ESMRecord& rec, ParseContext& ctx) -> bool {
            return fn(ctx.parser, rec, ctx.world);
        });
    };

    // World
    add("WRLD", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_worldspace(r, w.worldspaces);
    });
    reg.add("CELL", [](const ESMRecord& r, ParseContext& ctx) {
        return ctx.parser.ingest_cell(r, ctx.world.cells, ctx.game_id);
    });
    add("LAND", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_land(r, w.lands);
    });
    add("TXST", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_texture_set(r, w.texture_sets);
    });
    add("REGN", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_region(r, w.regions);
    });
    add("WTHR", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_weather(r, w.weathers);
    });
    add("CLMT", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_climate(r, w.climates);
    });
    add("WATR", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_water(r, w.waters);
    });
    add("GRAS", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_grass(r, w.grasses);
    });
    add("TREE", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_tree(r, w.trees);
    });

    // Objects
    add("STAT", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_static(r, w.statics);
    });
    add("SCOL", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_static_collection(r, w.static_collections);
    });
    add("MSTT", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_movable_static(r, w.movable_statics);
    });
    add("FLST", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_form_list(r, w.form_lists);
    });
    add("KEYM", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_key_item(r, w.key_items);
    });
    add("FURN", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_furniture(r, w.furniture);
    });
    add("CONT", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_container(r, w.containers);
    });
    add("DOOR", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_door(r, w.doors);
    });
    add("ACTI", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_activator(r, w.activators);
    });
    add("LIGH", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_light(r, w.lights);
    });

    // Items
    reg.add("WEAP", [](const ESMRecord& r, ParseContext& ctx) {
        return ctx.parser.ingest_weapon(r, ctx.world.weapons, ctx.game_id);
    });
    reg.add("AMMO", [](const ESMRecord& r, ParseContext& ctx) {
        return ctx.parser.ingest_ammunition(r, ctx.world.ammunition, ctx.game_id);
    });
    reg.add("ARMO", [](const ESMRecord& r, ParseContext& ctx) {
        return ctx.parser.ingest_armor(r, ctx.world.armors, ctx.game_id);
    });
    add("ARMA", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_armor_addon(r, w.armor_addons);
    });
    add("EYES", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_eyes(r, w.eyes);
    });
    add("HDPT", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_head_part(r, w.head_parts);
    });
    add("BPTD", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_body_part_data(r, w.body_part_data);
    });
    add("IPDS", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_impact_dataset(r, w.impact_datasets);
    });
    add("IPCT", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_impact(r, w.impacts);
    });
    add("HAIR", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_hair(r, w.hairs);
    });
    reg.add("CLOT", [](const ESMRecord& r, ParseContext& ctx) {
        return ctx.parser.ingest_clothing(r, ctx.world.clothings, ctx.game_id);
    });
    reg.add("BOOK", [](const ESMRecord& r, ParseContext& ctx) {
        return ctx.parser.ingest_book(r, ctx.world.books, ctx.game_id);
    });

    // Game systems
    add("GMST", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_gmst(r, w.gmst);
    });
    add("GLOB", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_global(r, w.globals);
    });
    add("SPEL", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_spell(r, w.spells);
    });
    add("ENCH", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_enchantment(r, w.enchantments);
    });

    // Extra items
    reg.add("ALCH", [](const ESMRecord& r, ParseContext& ctx) {
        return ctx.parser.ingest_alchemy(r, ctx.world.alchemies, ctx.game_id);
    });
    add("INGR", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_ingredient(r, w.ingredients);
    });
    add("MISC", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_misc(r, w.misc_items);
    });
    for (const char* type : {"LVLC", "LVLI", "LVLN", "LVSP"}) {
        reg.add(type, [](const ESMRecord& r, ParseContext& ctx) {
            return ctx.parser.ingest_leveled_list(r, ctx.world.leveled_lists, ctx.game_id);
        });
    }

    // Actors
    reg.add("NPC_", [](const ESMRecord& r, ParseContext& ctx) {
        return ctx.parser.ingest_npc(r, ctx.world.npcs, ctx.game_id);
    });
    reg.add("CREA", [](const ESMRecord& r, ParseContext& ctx) {
        return ctx.parser.ingest_creature(r, ctx.world.creatures, ctx.game_id);
    });
    add("CLAS", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_class(r, w.classes);
    });
    reg.add("RACE", [](const ESMRecord& r, ParseContext& ctx) {
        return ctx.parser.ingest_race(r, ctx.world.races, ctx.game_id);
    });
    add("FACT", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_faction(r, w.factions);
    });
    add("BSGN", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_birthsign(r, w.birthsigns);
    });

    // Skills / magic data
    add("SKIL", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_skill(r, w.skills);
    });
    add("MGEF", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_magic_effect(r, w.magic_effects);
    });

    // Dialogue / quests
    reg.add("DIAL", [](const ESMRecord& r, ParseContext& ctx) {
        return ctx.parser.ingest_dialogue(r, ctx.world.dialogues, ctx.game_id);
    });
    reg.add("INFO", [](const ESMRecord& r, ParseContext& ctx) {
        return ctx.parser.ingest_dialogue_info(r, ctx.world.dialogue_infos, ctx.game_id);
    });
    reg.add("QUST", [](const ESMRecord& r, ParseContext& ctx) {
        return ctx.parser.ingest_quest(r, ctx.world.quests, ctx.game_id);
    });

    // Scripts / audio / world extras
    add("SCPT", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_script(r, w.scripts);
    });
    add("SOUN", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_sound(r, w.sounds);
    });
    add("SNDG", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_sound_generator(r, w.sound_generators);
    });
    add("PGRD", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_pathgrid(r, w.pathgrids);
    });
    add("NAVM", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_navmesh(r, w.navmeshes);
    });
    add("IDLE", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_idle_animation(r, w.idle_animations);
    });
    add("NOTE", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_note(r, w.notes);
    });
    add("TERM", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_terminal(r, w.terminals);
    });
    add("IDLM", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_idle_marker(r, w.idle_markers);
    });
    add("AVIF", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_actor_value_info(r, w.actor_value_info);
    });
    add("VTYP", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_voice_type(r, w.voice_types);
    });
    add("ANIO", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_animated_object(r, w.animated_objects);
    });
    add("LTEX", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_ltex(r, w.ltex);
    });

    // Placed objects / actors (require CELL GRUP parent_form_id from ESMReader)
    add("REFR", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_refr(r, w);
    });
    add("ACHR", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_achr(r, w);
    });
    add("ACRE", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_acre(r, w);
    });
    add("PACK", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_package(r, w.packages);
    });

    return reg;
}

} // namespace

const Tes4RecordRegistry& tes4_record_registry() {
    static const Tes4RecordRegistry reg = build_tes4_registry();
    return reg;
}

} // namespace keening::tes4
