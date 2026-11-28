/**
 * @file keening/src/tes3/record_registry.cpp
 * @brief tes3 record registry.
 */

// keening/src/tes3/record_registry.cpp
// TES3 fourCC → handler table. Single-pass dispatch into WorldData.
#include "keening/tes3/record_registry.hpp"
#include "keening/tes3/record_parser.hpp"

namespace keening::tes3 {

namespace {

Tes3RecordRegistry build_tes3_registry() {
    Tes3RecordRegistry reg;

    auto add = [&](const char* type, auto fn) {
        reg.add(type, [fn](const ESMRecord& rec, ParseContext& ctx) -> bool {
            return fn(ctx.parser, rec, ctx.world);
        });
    };

    // World
    add("LAND", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_land(r, w.lands);
    });
    add("CELL", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_cell(r, w.cells);
    });
    add("LTEX", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_ltex(r, w.ltex);
    });
    add("REGN", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_region(r, w.regions);
    });
    add("PGRD", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_pathgrid(r, w.pathgrids);
    });

    // Objects
    add("STAT", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_static(r, w.statics);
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
    add("WEAP", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_weapon(r, w.weapons);
    });
    add("ARMO", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_armor(r, w.armors);
    });
    add("CLOT", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_clothing(r, w.clothings);
    });
    add("BOOK", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_book(r, w.books);
    });
    add("ALCH", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_alchemy(r, w.alchemies);
    });
    add("INGR", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_ingredient(r, w.ingredients);
    });
    add("MISC", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_misc(r, w.misc_items);
    });
    add("KEY", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_key(r, w.keys);
    });
    // Some plugins use KEY_ 
    add("KEY_", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_key(r, w.keys);
    });
    add("APPA", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_apparatus(r, w.apparatuses);
    });
    add("REPA", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_repair(r, w.repair_items);
    });
    add("LOCK", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_lockpick(r, w.lockpicks);
    });
    add("PROB", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_probe(r, w.probes);
    });

    // Characters / actors
    add("NPC_", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_npc(r, w.npcs);
    });
    add("CREA", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_creature(r, w.creatures);
    });
    add("CLAS", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_class(r, w.classes);
    });
    add("RACE", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_race(r, w.races);
    });
    add("FACT", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_faction(r, w.factions);
    });
    add("BSGN", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_birthsign(r, w.birthsigns);
    });
    add("BODY", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_body_part(r, w.body_parts);
    });
    add("LEVI", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_leveled_item(r, w.leveled_items);
    });
    add("LEVC", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_leveled_creature(r, w.leveled_creatures);
    });

    // Data
    add("GMST", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_gmst(r, w.gmst);
    });
    add("GLOB", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_global(r, w.globals);
    });
    add("SKIL", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_skill(r, w.skills);
    });
    add("MGEF", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_magic_effect(r, w.magic_effects);
    });
    add("SPEL", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_spell(r, w.spells);
    });
    add("ENCH", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_enchantment(r, w.enchantments);
    });

    // Dialogue / quest
    add("DIAL", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_dialogue(r, w.dialogues);
    });
    // INFO follows its parent DIAL. Type 4 (Journal) → journals only; else dialogue_infos.
    add("INFO", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        constexpr int kJournal = 4;
        if (p.last_dial_type == kJournal)
            return p.ingest_journal(r, w.journals);
        return p.ingest_dialogue_info(r, w.dialogue_infos);
    });
    add("JOUR", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_journal(r, w.journals);
    });
    add("QUST", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_quest(r, w.quests);
    });

    // Scripts / audio
    add("SCPT", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_script(r, w.scripts);
    });
    add("SSCR", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_start_script(r, w.start_scripts);
    });
    add("SOUN", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_sound(r, w.sounds);
    });
    add("SNDG", [](RecordParser& p, const ESMRecord& r, WorldData& w) {
        return p.ingest_sound_generator(r, w.sound_generators);
    });

    return reg;
}

} // namespace

const Tes3RecordRegistry& tes3_record_registry() {
    static const Tes3RecordRegistry reg = build_tes3_registry();
    return reg;
}

} // namespace keening::tes3
