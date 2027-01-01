/**
 * @file keening/src/tes3/record_serializer.cpp
 * @brief record serializer.
 */

// keening/src/tes3/record_serializer.cpp
#include "console_output.hpp"
#include "keening/tes3/record_serializer.hpp"
#include <nlohmann/json.hpp>
#include <fstream>
#include <map>
#include <filesystem>
#include <iostream>

namespace keening {

// ─── LandRecord ────────────────────────────────────────────────────────────

json RecordSerializer::land_to_json(const tes3::LandRecord& land) {
    json j;
    j["grid_x"] = land.grid_x;
    j["grid_y"] = land.grid_y;
    j["flags"] = land.flags;
    j["height_offset"] = land.height_offset;
    j["has_heights"] = land.has_heights;
    j["has_normals"] = land.has_normals;
    j["has_colors"] = land.has_colors;
    j["has_textures"] = land.has_textures;
    j["has_world_map"] = land.has_world_map;
    
    if (land.has_heights) {
        j["heights"] = land.heights;
        j["height_trailer"] = land.height_trailer;
        j["heightmap"] = land.heightmap;
    }
    if (land.has_normals) {
        j["normals"] = land.normals;
    }
    if (land.has_colors) {
        j["colors"] = land.colors;
    }
    if (land.has_textures) {
        j["texture_indices"] = land.texture_indices;
    }
    if (land.has_world_map) {
        j["world_map"] = land.world_map;
    }
    return j;
}

bool RecordSerializer::land_from_json(const json& j, tes3::LandRecord& land) {
    try {
        land.grid_x = j.value("grid_x", 0);
        land.grid_y = j.value("grid_y", 0);
        land.flags = j.value("flags", 0);
        land.height_offset = j.value("height_offset", 0.0f);
        land.has_heights = j.value("has_heights", false);
        land.has_normals = j.value("has_normals", false);
        land.has_colors = j.value("has_colors", false);
        land.has_textures = j.value("has_textures", false);
        land.has_world_map = j.value("has_world_map", false);
        
        land.height_trailer = {};
        if (land.has_heights && j.contains("height_trailer")) {
            const auto& trailer = j.at("height_trailer");
            if (!trailer.is_array() || trailer.size() != land.height_trailer.size()) return false;
            for (size_t i = 0; i < trailer.size(); ++i) {
                if (!trailer[i].is_number_integer()) return false;
                const auto value = trailer[i].get<uint64_t>();
                if (value > 255) return false;
                land.height_trailer[i] = static_cast<uint8_t>(value);
            }
        }
        if (land.has_heights && j.contains("heights")) {
            land.heights = j["heights"].get<std::vector<int8_t>>();
            land.heightmap = j["heightmap"].get<std::vector<float>>();
        }
        if (land.has_normals && j.contains("normals")) {
            land.normals = j["normals"].get<std::vector<int8_t>>();
        }
        if (land.has_colors && j.contains("colors")) {
            land.colors = j["colors"].get<std::vector<uint8_t>>();
        }
        if (land.has_textures && j.contains("texture_indices")) {
            land.texture_indices = j["texture_indices"].get<std::vector<uint16_t>>();
        }
        if (land.has_world_map && j.contains("world_map")) {
            land.world_map = j["world_map"].get<std::vector<int8_t>>();
        }
        return true;
    } catch (...) {
        return false;
    }
}

// ─── CellRecord ────────────────────────────────────────────────────────────

json RecordSerializer::cell_to_json(const tes3::CellRecord& cell) {
    json j;
    j["editor_id"] = cell.editor_id;
    j["flags"] = cell.flags;
    j["is_interior"] = cell.is_interior;
    j["has_water"] = cell.has_water;
    j["illegal_to_sleep"] = cell.illegal_to_sleep;
    j["behave_like_exterior"] = cell.behave_like_exterior;
    j["grid_x"] = cell.grid_x;
    j["grid_y"] = cell.grid_y;
    j["region"] = cell.region;
    j["water_height"] = cell.water_height;
    j["has_water_height"] = cell.has_water_height;
    j["ambient_color"] = cell.ambient_color;
    j["sunlight_color"] = cell.sunlight_color;
    j["fog_color"] = cell.fog_color;
    j["fog_density"] = cell.fog_density;
    j["has_ambient"] = cell.has_ambient;
    
    json refs = json::array();
    for (const auto& ref : cell.references) {
        json r;
        r["object_id"] = ref.object_id;
        r["marker_purpose"] = static_cast<int>(ref.marker_purpose);
        r["position"] = {ref.position.x, ref.position.y, ref.position.z};
        r["rotation"] = {ref.rotation.x, ref.rotation.y, ref.rotation.z};
        r["scale"] = ref.scale;
        r["has_scale"] = ref.has_scale;
        refs.push_back(r);
    }
    j["references"] = refs;
    
    return j;
}

bool RecordSerializer::cell_from_json(const json& j, tes3::CellRecord& cell) {
    try {
        cell.editor_id = j.value("editor_id", "");
        cell.flags = j.value("flags", 0);
        cell.is_interior = j.value("is_interior", true);
        cell.has_water = j.value("has_water", false);
        cell.illegal_to_sleep = j.value("illegal_to_sleep", false);
        cell.behave_like_exterior = j.value("behave_like_exterior", false);
        cell.grid_x = j.value("grid_x", 0);
        cell.grid_y = j.value("grid_y", 0);
        cell.region = j.value("region", "");
        cell.water_height = j.value("water_height", 0.0f);
        cell.has_water_height = j.value("has_water_height", false);
        cell.ambient_color = j.value("ambient_color", 0x404040);
        cell.sunlight_color = j.value("sunlight_color", 0xFFFFFF);
        cell.fog_color = j.value("fog_color", 0x808080);
        cell.fog_density = j.value("fog_density", 0.0f);
        cell.has_ambient = j.value("has_ambient", false);
        
        if (j.contains("references") && j["references"].is_array()) {
            cell.references.clear();
            for (const auto& r : j["references"]) {
                tes3::CellReference ref;
                ref.object_id = r.value("object_id", "");
                ref.marker_purpose = tes3::editor_marker_purpose(ref.object_id);
                if (r.contains("position") && r["position"].is_array()) {
                    ref.position.x = r["position"][0].get<float>();
                    ref.position.y = r["position"][1].get<float>();
                    ref.position.z = r["position"][2].get<float>();
                }
                if (r.contains("rotation") && r["rotation"].is_array()) {
                    ref.rotation.x = r["rotation"][0].get<float>();
                    ref.rotation.y = r["rotation"][1].get<float>();
                    ref.rotation.z = r["rotation"][2].get<float>();
                }
                ref.scale = r.value("scale", 1.0f);
                ref.has_scale = r.value("has_scale", false);
                cell.references.push_back(ref);
            }
        }
        return true;
    } catch (...) {
        return false;
    }
}

// ─── NPCRecord ─────────────────────────────────────────────────────────────

json RecordSerializer::npc_to_json(const tes3::NPCRecord& npc) {
    json j;
    j["editor_id"] = npc.editor_id;
    j["display_name"] = npc.display_name;
    j["model_path"] = npc.model_path;
    j["script_id"] = npc.script_id;
    j["race_id"] = npc.race_id;
    j["head_id"] = npc.head_id;
    j["hair_id"] = npc.hair_id;
    j["class_id"] = npc.class_id;
    j["faction_id"] = npc.faction_id;
    j["flags"] = npc.flags;
    j["female"] = npc.female;
    
    j["attributes"] = {
        {"level", npc.attributes.level},
        {"health", npc.attributes.health},
        {"magicka", npc.attributes.magicka},
        {"fatigue", npc.attributes.fatigue},
        {"strength", npc.attributes.strength},
        {"intelligence", npc.attributes.intelligence},
        {"willpower", npc.attributes.willpower},
        {"agility", npc.attributes.agility},
        {"speed", npc.attributes.speed},
        {"endurance", npc.attributes.endurance},
        {"personality", npc.attributes.personality},
        {"luck", npc.attributes.luck}
    };
    
    j["skills"] = npc.skills;
    j["ai_flags"] = npc.ai_flags;
    j["ai_services"] = npc.ai_services;
    j["ai_hello"] = npc.ai_hello;
    j["ai_fight"] = npc.ai_fight;
    j["ai_flee"] = npc.ai_flee;
    j["ai_alarm"] = npc.ai_alarm;
    j["death_item"] = npc.death_item;
    j["parent"] = npc.parent;
    j["combat_style"] = npc.combat_style;
    
    json packages = json::array();
    for (const auto& pkg : npc.ai_packages) {
        json p;
        p["type"] = static_cast<int>(pkg.type);
        p["distance"] = pkg.distance;
        p["duration"] = pkg.duration;
        p["target_position"] = {pkg.target_position.x, pkg.target_position.y, pkg.target_position.z};
        p["target_id"] = pkg.target_id;
        p["cell_name"] = pkg.cell_name;
        p["time_of_day"] = pkg.time_of_day;
        p["idle_chances"] = pkg.idle_chances;
        p["repeat"] = pkg.repeat;
        packages.push_back(p);
    }
    j["ai_packages"] = packages;
    
    json inv = json::array();
    for (const auto& item : npc.inventory) {
        inv.push_back({{"id", item.first}, {"count", item.second}});
    }
    j["inventory"] = inv;
    
    return j;
}

bool RecordSerializer::npc_from_json(const json& j, tes3::NPCRecord& npc) {
    try {
        npc.editor_id = j.value("editor_id", "");
        npc.display_name = j.value("display_name", "");
        npc.model_path = j.value("model_path", "");
        npc.script_id = j.value("script_id", "");
        npc.race_id = j.value("race_id", "");
        npc.head_id = j.value("head_id", "");
        npc.hair_id = j.value("hair_id", "");
        npc.class_id = j.value("class_id", "");
        npc.faction_id = j.value("faction_id", "");
        npc.flags = j.value("flags", 0u);
        npc.female = j.value("female", (npc.flags & 0x1u) != 0);
        
        if (j.contains("attributes")) {
            const auto& a = j["attributes"];
            npc.attributes.level = a.value("level", 1);
            npc.attributes.health = a.value("health", 100);
            npc.attributes.magicka = a.value("magicka", 100);
            npc.attributes.fatigue = a.value("fatigue", 100);
            npc.attributes.strength = a.value("strength", 50);
            npc.attributes.intelligence = a.value("intelligence", 50);
            npc.attributes.willpower = a.value("willpower", 50);
            npc.attributes.agility = a.value("agility", 50);
            npc.attributes.speed = a.value("speed", 50);
            npc.attributes.endurance = a.value("endurance", 50);
            npc.attributes.personality = a.value("personality", 50);
            npc.attributes.luck = a.value("luck", 50);
        }
        
        if (j.contains("skills") && j["skills"].is_array()) {
            const auto& skills = j["skills"];
            for (size_t i = 0; i < skills.size() && i < 27; ++i) {
                npc.skills[i] = skills[i].get<int32_t>();
            }
        }
        
        npc.ai_flags = j.value("ai_flags", 0);
        npc.ai_services = j.value("ai_services", 0);
        npc.ai_hello = j.value("ai_hello", 0);
        npc.ai_fight = j.value("ai_fight", 30);
        npc.ai_flee = j.value("ai_flee", 30);
        npc.ai_alarm = j.value("ai_alarm", 0);
        npc.death_item = j.value("death_item", "");
        npc.parent = j.value("parent", "");
        npc.combat_style = j.value("combat_style", "");
        
        if (j.contains("ai_packages") && j["ai_packages"].is_array()) {
            npc.ai_packages.clear();
            for (const auto& p : j["ai_packages"]) {
                tes3::AIPackage pkg;
                pkg.type = static_cast<tes3::AIPackage::Type>(p.value("type", 0));
                pkg.distance = p.value("distance", 0.0f);
                pkg.duration = p.value("duration", 0.0f);
                if (p.contains("target_position") && p["target_position"].is_array()) {
                    pkg.target_position.x = p["target_position"][0].get<float>();
                    pkg.target_position.y = p["target_position"][1].get<float>();
                    pkg.target_position.z = p["target_position"][2].get<float>();
                }
                pkg.target_id = p.value("target_id", "");
                pkg.cell_name = p.value("cell_name", "");
                pkg.time_of_day = p.value("time_of_day", uint8_t{0});
                if (p.contains("idle_chances") && p["idle_chances"].is_array()) {
                    for (size_t i = 0; i < pkg.idle_chances.size() && i < p["idle_chances"].size(); ++i)
                        pkg.idle_chances[i] = p["idle_chances"][i].get<uint8_t>();
                }
                pkg.repeat = p.value("repeat", false);
                npc.ai_packages.push_back(pkg);
            }
        }
        
        if (j.contains("inventory") && j["inventory"].is_array()) {
            npc.inventory.clear();
            for (const auto& item : j["inventory"]) {
                npc.inventory.push_back({
                    item.value("id", ""),
                    item.value("count", 1)
                });
            }
        }
        
        return true;
    } catch (...) {
        return false;
    }
}

// ─── WeaponRecord ──────────────────────────────────────────────────────────

json RecordSerializer::weapon_to_json(const tes3::WeaponRecord& weapon) {
    json j;
    j["editor_id"] = weapon.editor_id;
    j["model_path"] = weapon.model_path;
    j["texture_path"] = weapon.texture_path;
    j["icon_path"] = weapon.icon_path;
    j["weight"] = weapon.weight;
    j["value"] = weapon.value;
    j["health"] = weapon.health;
    j["speed"] = weapon.speed;
    j["reach"] = weapon.reach;
    j["enchantment"] = weapon.enchantment;
    j["chop_min"] = weapon.chop_min;
    j["chop_max"] = weapon.chop_max;
    j["slash_min"] = weapon.slash_min;
    j["slash_max"] = weapon.slash_max;
    j["thrust_min"] = weapon.thrust_min;
    j["thrust_max"] = weapon.thrust_max;
    j["flags"] = weapon.flags;
    j["weapon_type"] = weapon.weapon_type;
    j["display_name"] = weapon.display_name;
    j["projectile"] = weapon.projectile;
    j["enchantment_id"] = weapon.enchantment_id;
    j["script_id"] = weapon.script_id;
    return j;
}

bool RecordSerializer::weapon_from_json(const json& j, tes3::WeaponRecord& weapon) {
    try {
        weapon.editor_id = j.value("editor_id", "");
        weapon.model_path = j.value("model_path", "");
        weapon.texture_path = j.value("texture_path", "");
        weapon.icon_path = j.value("icon_path", "");
        weapon.weight = j.value("weight", 0.0f);
        weapon.value = j.value("value", 0.0f);
        weapon.health = j.value("health", 0);
        weapon.speed = j.value("speed", 0.0f);
        weapon.reach = j.value("reach", 0.0f);
        weapon.enchantment = j.value("enchantment", 0);
        weapon.chop_min = j.value("chop_min", 0);
        weapon.chop_max = j.value("chop_max", 0);
        weapon.slash_min = j.value("slash_min", 0);
        weapon.slash_max = j.value("slash_max", 0);
        weapon.thrust_min = j.value("thrust_min", 0);
        weapon.thrust_max = j.value("thrust_max", 0);
        weapon.flags = j.value("flags", 0u);
        weapon.weapon_type = static_cast<uint16_t>(j.value("weapon_type", 0u));
        weapon.display_name = j.value("display_name", "");
        weapon.projectile = j.value("projectile", "");
        weapon.enchantment_id = j.value("enchantment_id", "");
        weapon.script_id = j.value("script_id", "");
        return true;
    } catch (...) {
        return false;
    }
}

// ─── ArmorRecord ───────────────────────────────────────────────────────────

json RecordSerializer::armor_to_json(const tes3::ArmorRecord& armor) {
    json j;
    j["editor_id"] = armor.editor_id;
    j["model_path"] = armor.model_path;
    j["texture_path"] = armor.texture_path;
    j["icon_path"] = armor.icon_path;
    j["weight"] = armor.weight;
    j["value"] = armor.value;
    j["health"] = armor.health;
    j["armor_value"] = armor.armor_value;
    j["enchantment"] = armor.enchantment;
    j["flags"] = armor.flags;
    j["enchantment_id"] = armor.enchantment_id;
    j["body_part"] = armor.body_part;
    j["armor_type"] = armor.armor_type;
    j["script_id"] = armor.script_id;
    j["display_name"] = armor.display_name;
    j["body_parts"] = json::array();
    for (const auto& part : armor.body_parts) {
        j["body_parts"].push_back({{"index", part.index}, {"male_model", part.male_model},
            {"female_model", part.female_model}});
    }
    return j;
}

bool RecordSerializer::armor_from_json(const json& j, tes3::ArmorRecord& armor) {
    try {
        armor.editor_id = j.value("editor_id", "");
        armor.model_path = j.value("model_path", "");
        armor.texture_path = j.value("texture_path", "");
        armor.icon_path = j.value("icon_path", "");
        armor.weight = j.value("weight", 0.0f);
        armor.value = j.value("value", 0.0f);
        armor.health = j.value("health", 0);
        armor.armor_value = j.value("armor_value", 0);
        armor.enchantment = j.value("enchantment", 0);
        armor.flags = j.value("flags", 0u);
        armor.enchantment_id = j.value("enchantment_id", "");
        armor.body_part = j.value("body_part", 0);
        armor.armor_type = j.value("armor_type", 0);
        armor.script_id = j.value("script_id", "");
        armor.display_name = j.value("display_name", "");
        if (j.contains("body_parts") && j["body_parts"].is_array()) {
            for (const auto& item : j["body_parts"]) {
                tes3::ArmorRecord::BodyPart part;
                part.index = item.value("index", 0u);
                part.male_model = item.value("male_model", "");
                part.female_model = item.value("female_model", "");
                armor.body_parts.push_back(std::move(part));
            }
        }
        return true;
    } catch (...) {
        return false;
    }
}

// ─── StaticRecord ──────────────────────────────────────────────────────────

json RecordSerializer::static_to_json(const tes3::StaticRecord& stat) {
    json j;
    j["editor_id"] = stat.editor_id;
    j["model_path"] = stat.model_path;
    j["display_name"] = stat.display_name;
    return j;
}

bool RecordSerializer::static_from_json(const json& j, tes3::StaticRecord& stat) {
    try {
        stat.editor_id = j.value("editor_id", "");
        stat.model_path = j.value("model_path", "");
        stat.display_name = j.value("display_name", "");
        return true;
    } catch (...) {
        return false;
    }
}

// ─── GMSTRecord ────────────────────────────────────────────────────────────

json RecordSerializer::gmst_to_json(const tes3::GMSTRecord& gmst) {
    json j;
    j["editor_id"] = gmst.editor_id;
    j["type"] = static_cast<int>(gmst.type);
    switch (gmst.type) {
        case tes3::GMSTRecord::String:
            j["value"] = gmst.string_value;
            break;
        case tes3::GMSTRecord::Integer:
            j["value"] = gmst.int_value;
            break;
        case tes3::GMSTRecord::Float:
            j["value"] = gmst.float_value;
            break;
    }
    return j;
}

bool RecordSerializer::gmst_from_json(const json& j, tes3::GMSTRecord& gmst) {
    try {
        gmst.editor_id = j.value("editor_id", "");
        gmst.type = static_cast<tes3::GMSTRecord::Type>(j.value("type", 0));
        switch (gmst.type) {
            case tes3::GMSTRecord::String:
                gmst.string_value = j.value("value", "");
                break;
            case tes3::GMSTRecord::Integer:
                gmst.int_value = j.value("value", 0);
                break;
            case tes3::GMSTRecord::Float:
                gmst.float_value = j.value("value", 0.0f);
                break;
        }
        return true;
    } catch (...) {
        return false;
    }
}

json RecordSerializer::faction_to_json(const tes3::FactionRecord& faction) {
    json ranks = json::array();
    for (const auto& rank : faction.ranks) {
        ranks.push_back({
            {"name", rank.name},
            {"advancement", rank.advancement},
            {"attribute_requirements", rank.attribute_requirements},
            {"skill_requirements", rank.skill_requirements},
            {"skill1_requirement", rank.skill1_requirement},
            {"skill2_requirement", rank.skill2_requirement},
            {"faction_reputation_requirement", rank.faction_reputation_requirement},
        });
    }
    return json{
        {"editor_id", faction.editor_id},
        {"display_name", faction.display_name},
        {"ranks", std::move(ranks)},
        {"flags", faction.flags},
        {"hidden", faction.hidden},
        {"favored_attributes", faction.favored_attributes},
        {"faction_skills", faction.faction_skills},
        {"faction_relations", faction.faction_relations},
        {"reaction_faction", faction.reaction_faction},
        {"reaction_value", faction.reaction_value},
    };
}

bool RecordSerializer::faction_from_json(const json& j, tes3::FactionRecord& faction) {
    try {
        tes3::FactionRecord restored;
        restored.editor_id = j.value("editor_id", "");
        restored.display_name = j.value("display_name", "");
        restored.flags = j.value("flags", 0);
        restored.hidden = j.value("hidden", restored.flags);
        restored.reaction_faction = j.value("reaction_faction", "");
        restored.reaction_value = j.value("reaction_value", 0);
        if (j.contains("favored_attributes"))
            restored.favored_attributes = j.at("favored_attributes").get<std::array<int32_t, 2>>();
        if (j.contains("faction_skills"))
            restored.faction_skills = j.at("faction_skills").get<std::array<int32_t, 7>>();
        if (j.contains("faction_relations"))
            restored.faction_relations = j.at("faction_relations")
                .get<std::map<tes3::EditorID, int32_t>>();
        if (j.contains("ranks")) {
            for (const auto& value : j.at("ranks")) {
                tes3::FactionRank rank;
                rank.name = value.value("name", "");
                rank.advancement = value.value("advancement", 0);
                rank.attribute_requirements = value.value("attribute_requirements", std::vector<int32_t>{});
                rank.skill_requirements = value.value("skill_requirements", std::vector<int32_t>{});
                rank.skill1_requirement = value.value("skill1_requirement", 0);
                rank.skill2_requirement = value.value("skill2_requirement", 0);
                rank.faction_reputation_requirement = value.value(
                    "faction_reputation_requirement", value.value("reaction", 0));
                restored.ranks.push_back(std::move(rank));
            }
        }
        faction = std::move(restored);
        return true;
    } catch (const json::exception&) {
        return false;
    }
}

// ─── WorldData ─────────────────────────────────────────────────────────────

json RecordSerializer::world_to_json(const tes3::WorldData& world) {
    json j;
    
    j["lands"] = to_json_array(world.lands);
    j["cells"] = to_json_array(world.cells);
    j["ltex"] = to_json_array(world.ltex);
    j["statics"] = to_json_array(world.statics);
    j["npcs"] = to_json_array(world.npcs);
    j["gmst"] = to_json_array(world.gmst);
    j["weapons"] = to_json_array(world.weapons);
    j["armors"] = to_json_array(world.armors);
    j["containers"] = to_json_array(world.containers);
    j["doors"] = to_json_array(world.doors);
    j["activators"] = to_json_array(world.activators);
    j["lights"] = to_json_array(world.lights);
    j["books"] = to_json_array(world.books);
    j["alchemies"] = to_json_array(world.alchemies);
    j["ingredients"] = to_json_array(world.ingredients);
    j["misc_items"] = to_json_array(world.misc_items);
    j["keys"] = to_json_array(world.keys);
    j["creatures"] = to_json_array(world.creatures);
    j["classes"] = to_json_array(world.classes);
    j["races"] = to_json_array(world.races);
    j["factions"] = to_json_array(world.factions);
    j["birthsigns"] = to_json_array(world.birthsigns);
    j["globals"] = to_json_array(world.globals);
    j["skills"] = to_json_array(world.skills);
    j["attributes"] = to_json_array(world.attributes);
    j["magic_effects"] = to_json_array(world.magic_effects);
    j["spells"] = to_json_array(world.spells);
    j["enchantments"] = to_json_array(world.enchantments);
    j["dialogues"] = to_json_array(world.dialogues);
    j["dialogue_infos"] = to_json_array(world.dialogue_infos);
    j["journals"] = to_json_array(world.journals);
    j["quests"] = to_json_array(world.quests);
    j["scripts"] = to_json_array(world.scripts);
    j["sounds"] = to_json_array(world.sounds);
    j["sound_generators"] = to_json_array(world.sound_generators);
    
    j["stats"] = {
        {"total_records", world.total_records},
        {"total_objects", world.total_objects},
        {"total_items", world.total_items},
        {"total_characters", world.total_characters}
    };
    
    return j;
}

bool RecordSerializer::world_from_json(const json& j, tes3::WorldData& world) {
    try {
        if (j.contains("lands")) from_json_array(j["lands"], world.lands);
        if (j.contains("cells")) from_json_array(j["cells"], world.cells);
        if (j.contains("ltex")) from_json_array(j["ltex"], world.ltex);
        if (j.contains("statics")) from_json_array(j["statics"], world.statics);
        if (j.contains("npcs")) from_json_array(j["npcs"], world.npcs);
        if (j.contains("gmst")) from_json_array(j["gmst"], world.gmst);
        if (j.contains("weapons")) from_json_array(j["weapons"], world.weapons);
        if (j.contains("armors")) from_json_array(j["armors"], world.armors);
        if (j.contains("containers")) from_json_array(j["containers"], world.containers);
        if (j.contains("doors")) from_json_array(j["doors"], world.doors);
        if (j.contains("activators")) from_json_array(j["activators"], world.activators);
        if (j.contains("lights")) from_json_array(j["lights"], world.lights);
        if (j.contains("books")) from_json_array(j["books"], world.books);
        if (j.contains("alchemies")) from_json_array(j["alchemies"], world.alchemies);
        if (j.contains("ingredients")) from_json_array(j["ingredients"], world.ingredients);
        if (j.contains("misc_items")) from_json_array(j["misc_items"], world.misc_items);
        if (j.contains("keys")) from_json_array(j["keys"], world.keys);
        if (j.contains("creatures")) from_json_array(j["creatures"], world.creatures);
        if (j.contains("classes")) from_json_array(j["classes"], world.classes);
        if (j.contains("races")) from_json_array(j["races"], world.races);
        if (j.contains("factions")) from_json_array(j["factions"], world.factions);
        if (j.contains("birthsigns")) from_json_array(j["birthsigns"], world.birthsigns);
        if (j.contains("globals")) from_json_array(j["globals"], world.globals);
        if (j.contains("skills")) from_json_array(j["skills"], world.skills);
        if (j.contains("attributes")) from_json_array(j["attributes"], world.attributes);
        if (j.contains("magic_effects")) from_json_array(j["magic_effects"], world.magic_effects);
        if (j.contains("spells")) from_json_array(j["spells"], world.spells);
        if (j.contains("enchantments")) from_json_array(j["enchantments"], world.enchantments);
        if (j.contains("dialogues")) from_json_array(j["dialogues"], world.dialogues);
        if (j.contains("dialogue_infos")) from_json_array(j["dialogue_infos"], world.dialogue_infos);
        if (j.contains("journals")) from_json_array(j["journals"], world.journals);
        if (j.contains("quests")) from_json_array(j["quests"], world.quests);
        if (j.contains("scripts")) from_json_array(j["scripts"], world.scripts);
        if (j.contains("sounds")) from_json_array(j["sounds"], world.sounds);
        if (j.contains("sound_generators")) from_json_array(j["sound_generators"], world.sound_generators);
        return true;
    } catch (...) {
        return false;
    }
}

bool RecordSerializer::save_world_to_file(const tes3::WorldData& world, const std::string& path) {
    std::ofstream file(path);
    if (!file.is_open()) return false;
    json j = world_to_json(world);
    file << j.dump(2);
    return true;
}

bool RecordSerializer::load_world_from_file(const std::string& path, tes3::WorldData& world) {
    std::ifstream file(path);
    if (!file.is_open()) return false;
    json j;
    try {
        file >> j;
    } catch (...) {
        return false;
    }
    return world_from_json(j, world);
}


// ─── Door / Activator / Light / Container / LTEX / Region / Sound / Script ─

json RecordSerializer::door_to_json(const tes3::DoorRecord& r) {
    json j;
    j["editor_id"] = r.editor_id;
    j["model_path"] = r.model_path;
    j["open_delay"] = r.open_delay;
    j["flags"] = r.flags;
    j["teleport_destination"] = r.teleport_destination;
    j["script_id"] = r.script_id;
    j["sound_open"] = r.sound_open;
    j["sound_close"] = r.sound_close;
    j["lock_id"] = r.lock_id;
    j["lock_level"] = r.lock_level;
    j["key_id"] = r.key_id;
    j["trap_id"] = r.trap_id;
    j["destination_cell"] = r.destination_cell;
    j["destination_position"] = {r.destination_position.x, r.destination_position.y, r.destination_position.z};
    return j;
}

json RecordSerializer::activator_to_json(const tes3::ActivatorRecord& r) {
    json j;
    j["editor_id"] = r.editor_id;
    j["model_path"] = r.model_path;
    j["script_id"] = r.script_id;
    j["sound_id"] = r.sound_id;
    j["display_name"] = r.display_name;
    return j;
}

json RecordSerializer::light_to_json(const tes3::LightRecord& r) {
    json j;
    j["editor_id"] = r.editor_id;
    j["model_path"] = r.model_path;
    j["texture_path"] = r.texture_path;
    j["flags"] = r.flags;
    j["radius"] = r.radius;
    j["color"] = {r.color.r, r.color.g, r.color.b};
    j["time"] = r.time;
    j["weight"] = r.weight;
    j["value"] = r.value;
    j["script_id"] = r.script_id;
    j["sound_id"] = r.sound_id;
    return j;
}

bool RecordSerializer::light_from_json(const json& j, tes3::LightRecord& r) {
    try {
        r.editor_id = j.value("editor_id", "");
        r.model_path = j.value("model_path", "");
        r.texture_path = j.value("texture_path", "");
        r.flags = j.value("flags", 0u);
        r.radius = j.value("radius", 0.0f);
        r.time = j.value("time", 0.0f);
        r.weight = j.value("weight", 0.0f);
        r.value = j.value("value", 0.0f);
        r.script_id = j.value("script_id", "");
        r.sound_id = j.value("sound_id", "");
        if (j.contains("color") && j["color"].is_array() && j["color"].size() >= 3) {
            r.color.r = j["color"][0].get<float>();
            r.color.g = j["color"][1].get<float>();
            r.color.b = j["color"][2].get<float>();
        }
        return true;
    } catch (...) {
        return false;
    }
}

json RecordSerializer::container_to_json(const tes3::ContainerRecord& r) {
    json j;
    j["editor_id"] = r.editor_id;
    j["model_path"] = r.model_path;
    j["flags"] = r.flags;
    j["weight"] = r.weight;
    j["capacity"] = r.capacity;
    j["organic"] = r.organic;
    j["script_id"] = r.script_id;
    json items = json::array();
    for (const auto& it : r.items) {
        items.push_back({{"item_id", it.item_id}, {"count", it.count},
                         {"restocking", it.restocking}, {"is_organic", it.is_organic}});
    }
    j["items"] = std::move(items);
    return j;
}

json RecordSerializer::ltex_to_json(const tes3::LtexRecord& r) {
    return json{
        {"editor_id", r.editor_id},
        {"index", r.index},
        {"texture_path", r.texture_path}
    };
}

json RecordSerializer::region_to_json(const tes3::RegionRecord& r) {
    json j;
    j["editor_id"] = r.editor_id;
    j["display_name"] = r.display_name;
    j["weather_list"] = r.weather_list;
    j["climate_temperature"] = r.climate_temperature;
    j["climate_humidity"] = r.climate_humidity;
    j["climate_cloudiness"] = r.climate_cloudiness;
    j["map_name"] = r.map_name;
    j["sounds"] = r.sounds;
    j["sound_chances"] = r.sound_chances;
    return j;
}

json RecordSerializer::sound_to_json(const tes3::SoundRecord& r) {
    return json{
        {"editor_id", r.editor_id},
        {"display_name", r.display_name},
        {"sound_path", r.sound_path},
        {"flags", r.flags},
        {"max_distance", r.max_distance},
        {"min_distance", r.min_distance},
        {"volume", r.volume},
        {"volume_byte", r.volume_byte},
        {"min_range", r.min_range},
        {"max_range", r.max_range}
    };
}

json RecordSerializer::script_to_json(const tes3::ScriptRecord& r) {
    json j;
    j["editor_id"] = r.editor_id;
    j["script_flags"] = r.script_flags;
    j["script_type"] = r.script_type;
    j["num_variables"] = r.num_variables;
    j["num_refs"] = r.num_refs;
    j["num_shorts"] = r.num_shorts;
    j["num_longs"] = r.num_longs;
    j["num_floats"] = r.num_floats;
    j["script_data_size"] = r.script_data_size;
    j["local_variable_size"] = r.local_variable_size;
    j["variables"] = json::array();
    for (const auto& variable : r.variables) {
        j["variables"].push_back({{"name", variable.name}, {"type", variable.type},
            {"index", variable.index}, {"value", variable.value}});
    }
    j["source_code"] = r.source_code;
    j["references"] = r.references;
    // Compiled bytecode: length only in semantic export (not hex dump)
    j["bytecode_size"] = r.bytecode.size();
    return j;
}

size_t RecordSerializer::export_world_semantic_dir(const tes3::WorldData& world,
                                                   const std::string& out_dir,
                                                   const std::string& type_filter) {
    /**
     * Layout (shared by tools / Morroweb / future Godot bake):
     *
     *   <out_dir>/
     *     manifest.json
     *     indexes/exterior.json
     *     indexes/interior.json
     *     defs/STAT.json, DOOR.json, …
     *     exterior/<x>_<y>/cell.json + land.bin [+ land_meta.json]
     *     interior/<sanitized_cell_id>/cell.json
     *
     * LAND bulk arrays are written as binary (KLND v1), not as giant JSON.
     */
    namespace fs = std::filesystem;
    fs::create_directories(out_dir);
    size_t total = 0;

    auto want = [&](const char* name) {
        return type_filter.empty() || type_filter == name;
    };

    auto safe_dump = [](std::ofstream& ofs, const json& j) {
        try {
            ofs << j.dump(2);
        } catch (const nlohmann::json::exception&) {
            ofs.clear();
            ofs.seekp(0);
            ofs << j.dump(2, ' ', true, json::error_handler_t::replace);
        }
    };

    auto sanitize = [](std::string s) {
        for (char& c : s) {
            if (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' ||
                c == '"' || c == '<' || c == '>' || c == '|' || c == '\0')
                c = '_';
        }
        while (!s.empty() && (s.back() == ' ' || s.back() == '.')) s.pop_back();
        if (s.empty()) s = "_unnamed";
        // Cap path component length for Android / Windows
        if (s.size() > 120) s.resize(120);
        return s;
    };

    auto write_def_group = [&](const char* type_name, const json& arr) {
        if (!want(type_name)) return;
        if (!arr.is_array() || arr.empty()) return;
        fs::path defs = fs::path(out_dir) / "defs";
        fs::create_directories(defs);
        fs::path file = defs / (std::string(type_name) + ".json");
        json root{{"type", type_name}, {"count", arr.size()}, {"semantic", true}, {"records", arr}};
        std::ofstream ofs(file);
        if (!ofs) return;
        safe_dump(ofs, root);
        total += arr.size();
        kagrenac::console_output() << "  defs/" << type_name << " -> " << file.string()
                  << " (" << arr.size() << ")\n";
    };

    // ── defs (non-spatial) ────────────────────────────────────────────
    write_def_group("LTEX", to_json_array(world.ltex));
    write_def_group("REGN", to_json_array(world.regions));
    write_def_group("STAT", to_json_array(world.statics));
    write_def_group("CONT", to_json_array(world.containers));
    write_def_group("DOOR", to_json_array(world.doors));
    write_def_group("ACTI", to_json_array(world.activators));
    write_def_group("LIGH", to_json_array(world.lights));
    write_def_group("WEAP", to_json_array(world.weapons));
    write_def_group("ARMO", to_json_array(world.armors));
    write_def_group("NPC_", to_json_array(world.npcs));
    write_def_group("GMST", to_json_array(world.gmst));
    write_def_group("SCPT", to_json_array(world.scripts));
    write_def_group("SOUN", to_json_array(world.sounds));

    // ── Index LAND by grid key ────────────────────────────────────────
    std::map<std::string, const tes3::LandRecord*> land_by_key;
    for (const auto& land : world.lands)
        land_by_key[land.grid_key()] = &land;

    json exterior_index = json::array();
    json interior_index = json::array();

    auto write_land_bin = [&](const fs::path& path, const tes3::LandRecord& land) -> bool {
        // KLND v1 — little-endian packed terrain for streaming / Morroweb / Godot
        std::ofstream ofs(path, std::ios::binary);
        if (!ofs) return false;
        auto put_u32 = [&](uint32_t v) {
            ofs.write(reinterpret_cast<const char*>(&v), 4);
        };
        auto put_i32 = [&](int32_t v) {
            ofs.write(reinterpret_cast<const char*>(&v), 4);
        };
        auto put_f32 = [&](float v) {
            ofs.write(reinterpret_cast<const char*>(&v), 4);
        };
        ofs.write("KLND", 4);
        put_u32(1); // version
        put_i32(land.grid_x);
        put_i32(land.grid_y);
        put_u32(land.flags);
        put_f32(land.height_offset);
        put_u32(static_cast<uint32_t>(land.heightmap.size()));
        put_u32(static_cast<uint32_t>(land.heights.size()));
        put_u32(static_cast<uint32_t>(land.normals.size()));
        put_u32(static_cast<uint32_t>(land.colors.size()));
        put_u32(static_cast<uint32_t>(land.texture_indices.size()));
        put_u32(static_cast<uint32_t>(land.world_map.size()));
        if (!land.heightmap.empty())
            ofs.write(reinterpret_cast<const char*>(land.heightmap.data()),
                      static_cast<std::streamsize>(land.heightmap.size() * sizeof(float)));
        if (!land.heights.empty())
            ofs.write(reinterpret_cast<const char*>(land.heights.data()),
                      static_cast<std::streamsize>(land.heights.size()));
        if (!land.normals.empty())
            ofs.write(reinterpret_cast<const char*>(land.normals.data()),
                      static_cast<std::streamsize>(land.normals.size()));
        if (!land.colors.empty())
            ofs.write(reinterpret_cast<const char*>(land.colors.data()),
                      static_cast<std::streamsize>(land.colors.size()));
        if (!land.texture_indices.empty())
            ofs.write(reinterpret_cast<const char*>(land.texture_indices.data()),
                      static_cast<std::streamsize>(land.texture_indices.size() * sizeof(uint16_t)));
        if (!land.world_map.empty())
            ofs.write(reinterpret_cast<const char*>(land.world_map.data()),
                      static_cast<std::streamsize>(land.world_map.size()));
        return static_cast<bool>(ofs);
    };

    // ── CELL + LAND spatial export ────────────────────────────────────
    if (want("CELL") || want("LAND") || type_filter.empty()) {
        for (const auto& cell : world.cells) {
            if (cell.is_exterior()) {
                if (!type_filter.empty() && type_filter != "CELL" && type_filter != "LAND")
                    continue;
                const std::string key = cell.grid_key();
                fs::path tile_dir = fs::path(out_dir) / "exterior" / key;
                fs::create_directories(tile_dir);

                if (want("CELL") || type_filter.empty()) {
                    json cj = cell_to_json(cell);
                    cj["land_key"] = key;
                    cj["land_bin"] = "land.bin";
                    std::ofstream ofs(tile_dir / "cell.json");
                    if (ofs) {
                        safe_dump(ofs, cj);
                        ++total;
                    }
                }

                auto it = land_by_key.find(key);
                if (it != land_by_key.end() && (want("LAND") || type_filter.empty())) {
                    const auto& land = *it->second;
                    write_land_bin(tile_dir / "land.bin", land);
                    // Small meta only (no height arrays)
                    json meta{
                        {"grid_x", land.grid_x},
                        {"grid_y", land.grid_y},
                        {"flags", land.flags},
                        {"height_offset", land.height_offset},
                        {"has_heights", land.has_heights},
                        {"has_normals", land.has_normals},
                        {"has_colors", land.has_colors},
                        {"has_textures", land.has_textures},
                        {"heightmap_count", land.heightmap.size()},
                        {"format", "KLND/1"},
                        {"file", "land.bin"}
                    };
                    std::ofstream mofs(tile_dir / "land_meta.json");
                    if (mofs) safe_dump(mofs, meta);
                    ++total;
                    land_by_key.erase(it); // mark consumed
                }

                exterior_index.push_back({
                    {"key", key},
                    {"grid_x", cell.grid_x},
                    {"grid_y", cell.grid_y},
                    {"editor_id", cell.editor_id},
                    {"path", std::string("exterior/") + key}
                });
            } else {
                if (!want("CELL") && !type_filter.empty()) continue;
                std::string id = sanitize(cell.editor_id.empty() ? cell.grid_key() : cell.editor_id);
                fs::path idir = fs::path(out_dir) / "interior" / id;
                fs::create_directories(idir);
                json cj = cell_to_json(cell);
                std::ofstream ofs(idir / "cell.json");
                if (ofs) {
                    safe_dump(ofs, cj);
                    ++total;
                }
                interior_index.push_back({
                    {"editor_id", cell.editor_id},
                    {"path", std::string("interior/") + id}
                });
            }
        }

        // LAND tiles with no matching CELL still get a folder
        if (want("LAND") || type_filter.empty()) {
            for (const auto& [key, pland] : land_by_key) {
                fs::path tile_dir = fs::path(out_dir) / "exterior" / key;
                fs::create_directories(tile_dir);
                write_land_bin(tile_dir / "land.bin", *pland);
                json meta{
                    {"grid_x", pland->grid_x},
                    {"grid_y", pland->grid_y},
                    {"flags", pland->flags},
                    {"height_offset", pland->height_offset},
                    {"heightmap_count", pland->heightmap.size()},
                    {"format", "KLND/1"},
                    {"file", "land.bin"},
                    {"orphan_land", true}
                };
                std::ofstream mofs(tile_dir / "land_meta.json");
                if (mofs) safe_dump(mofs, meta);
                ++total;
                exterior_index.push_back({
                    {"key", key},
                    {"grid_x", pland->grid_x},
                    {"grid_y", pland->grid_y},
                    {"path", std::string("exterior/") + key},
                    {"land_only", true}
                });
            }
        }
    }

    // ── indexes + manifest ────────────────────────────────────────────
    fs::path idx_dir = fs::path(out_dir) / "indexes";
    fs::create_directories(idx_dir);
    {
        std::ofstream ofs(idx_dir / "exterior.json");
        safe_dump(ofs, json{{"count", exterior_index.size()}, {"tiles", exterior_index}});
    }
    {
        std::ofstream ofs(idx_dir / "interior.json");
        safe_dump(ofs, json{{"count", interior_index.size()}, {"cells", interior_index}});
    }
    {
        json manifest{
            {"format", "kagrenac-plugin-semantic/2"},
            {"layout", "defs + exterior/x_y + interior/id"},
            {"land_binary", "KLND/1"},
            {"record_files_written", total},
            {"exterior_tiles", exterior_index.size()},
            {"interior_cells", interior_index.size()}
        };
        std::ofstream ofs(fs::path(out_dir) / "manifest.json");
        safe_dump(ofs, manifest);
    }

    kagrenac::console_output() << "  indexes/exterior.json (" << exterior_index.size() << " tiles)\n";
    kagrenac::console_output() << "  indexes/interior.json (" << interior_index.size() << " cells)\n";
    kagrenac::console_output() << "  manifest.json\n";

    return total;
}


} // namespace keening
