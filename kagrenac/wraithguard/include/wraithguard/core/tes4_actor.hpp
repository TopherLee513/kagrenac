#pragma once

#include <keening/tes4/records.hpp>

#include <cstdint>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace wraithguard::tes4 {

enum class ActorKind : std::uint8_t {
    Npc,
    Creature,
};

/** Engine-neutral actor data copied from a TES4-family base record. */
struct ActorDefinition {
    ActorKind kind = ActorKind::Npc;
    keening::tes4::FormID form_id = 0;
    std::string editor_id;
    std::string display_name;
    std::string model_path;
    keening::tes4::FormID script_id = 0;
    keening::tes4::FormID race_id = 0;
    keening::tes4::FormID class_id = 0;
    keening::tes4::FormID death_item_id = 0;
    keening::tes4::FormID template_id = 0;
    keening::tes4::FormID combat_style_id = 0;
    keening::tes4::FormID body_part_data_id = 0;
    float base_scale = 1.0f;
    bool has_base_scale = false;
    std::uint32_t configuration_flags = 0;
    std::uint32_t ai_flags = 0;
    std::uint32_t ai_services = 0;
    std::vector<std::pair<keening::tes4::FormID, std::int32_t>> inventory;
    std::vector<keening::tes4::FormID> spells;
    std::vector<keening::tes4::AIPackage> ai_packages;
    std::vector<keening::tes4::NPCFactionMembership> factions;
    std::vector<keening::tes4::FormID> head_parts;
    keening::tes4::FormID hair_id = 0;
    std::vector<keening::tes4::FormID> eye_ids;
    // Keep all decoded record fields available to downstream adapters. The
    // normalized members above are the stable cross-game access surface.
    std::variant<keening::tes4::NPCRecord, keening::tes4::CreatureRecord> source_record;
};

struct ActorModelPart {
    enum class Kind : std::uint8_t { Body, Head, Hair, Armor };
    Kind kind = Kind::Body;
    keening::tes4::FormID source_form_id = 0;
    std::uint32_t part_index = 0;
    std::string model_path;
    keening::tes4::FormID inventory_item_form_id = 0;
    std::uint32_t biped_flags = 0;
};

/** Race- and NPC-selected model paths for an unarmored TES4-family actor. */
struct ActorAppearance {
    bool female = false;
    std::vector<ActorModelPart> model_parts;
    // ARMO inventory items resolved through BIPL -> FLST -> ARMA. NPC_ does
    // not identify the equipped subset, so adapters receive candidates and
    // slot masks rather than an asserted final outfit.
    std::vector<ActorModelPart> armor_candidates;
    std::vector<std::string> eye_texture_paths;
    std::vector<keening::tes4::FormID> unresolved_form_ids;
};

ActorDefinition actor_definition(const keening::tes4::NPCRecord& record);
ActorDefinition actor_definition(const keening::tes4::CreatureRecord& record);
ActorAppearance resolve_npc_appearance(const keening::tes4::WorldData& world,
                                       const keening::tes4::NPCRecord& record);

} // namespace wraithguard::tes4
