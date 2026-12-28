/**
 * @file keening/src/tes4/record_parser.cpp
 * @brief record parser.
 */

// keening/src/tes4/record_parser.cpp
#include "keening/tes4/record_parser.hpp"
#include "keening/tes4/record_registry.hpp"
#include "keening/core/esm_reader.hpp"
#include <algorithm>
#include <cstring>
#include <iostream>
#include <filesystem>
#include <optional>
#include <unordered_map>

namespace fs = std::filesystem;

namespace keening::tes4 {

// ─── Helpers (static members) ─────────────────────────────────────────────

std::string RecordParser::read_string(const SubRecord* sub) {
    if (!sub) return {};
    return sub->as_string();
}

std::string RecordParser::read_string_at_offset(const SubRecord* sub, size_t offset) {
    if (!sub || offset >= sub->data.size()) return {};
    size_t len = sub->data.size() - offset;
    std::string result(reinterpret_cast<const char*>(sub->data.data() + offset), len);
    while (!result.empty() && (result.back() == '\0' || static_cast<unsigned char>(result.back()) <= 32)) {
        result.pop_back();
    }
    return result;
}

Vector3 RecordParser::read_vector3(const SubRecord* sub, size_t offset) {
    Vector3 v{};
    if (!sub || sub->data.size() < offset + 12) return v;
    v.x = read_float(sub, offset);
    v.y = read_float(sub, offset + 4);
    v.z = read_float(sub, offset + 8);
    return v;
}

float RecordParser::read_float(const SubRecord* sub, size_t offset) {
    return read_value<float>(sub, offset);
}

int32_t RecordParser::read_int32(const SubRecord* sub, size_t offset) {
    return read_value<int32_t>(sub, offset);
}

uint32_t RecordParser::read_uint32(const SubRecord* sub, size_t offset) {
    return read_value<uint32_t>(sub, offset);
}

uint16_t RecordParser::read_uint16(const SubRecord* sub, size_t offset) {
    return read_value<uint16_t>(sub, offset);
}

int16_t RecordParser::read_int16(const SubRecord* sub, size_t offset) {
    return read_value<int16_t>(sub, offset);
}

uint8_t RecordParser::read_uint8(const SubRecord* sub, size_t offset) {
    return read_value<uint8_t>(sub, offset);
}

FormID RecordParser::read_formid(const SubRecord* sub, size_t offset) {
    return read_uint32(sub, offset);
}

// ─── PARSER IMPLEMENTATION ─────────────────────────────────────────────────


bool RecordParser::parse_full_reference(const SubRecord& ref_sub, CellReference& ref) {
    // Parse a REFR (object reference) subrecord
    ref.object_id = ref_sub.type;
    ref.raw_data = ref_sub.data;
    
    // Try to parse position from DATA subrecord within REFR
    // This is a simplified version - full REFR parsing requires more work
    return true;
}

FormID RecordParser::read_script_id(const ESMRecord& record) {
    const auto* script = record.find("SCRI");
    return read_formid(script ? script : record.find("SCPT"), 0);
}

bool RecordParser::ingest_worldspace(const ESMRecord& rec, std::vector<WorldspaceRecord>& out) {
        WorldspaceRecord w;
        w.form_id = rec.form_id;
        w.editor_id = rec.get_string("EDID");
        w.display_name = rec.get_string("FULL");

        if (const auto* parent = rec.find("WNAM")) w.parent_worldspace_id = read_formid(parent, 0);
        if (const auto* flags = rec.find("PNAM")) {
            if (flags->data.size() >= 2) w.parent_flags = read_uint16(flags, 0);
            else if (!flags->data.empty()) w.parent_flags = read_uint8(flags, 0);
        }
        if (const auto* encounter = rec.find("XEZN")) w.encounter_zone_id = read_formid(encounter, 0);
        if (const auto* climate = rec.find("CNAM")) w.climate_id = read_formid(climate, 0);
        if (const auto* water = rec.find("NAM2")) w.water_type_id = read_formid(water, 0);
        if (const auto* lod_water = rec.find("NAM3")) w.lod_water_type_id = read_formid(lod_water, 0);
        if (const auto* lod_height = rec.find("NAM4")) w.lod_water_height = read_float(lod_height, 0);
        if (const auto* land = rec.find("DNAM")) {
            if (land->data.size() >= 4) w.default_land_height = read_float(land, 0);
            if (land->data.size() >= 8) w.default_water_height = read_float(land, 4);
        }
        w.map_icon_path = rec.get_string("ICON");
        w.small_icon_path = rec.get_string("MICO");
        if (const auto* music = rec.find("SNAM")) w.music_type = read_uint32(music, 0);
        if (const auto* music = rec.find("ZNAM")) w.music_type_id = read_formid(music, 0);
        if (const auto* image_space = rec.find("INAM")) w.image_space_id = read_formid(image_space, 0);
        w.water_noise_texture = rec.get_string("XNAM");
        w.canopy_shadow_path = rec.get_string("NNAM");
        if (const auto* flags = rec.find("DATA"))
            if (!flags->data.empty()) w.flags = read_uint8(flags, 0);
        if (const auto* bounds = rec.find("NAM0")) {
            if (bounds->data.size() >= 8) {
                w.min_object_x = read_float(bounds, 0);
                w.min_object_y = read_float(bounds, 4);
            }
        }
        if (const auto* bounds = rec.find("NAM9")) {
            if (bounds->data.size() >= 8) {
                w.max_object_x = read_float(bounds, 0);
                w.max_object_y = read_float(bounds, 4);
            }
        }
        if (const auto* map = rec.find("MNAM")) {
            if (map->data.size() >= 16) {
                w.usable_map_size_x = read_int32(map, 0);
                w.usable_map_size_y = read_int32(map, 4);
                w.northwest_cell_x = read_int16(map, 8);
                w.northwest_cell_y = read_int16(map, 10);
                w.southeast_cell_x = read_int16(map, 12);
                w.southeast_cell_y = read_int16(map, 14);
            }
        }
        if (const auto* map = rec.find("ONAM")) {
            if (map->data.size() >= 12) {
                w.map_scale = read_float(map, 0);
                w.map_offset_x = read_float(map, 4);
                w.map_offset_y = read_float(map, 8);
            }
        }
        if (const auto* offsets = rec.find("OFST")) w.offset_data = offsets->data;
        
        // Collect child cells
        for (const auto& sub : rec.subrecords) {
            if (sub.type == "CHIL") {
                FormID child = read_formid(&sub, 0);
                w.cell_ids.push_back(child);
            }
        }
        
        out.push_back(std::move(w));
    return true;
}

bool RecordParser::parse_worldspaces(const ESMReader& reader, std::vector<WorldspaceRecord>& out) {
    for (const auto* r : reader.records_of_type("WRLD")) {
        ingest_worldspace(*r, out);
    }
    return true;
}

bool RecordParser::ingest_cell(const ESMRecord& rec, std::vector<CellRecord>& out,
                               GameId game_id) {
        CellRecord c;
        c.form_id = rec.form_id;
        c.editor_id = rec.get_string("EDID");
        c.display_name = rec.get_string("FULL");
        
        if (const auto* data = rec.find("DATA")) {
            if (!data->data.empty()) {
                c.flags = read_uint8(data, 0);
                c.is_interior = (c.flags & 0x01) != 0;
                c.has_water = (c.flags & 0x02) != 0;
                c.is_public = (c.flags & 0x20) != 0;
                // Oblivion uses this bit for interior cells; exterior CELLs
                // describe it as force-hide-land.
                c.force_hide_land = game_id == GameId::Tes4 && (c.flags & 0x08) != 0;
                c.no_lod_water = game_id != GameId::Tes4 && (c.flags & 0x08) != 0;
            }
        }

        if (const auto* grid = rec.find("XCLC")) {
            if (grid->data.size() >= 8) {
                c.grid_x = read_int32(grid, 0);
                c.grid_y = read_int32(grid, 4);
            }
            if (game_id != GameId::Tes4 && grid->data.size() >= 12)
                c.force_hide_land_flags = read_uint32(grid, 8);
        }

        // In exterior CELL groups, the type-1 WRLD group carries the
        // containing worldspace FormID. The type-6 group carries this CELL's
        // FormID and is handled separately as the placed-reference parent.
        for (const auto& group : rec.group_path) {
            if (group.type == 1) {
                c.worldspace_id = group.label;
                break;
            }
        }

        if (const auto* xcll = rec.find("XCLL")) {
            if (xcll->data.size() >= 36) {
                c.ambient_color = read_uint32(xcll, 0);
                c.sunlight_color = read_uint32(xcll, 4);
                c.fog_color = read_uint32(xcll, 8);
                c.fog_near = read_float(xcll, 12);
                c.fog_far = read_float(xcll, 16);
                c.directional_rotation_xy = read_int32(xcll, 20);
                c.directional_rotation_z = read_int32(xcll, 24);
                c.directional_fade = read_float(xcll, 28);
                c.fog_clip_distance = read_float(xcll, 32);
                if (game_id != GameId::Tes4 && xcll->data.size() >= 40)
                    c.fog_power = read_float(xcll, 36);
            }
        }
        
        if (const auto* xclw = rec.find("XCLW")) {
            if (xclw->data.size() >= 4)
                c.water_height = read_float(xclw, 0);
        }

        if (const auto* xcwt = rec.find("XCWT")) {
            if (xcwt->data.size() >= 4)
                c.water_type_id = read_formid(xcwt, 0);
        }

        c.water_noise_texture = rec.get_string("XNAM");
        if (const auto* value = rec.find("XCIM")) c.image_space_id = read_formid(value, 0);
        if (const auto* value = rec.find("XEZN")) c.encounter_zone_id = read_formid(value, 0);
        if (const auto* value = rec.find("XCCM")) c.climate_id = read_formid(value, 0);
        if (const auto* value = rec.find("XCAS")) c.acoustic_space_id = read_formid(value, 0);
        if (const auto* value = rec.find("XCMO")) c.music_type_id = read_formid(value, 0);
        if (const auto* value = rec.find("XOWN")) c.owner_id = read_formid(value, 0);
        if (const auto* value = rec.find("XRNK")) c.owner_rank = read_int32(value, 0);

        for (const auto& sub : rec.subrecords) {
            if (sub.type == "XCLR") {
                for (size_t offset = 0; offset + 4 <= sub.data.size(); offset += 4)
                    c.region_ids.push_back(read_formid(&sub, offset));
            }
        }
        if (!c.region_ids.empty()) c.region_id = c.region_ids.front();
        
        if (const auto* xwfl = rec.find("XWFL")) {
            if (xwfl->data.size() >= 12) {
                c.water_flow_x = read_float(xwfl, 0);
                c.water_flow_y = read_float(xwfl, 4);
                c.water_flow_scale = read_float(xwfl, 8);
            }
        }
        
        // Collect references
        for (const auto& sub : rec.subrecords) {
            if (sub.type == "REFR") {
                // Reference record - parse full references
                CellReference ref;
                if (parse_full_reference(sub, ref)) {
                    c.references.push_back(ref);
                }
            } else if (sub.type == "ACHR") {
                // Actor reference - store raw data for now
                CellReference ref;
                ref.object_id = "ACHR";
                ref.raw_data = sub.data;
                c.references.push_back(ref);
            } else if (sub.type == "PGRE") {
                // Pathgrid reference
                c.pathgrid_ids.push_back(read_formid(&sub, 0));
            }
        }
        
        out.push_back(std::move(c));
    return true;
}

bool RecordParser::parse_cells(const ESMReader& reader, std::vector<CellRecord>& out) {
    for (const auto* r : reader.records_of_type("CELL")) {
        ingest_cell(*r, out, reader.game_id());
    }
    return true;
}

bool RecordParser::ingest_land(const ESMRecord& rec, std::vector<LandRecord>& out) {
    constexpr size_t kVertices = 33u * 33u;
    LandRecord l;
    l.form_id = rec.form_id;
    // Exterior LAND records live in CELL child groups. Preserve both IDs so
    // coordinates can be inherited after all records have been ingested.
    l.cell_id = rec.parent_form_id;
    for (const auto& group : rec.group_path) {
        if (group.type == 1) {
            l.worldspace_id = group.label;
            break;
        }
    }

    // TES4 LAND has no GRID subrecord. Its owning cell/group context is
    // retained separately by ESMReader; never infer coordinates from a
    // nonexistent LAND payload field.
    if (const auto* data = rec.find("DATA"); data && data->data.size() >= 4)
        l.flags = read_uint32(data, 0);

    if (const auto* vhgt = rec.find("VHGT"); vhgt && vhgt->data.size() >= 4 + kVertices) {
        l.height_offset = read_float(vhgt, 0);
        l.height_gradients.resize(kVertices);
        for (size_t i = 0; i < kVertices; ++i)
            l.height_gradients[i] = static_cast<int8_t>(vhgt->data[4 + i]);

        // VHGT stores signed deltas: the first sample of each row is relative
        // to the first sample of the previous row; remaining samples are
        // relative to the previous sample in the same row.
        l.heightmap.resize(kVertices);
        float row_start = l.height_offset;
        for (size_t y = 0; y < 33; ++y) {
            float value = row_start;
            for (size_t x = 0; x < 33; ++x) {
                value += static_cast<float>(l.height_gradients[y * 33 + x]);
                l.heightmap[y * 33 + x] = value * 8.0f;
            }
            row_start = l.heightmap[y * 33] / 8.0f;
        }
        l.has_heights = true;
    }

    if (const auto* vnml = rec.find("VNML"); vnml && vnml->data.size() >= kVertices * 3) {
        l.has_normals = true;
        l.normals.assign(vnml->data.begin(), vnml->data.begin() + kVertices * 3);
    }
    if (const auto* vclr = rec.find("VCLR"); vclr && vclr->data.size() >= kVertices * 3) {
        l.has_colors = true;
        l.colors.assign(vclr->data.begin(), vclr->data.begin() + kVertices * 3);
    }
    if (const auto* vtex = rec.find("VTEX"); vtex && vtex->data.size() % 4 == 0) {
        l.has_textures = true;
        l.textures.reserve(vtex->data.size() / 4);
        for (size_t offset = 0; offset < vtex->data.size(); offset += 4)
            l.textures.push_back(read_uint32(vtex, offset));
    }

    for (size_t i = 0; i < rec.subrecords.size(); ++i) {
        const auto& sub = rec.subrecords[i];
        if ((sub.type != "BTXT" && sub.type != "ATXT") || sub.data.size() < 8)
            continue;
        LandRecord::Layer layer;
        layer.texture_id = read_uint32(&sub, 0);
        layer.quadrant = sub.data[4];
        layer.layer = read_int16(&sub, 6);
        layer.alpha = sub.type == "ATXT";
        if (layer.alpha && i + 1 < rec.subrecords.size() && rec.subrecords[i + 1].type == "VTXT") {
            const auto& vertices = rec.subrecords[++i];
            for (size_t offset = 0; offset + 8 <= vertices.data.size(); offset += 8)
                layer.alpha_vertices.push_back({read_uint16(&vertices, offset), read_float(&vertices, offset + 4)});
        }
        l.layers.push_back(std::move(layer));
    }
    l.has_layers = !l.layers.empty();
    out.push_back(std::move(l));
    return true;
}

bool RecordParser::parse_lands(const ESMReader& reader, std::vector<LandRecord>& out) {
    for (const auto* r : reader.records_of_type("LAND")) {
        ingest_land(*r, out);
    }
    return true;
}

bool RecordParser::ingest_texture_set(const ESMRecord& rec, std::vector<TextureSetRecord>& out) {
        TextureSetRecord t;
        t.form_id = rec.form_id;
        t.editor_id = rec.get_string("EDID");
        t.display_name = rec.get_string("FULL");
        
        if (const auto* data = rec.find("DATA")) {
            if (data->data.size() >= 8) {
                t.flags = read_uint32(data, 0);
                t.has_textures = read_uint32(data, 4);
            }
        }
        
        // Collect texture paths (TX00 through TX07)
        for (const auto& sub : rec.subrecords) {
            if (sub.type == "TX00" || sub.type == "TX01" || sub.type == "TX02" ||
                sub.type == "TX03" || sub.type == "TX04" || sub.type == "TX05" ||
                sub.type == "TX06" || sub.type == "TX07") {
                t.texture_paths.push_back(read_string(&sub));
            }
        }
        
        out.push_back(std::move(t));
    return true;
}

bool RecordParser::parse_texture_sets(const ESMReader& reader, std::vector<TextureSetRecord>& out) {
    for (const auto* r : reader.records_of_type("TXST")) {
        ingest_texture_set(*r, out);
    }
    return true;
}

bool RecordParser::ingest_region(const ESMRecord& rec, std::vector<RegionRecord>& out) {
    RegionRecord region;
    region.form_id = rec.form_id;
    region.editor_id = rec.get_string("EDID");
    region.display_name = rec.get_string("FULL");
    region.icon_path = rec.get_string("ICON");
    region.small_icon_path = rec.get_string("MICO");

    RegionRecord::DataEntry* current_entry = nullptr;
    RegionRecord::Area* current_area = nullptr;
    for (const auto& sub : rec.subrecords) {
        if (sub.type == "WNAM" && sub.data.size() >= 4) {
            region.worldspace_id = read_formid(&sub);
        } else if (sub.type == "RCLR" && sub.data.size() >= 4) {
            std::copy_n(sub.data.begin(), 4, region.map_color.begin());
        } else if (sub.type == "RPLI" && sub.data.size() >= 4) {
            region.areas.push_back({read_uint32(&sub), {}});
            current_area = &region.areas.back();
        } else if (sub.type == "RPLD") {
            if (current_area == nullptr) {
                region.areas.emplace_back();
                current_area = &region.areas.back();
            }
            for (size_t offset = 0; offset + 8 <= sub.data.size(); offset += 8)
                current_area->points.push_back({read_float(&sub, offset), read_float(&sub, offset + 4)});
        } else if (sub.type == "RDAT" && sub.data.size() >= 8) {
            region.data_entries.push_back({});
            current_entry = &region.data_entries.back();
            current_entry->type = read_uint32(&sub, 0);
            current_entry->flags = read_uint8(&sub, 4);
        } else if (sub.type == "RDOT" && current_entry != nullptr) {
            constexpr size_t object_size = 52;
            for (size_t offset = 0; offset + object_size <= sub.data.size(); offset += object_size) {
                RegionRecord::ObjectPlacement object;
                object.object_id = read_formid(&sub, offset);
                object.parent_index = read_uint16(&sub, offset + 4);
                object.density = read_float(&sub, offset + 8);
                object.clustering = read_uint8(&sub, offset + 12);
                object.min_slope = read_uint8(&sub, offset + 13);
                object.max_slope = read_uint8(&sub, offset + 14);
                object.flags = read_uint8(&sub, offset + 15);
                object.radius_with_respect_to_parent = read_uint16(&sub, offset + 16);
                object.radius = read_uint16(&sub, offset + 18);
                std::copy_n(sub.data.begin() + static_cast<std::ptrdiff_t>(offset + 20), 4,
                            object.unknown.begin());
                object.max_height = read_float(&sub, offset + 24);
                object.sink = read_float(&sub, offset + 28);
                object.sink_variance = read_float(&sub, offset + 32);
                object.size_variance = read_float(&sub, offset + 36);
                for (size_t i = 0; i < object.angle_variance.size(); ++i)
                    object.angle_variance[i] = read_uint16(&sub, offset + 40 + i * 2);
                std::copy_n(sub.data.begin() + static_cast<std::ptrdiff_t>(offset + 46), 6,
                            object.trailing_unknown.begin());
                if ((object.flags & 0x40u) != 0) region.tree_list.push_back(object.object_id);
                current_entry->objects.push_back(std::move(object));
            }
        } else if (sub.type == "RDGS" && current_entry != nullptr) {
            for (size_t offset = 0; offset + 8 <= sub.data.size(); offset += 8) {
                const FormID grass_id = read_formid(&sub, offset);
                current_entry->grasses.push_back(grass_id);
                region.grass_list.push_back(grass_id);
            }
        } else if (sub.type == "RDWT" && current_entry != nullptr) {
            for (size_t offset = 0; offset + 12 <= sub.data.size(); offset += 12) {
                RegionRecord::WeatherChance weather{
                    read_formid(&sub, offset), read_uint32(&sub, offset + 4),
                    read_formid(&sub, offset + 8)};
                current_entry->weathers.push_back(weather);
                region.weather_list.push_back(weather.weather_id);
            }
        } else if (sub.type == "RDSD" && current_entry != nullptr) {
            for (size_t offset = 0; offset + 12 <= sub.data.size(); offset += 12) {
                RegionRecord::Sound sound{read_formid(&sub, offset), read_uint32(&sub, offset + 4),
                                          read_uint32(&sub, offset + 8)};
                current_entry->sounds.push_back(sound);
            }
        } else if (sub.type == "RDMP" && current_entry != nullptr) {
            current_entry->map_name = read_string(&sub);
            region.map_name = current_entry->map_name;
        } else if (sub.type == "RDMD" && current_entry != nullptr && sub.data.size() >= 4) {
            current_entry->music_type = read_uint32(&sub);
        } else if (sub.type == "RDMO" && current_entry != nullptr && sub.data.size() >= 4) {
            current_entry->music_id = read_formid(&sub);
        } else if (sub.type == "RCLI" && sub.data.size() >= 16) {
            region.temperature = read_float(&sub, 0);
            region.humidity = read_float(&sub, 4);
            region.cloudiness = read_float(&sub, 8);
            region.wind_speed = read_float(&sub, 12);
        } else if (sub.type == "WIND" && sub.data.size() >= 4) {
            region.wind_direction = read_float(&sub, 0);
        } else if (sub.type == "WTHR" && sub.data.size() >= 4) {
            region.weather_list.push_back(read_formid(&sub));
        } else if (sub.type == "MAPN") {
            region.map_name = read_string(&sub);
        } else if (sub.type == "SNDD") {
            region.sounds.push_back(read_string(&sub));
        }
    }

    out.push_back(std::move(region));
    return true;
}

bool RecordParser::parse_regions(const ESMReader& reader, std::vector<RegionRecord>& out) {
    for (const auto* r : reader.records_of_type("REGN")) {
        ingest_region(*r, out);
    }
    return true;
}

bool RecordParser::ingest_weather(const ESMRecord& rec, std::vector<WeatherRecord>& out) {
    WeatherRecord weather;
    weather.form_id = rec.form_id;
    weather.editor_id = rec.get_string("EDID");
    for (const auto& sub : rec.subrecords) {
        // FO3's four image-space fields have a leading control byte in their
        // four-character subrecord code (00..03 followed by "IAD").
        if (sub.type.size() == 4 && sub.type[1] == 'I' && sub.type[2] == 'A' && sub.type[3] == 'D') {
            const auto index = static_cast<uint8_t>(sub.type[0]);
            if (index < weather.image_space_modifiers.size() && sub.data.size() >= 4)
                weather.image_space_modifiers[index] = read_formid(&sub);
            continue;
        }
        const auto texture_index = [&sub]() -> int {
            if (sub.type == "DNAM") return 0;
            if (sub.type == "CNAM") return 1;
            if (sub.type == "ANAM") return 2;
            if (sub.type == "BNAM") return 3;
            return -1;
        }();
        if (texture_index >= 0) {
            weather.cloud_textures[static_cast<size_t>(texture_index)] = read_string(&sub);
        } else if (sub.type == "ONAM" && sub.data.size() >= 4) {
            std::copy_n(sub.data.begin(), 4, weather.cloud_layer_speeds.begin());
        } else if (sub.type == "PNAM" && sub.data.size() >= 64) {
            for (size_t layer = 0; layer < 4; ++layer)
                for (size_t time = 0; time < 4; ++time)
                    std::copy_n(sub.data.begin() + static_cast<std::ptrdiff_t>((layer * 4 + time) * 4), 4,
                                weather.cloud_layer_colors[layer][time].begin());
        } else if (sub.type == "NAM0" && sub.data.size() >= 160) {
            const size_t time_count = sub.data.size() >= 240 ? 6 : 4;
            weather.time_of_day_count = static_cast<uint8_t>(time_count);
            for (size_t color = 0; color < 10; ++color)
                for (size_t time = 0; time < time_count; ++time)
                    std::copy_n(sub.data.begin() + static_cast<std::ptrdiff_t>((color * time_count + time) * 4), 4,
                                weather.time_of_day_colors[color][time].begin());
        } else if (sub.type == "FNAM" && sub.data.size() >= 24) {
            for (size_t i = 0; i < weather.fog.size(); ++i)
                weather.fog[i] = read_float(&sub, i * sizeof(float));
        } else if (sub.type == "INAM") {
            weather.unused_data = sub.data;
        } else if (sub.type == "DATA" && sub.data.size() >= 15) {
            weather.wind_speed = sub.data[0];
            weather.lower_cloud_speed = sub.data[1];
            weather.upper_cloud_speed = sub.data[2];
            weather.transition_delta = sub.data[3];
            weather.sun_glare = sub.data[4];
            weather.sun_damage = sub.data[5];
            weather.precipitation_fade_in = sub.data[6];
            weather.precipitation_fade_out = sub.data[7];
            weather.lightning_fade_in = sub.data[8];
            weather.lightning_fade_out = sub.data[9];
            weather.lightning_frequency = sub.data[10];
            weather.classification = sub.data[11];
            std::copy_n(sub.data.begin() + 12, 3, weather.lightning_color.begin());
        } else if (sub.type == "SNAM" && sub.data.size() >= 8) {
            weather.sounds.push_back({read_formid(&sub), read_uint32(&sub, 4)});
        }
    }
    out.push_back(std::move(weather));
    return true;
}

bool RecordParser::ingest_climate(const ESMRecord& rec, std::vector<ClimateRecord>& out) {
    ClimateRecord climate;
    climate.form_id = rec.form_id;
    climate.editor_id = rec.get_string("EDID");
    for (const auto& sub : rec.subrecords) {
        if (sub.type == "WLST") {
            // WLST is an array of FormID, int32 chance, FormID entries.
            for (size_t offset = 0; offset + 12 <= sub.data.size(); offset += 12) {
                climate.weather.push_back({read_formid(&sub, offset), read_int32(&sub, offset + 4),
                                           read_formid(&sub, offset + 8)});
            }
        } else if (sub.type == "FNAM") {
            climate.sun_texture = read_string(&sub);
        } else if (sub.type == "GNAM") {
            climate.sun_glare_texture = read_string(&sub);
        } else if (sub.type == "TNAM" && sub.data.size() >= climate.timing.size()) {
            std::copy_n(sub.data.begin(), climate.timing.size(), climate.timing.begin());
        }
    }
    out.push_back(std::move(climate));
    return true;
}

bool RecordParser::ingest_water(const ESMRecord& rec, std::vector<WaterRecord>& out) {
    WaterRecord water;
    water.form_id = rec.form_id;
    water.editor_id = rec.get_string("EDID");
    water.display_name = rec.get_string("FULL");

    const auto read_visual_data = [&water](const SubRecord& sub, size_t offset) {
        constexpr size_t visual_size = 196;
        if (offset > sub.data.size() || visual_size > sub.data.size() - offset) return;
        const auto begin = sub.data.begin() + static_cast<std::ptrdiff_t>(offset);
        water.raw_visual_data.assign(begin, begin + static_cast<std::ptrdiff_t>(visual_size));
        std::copy_n(begin, water.unknown_visual_prefix.size(), water.unknown_visual_prefix.begin());
        const auto read_float_at = [&sub, offset](size_t local_offset) {
            return RecordParser::read_float(&sub, offset + local_offset);
        };
        for (size_t i = 0; i < water.primary_properties.size(); ++i)
            water.primary_properties[i] = read_float_at(16 + i * 4);
        std::copy_n(begin + 28, water.unused_before_fog.size(), water.unused_before_fog.begin());
        for (size_t i = 0; i < water.above_water_fog_distances.size(); ++i)
            water.above_water_fog_distances[i] = read_float_at(32 + i * 4);
        for (size_t color = 0; color < water.colors.size(); ++color)
            std::copy_n(begin + static_cast<std::ptrdiff_t>(40 + color * 4), 4, water.colors[color].begin());
        std::copy_n(begin + 52, water.unused_after_colors.size(), water.unused_after_colors.begin());

        size_t cursor = 56;
        const auto read_float_array = [&read_float_at, &cursor](auto& values) {
            for (auto& value : values) {
                value = read_float_at(cursor);
                cursor += sizeof(float);
            }
        };
        read_float_array(water.rain_simulator);
        read_float_array(water.displacement_simulator);
        water.rain_starting_size = read_float_at(cursor); cursor += 4;
        water.noise_scale = read_float_at(cursor); cursor += 4;
        read_float_array(water.noise_wind_directions);
        read_float_array(water.noise_wind_speeds);
        read_float_array(water.normal_depth_falloff);
        water.above_water_fog_amount = read_float_at(cursor); cursor += 4;
        water.normal_uv_scale = read_float_at(cursor); cursor += 4;
        read_float_array(water.underwater_fog);
        read_float_array(water.surface_properties);
        read_float_array(water.noise_layer_uv_scales);
        read_float_array(water.noise_layer_amplitudes);
    };

    for (const auto& sub : rec.subrecords) {
        if (sub.type == "NNAM") water.noise_map = read_string(&sub);
        else if (sub.type == "ANAM" && !sub.data.empty()) water.opacity = sub.data[0];
        else if (sub.type == "FNAM" && !sub.data.empty()) water.flags = sub.data[0];
        else if (sub.type == "MNAM") water.material_id = read_string(&sub);
        else if (sub.type == "SNAM" && sub.data.size() >= 4) water.sound_id = read_formid(&sub);
        else if (sub.type == "XNAM" && sub.data.size() >= 4) water.actor_effect_id = read_formid(&sub);
        else if (sub.type == "DATA" && sub.data.size() == 2) water.damage = read_uint16(&sub);
        else if (sub.type == "DATA" && sub.data.size() >= 196) {
            read_visual_data(sub, 0);
            if (sub.data.size() >= 198) water.damage = read_uint16(&sub, 196);
        } else if (sub.type == "DNAM") read_visual_data(sub, 0);
        else if (sub.type == "GNAM" && sub.data.size() >= 12) {
            for (size_t i = 0; i < water.related_water_ids.size(); ++i)
                water.related_water_ids[i] = read_formid(&sub, i * 4);
        }
    }
    out.push_back(std::move(water));
    return true;
}

bool RecordParser::ingest_grass(const ESMRecord& rec, std::vector<GrassRecord>& out) {
    GrassRecord grass;
    grass.form_id = rec.form_id;
    grass.editor_id = rec.get_string("EDID");
    grass.model_path = rec.get_string("MODL");
    if (const auto* data = rec.find("DATA"); data && data->data.size() >= 32) {
        grass.density = read_uint8(data, 0);
        grass.min_slope = read_uint8(data, 1);
        grass.max_slope = read_uint8(data, 2);
        grass.units_from_water = read_uint16(data, 4);
        grass.units_from_water_type = read_uint32(data, 8);
        grass.position_range = read_float(data, 12);
        grass.height_range = read_float(data, 16);
        grass.color_range = read_float(data, 20);
        grass.wave_period = read_float(data, 24);
        grass.flags = read_uint8(data, 28);
    }
    out.push_back(std::move(grass));
    return true;
}

bool RecordParser::ingest_tree(const ESMRecord& rec, std::vector<TreeRecord>& out) {
    TreeRecord tree;
    tree.form_id = rec.form_id;
    tree.editor_id = rec.get_string("EDID");
    tree.model_path = rec.get_string("MODL");
    tree.icon_path = rec.get_string("ICON");
    tree.small_icon_path = rec.get_string("MICO");
    for (const auto& sub : rec.subrecords) {
        if (sub.type == "SNAM") {
            for (size_t offset = 0; offset + 4 <= sub.data.size(); offset += 4)
                tree.speedtree_seeds.push_back(read_uint32(&sub, offset));
        } else if (sub.type == "CNAM" && sub.data.size() >= 32) {
            for (size_t i = 0; i < tree.leaf_properties.size(); ++i)
                tree.leaf_properties[i] = read_float(&sub, i * sizeof(float));
            tree.shadow_radius = read_int32(&sub, 20);
            tree.motion_properties[0] = read_float(&sub, 24);
            tree.motion_properties[1] = read_float(&sub, 28);
        } else if (sub.type == "BNAM" && sub.data.size() >= 8) {
            tree.billboard_dimensions[0] = read_float(&sub, 0);
            tree.billboard_dimensions[1] = read_float(&sub, 4);
        }
    }
    out.push_back(std::move(tree));
    return true;
}

bool RecordParser::ingest_static(const ESMRecord& rec, std::vector<StaticRecord>& out) {
        StaticRecord s;
        s.form_id = rec.form_id;
        s.editor_id = rec.get_string("EDID");
        s.model_path = rec.get_string("MODL");
        s.display_name = rec.get_string("FULL");
        
        if (const auto* data = rec.find("DATA")) {
            if (data->data.size() >= 12) {
                s.flags = read_uint32(data, 0);
                s.mass = read_float(data, 4);
                s.health = read_float(data, 8);
            }
        }
        
        out.push_back(std::move(s));
    return true;
}

bool RecordParser::ingest_static_collection(
    const ESMRecord& rec, std::vector<StaticCollectionRecord>& out) {
    StaticCollectionRecord collection;
    collection.form_id = rec.form_id;
    collection.editor_id = rec.get_string("EDID");
    collection.model_path = rec.get_string("MODL");
    StaticCollectionPart* current_part = nullptr;

    for (const auto& sub : rec.subrecords) {
        if (sub.type == "OBND" && sub.data.size() >= sizeof(int16_t) * collection.bounds.size()) {
            for (size_t i = 0; i < collection.bounds.size(); ++i)
                collection.bounds[i] = read_int16(&sub, i * sizeof(int16_t));
        } else if (sub.type == "ONAM" && sub.data.size() >= sizeof(FormID)) {
            collection.parts.push_back({});
            current_part = &collection.parts.back();
            current_part->static_id = read_formid(&sub);
        } else if (sub.type == "DATA" && current_part != nullptr) {
            constexpr size_t placement_size = sizeof(float) * 7;
            const size_t count = sub.data.size() / placement_size;
            current_part->placements.reserve(current_part->placements.size() + count);
            for (size_t i = 0; i < count; ++i) {
                const size_t offset = i * placement_size;
                StaticCollectionPlacement placement;
                placement.position = {read_float(&sub, offset), read_float(&sub, offset + 4),
                                      read_float(&sub, offset + 8)};
                placement.rotation = {read_float(&sub, offset + 12), read_float(&sub, offset + 16),
                                      read_float(&sub, offset + 20)};
                placement.scale = read_float(&sub, offset + 24);
                current_part->placements.push_back(placement);
            }
            if (sub.data.size() % placement_size != 0)
                collection.extension_subrecords.push_back(sub);
        } else if (sub.type.starts_with("MOD") || sub.type.starts_with("MO2") ||
                   sub.type.starts_with("MO3") || sub.type.starts_with("MO4")) {
            collection.model_subrecords.push_back(sub);
        } else if (sub.type != "EDID" && sub.type != "OBND" && sub.type != "ONAM") {
            collection.extension_subrecords.push_back(sub);
        }
    }

    out.push_back(std::move(collection));
    return true;
}

bool RecordParser::ingest_movable_static(const ESMRecord& rec, std::vector<MovableStaticRecord>& out) {
    MovableStaticRecord movable;
    movable.form_id = rec.form_id;
    movable.editor_id = rec.get_string("EDID");
    movable.display_name = rec.get_string("FULL");
    movable.model_path = rec.get_string("MODL");

    for (const auto& sub : rec.subrecords) {
        if (sub.type == "OBND" && sub.data.size() >= sizeof(int16_t) * movable.bounds.size()) {
            for (size_t i = 0; i < movable.bounds.size(); ++i)
                movable.bounds[i] = read_int16(&sub, i * sizeof(int16_t));
        } else if (sub.type == "DATA" && !sub.data.empty()) {
            movable.data = read_uint8(&sub);
        } else if (sub.type == "SNAM" && sub.data.size() >= sizeof(FormID)) {
            movable.sound_id = read_formid(&sub);
        } else if (sub.type.starts_with("MOD") || sub.type.starts_with("MO2") ||
                   sub.type.starts_with("MO3") || sub.type.starts_with("MO4")) {
            movable.model_subrecords.push_back(sub);
        } else if (sub.type != "EDID" && sub.type != "OBND" && sub.type != "FULL") {
            // Preserve destruction and future extension data byte-for-byte.
            movable.extension_subrecords.push_back(sub);
        }
    }

    out.push_back(std::move(movable));
    return true;
}

bool RecordParser::ingest_form_list(const ESMRecord& rec, std::vector<FormListRecord>& out) {
    FormListRecord list;
    list.form_id = rec.form_id;
    list.editor_id = rec.get_string("EDID");
    for (const auto& sub : rec.subrecords) {
        if (sub.type == "LNAM" && sub.data.size() >= sizeof(FormID))
            list.entries.push_back(read_formid(&sub));
    }
    out.push_back(std::move(list));
    return true;
}

bool RecordParser::ingest_key_item(const ESMRecord& rec, std::vector<KeyItemRecord>& out) {
    KeyItemRecord item;
    item.form_id = rec.form_id;
    item.editor_id = rec.get_string("EDID");
    item.display_name = rec.get_string("FULL");
    item.model_path = rec.get_string("MODL");
    item.icon_path = rec.get_string("ICON");
    item.small_icon_path = rec.get_string("MICO");
    item.script_id = read_script_id(rec);

    for (const auto& sub : rec.subrecords) {
        if (sub.type == "OBND" && sub.data.size() >= sizeof(int16_t) * item.bounds.size()) {
            for (size_t i = 0; i < item.bounds.size(); ++i)
                item.bounds[i] = read_int16(&sub, i * sizeof(int16_t));
        } else if (sub.type == "DATA" && sub.data.size() >= 8) {
            item.value = read_int32(&sub, 0);
            item.weight = read_float(&sub, 4);
        } else if (sub.type == "YNAM" && sub.data.size() >= sizeof(FormID)) {
            item.pickup_sound_id = read_formid(&sub);
        } else if (sub.type == "ZNAM" && sub.data.size() >= sizeof(FormID)) {
            item.drop_sound_id = read_formid(&sub);
        } else if (sub.type.starts_with("MOD") || sub.type.starts_with("MO2") ||
                   sub.type.starts_with("MO3") || sub.type.starts_with("MO4")) {
            item.model_subrecords.push_back(sub);
        } else if (sub.type != "EDID" && sub.type != "OBND" && sub.type != "FULL" &&
                   sub.type != "ICON" && sub.type != "MICO" && sub.type != "SCRI" &&
                   sub.type != "YNAM" && sub.type != "ZNAM" && sub.type != "DATA") {
            item.extension_subrecords.push_back(sub);
        }
    }
    out.push_back(std::move(item));
    return true;
}

bool RecordParser::parse_statics(const ESMReader& reader, std::vector<StaticRecord>& out) {
    for (const auto* r : reader.records_of_type("STAT")) {
        ingest_static(*r, out);
    }
    return true;
}

bool RecordParser::ingest_furniture(const ESMRecord& rec, std::vector<FurnitureRecord>& out) {
    FurnitureRecord furniture;
    furniture.form_id = rec.form_id;
    furniture.editor_id = rec.get_string("EDID");
    furniture.model_path = rec.get_string("MODL");
    furniture.display_name = rec.get_string("FULL");
    if (const auto* script = rec.find("SCRI"); script && script->data.size() >= 4)
        furniture.script_id = read_formid(script);
    for (const auto& sub : rec.subrecords)
        if (sub.type == "MNAM")
            furniture.marker_flags.insert(furniture.marker_flags.end(), sub.data.begin(), sub.data.end());
    out.push_back(std::move(furniture));
    return true;
}

bool RecordParser::ingest_container(const ESMRecord& rec, std::vector<ContainerRecord>& out) {
        ContainerRecord c;
        c.form_id = rec.form_id;
        c.editor_id = rec.get_string("EDID");
        c.model_path = rec.get_string("MODL");
        c.display_name = rec.get_string("FULL");
        c.script_id = read_script_id(rec);
        
        if (const auto* data = rec.find("DATA")) {
            if (data->data.size() >= 12) {
                c.flags = read_uint32(data, 0);
                c.weight = read_float(data, 4);
                c.capacity = read_uint32(data, 8);
            }
        }
        
        // Parse items (CNTO)
        for (const auto& sub : rec.subrecords) {
            if (sub.type == "CNTO") {
                if (sub.data.size() >= 8) {
                    FormID item_id = read_formid(&sub, 0);
                    int32_t count = read_int32(&sub, 4);
                    c.items.push_back({item_id, count});
                }
            }
        }
        
        out.push_back(std::move(c));
    return true;
}

bool RecordParser::parse_containers(const ESMReader& reader, std::vector<ContainerRecord>& out) {
    for (const auto* r : reader.records_of_type("CONT")) {
        ingest_container(*r, out);
    }
    return true;
}

bool RecordParser::ingest_door(const ESMRecord& rec, std::vector<DoorRecord>& out) {
        DoorRecord d;
        d.form_id = rec.form_id;
        d.editor_id = rec.get_string("EDID");
        d.model_path = rec.get_string("MODL");
        d.display_name = rec.get_string("FULL");
        d.script_id = read_script_id(rec);
        
        if (const auto* data = rec.find("DATA")) {
            if (data->data.size() >= 8) {
                d.flags = read_uint32(data, 0);
                d.open_delay = read_float(data, 4);
            }
        }
        
        if (const auto* dodt = rec.find("DODT")) {
            if (dodt->data.size() >= 12) {
                d.destination_position = read_vector3(dodt, 0);
                d.destination_cell = read_formid(dodt, 12);
            }
        }
        
        if (const auto* lkid = rec.find("LKID")) d.lock_id = read_formid(lkid, 0);
        if (const auto* knam = rec.find("KNAM")) d.key_id = read_formid(knam, 0);
        if (const auto* tnam = rec.find("TNAM")) d.trap_id = read_formid(tnam, 0);
        
        out.push_back(std::move(d));
    return true;
}

bool RecordParser::parse_doors(const ESMReader& reader, std::vector<DoorRecord>& out) {
    for (const auto* r : reader.records_of_type("DOOR")) {
        ingest_door(*r, out);
    }
    return true;
}

bool RecordParser::ingest_activator(const ESMRecord& rec, std::vector<ActivatorRecord>& out) {
        ActivatorRecord a;
        a.form_id = rec.form_id;
        a.editor_id = rec.get_string("EDID");
        a.model_path = rec.get_string("MODL");
        a.display_name = rec.get_string("FULL");
        
        a.script_id = read_script_id(rec);
        if (const auto* snam = rec.find("SNAM")) a.sound_id = read_formid(snam, 0);
        
        if (const auto* data = rec.find("DATA")) {
            if (data->data.size() >= 4) {
                a.flags = read_uint32(data, 0);
            }
        }
        
        out.push_back(std::move(a));
    return true;
}

bool RecordParser::parse_activators(const ESMReader& reader, std::vector<ActivatorRecord>& out) {
    for (const auto* r : reader.records_of_type("ACTI")) {
        ingest_activator(*r, out);
    }
    return true;
}

bool RecordParser::ingest_light(const ESMRecord& rec, std::vector<LightRecord>& out) {
        LightRecord l;
        l.form_id = rec.form_id;
        l.editor_id = rec.get_string("EDID");
        l.model_path = rec.get_string("MODL");
        l.display_name = rec.get_string("FULL");
        l.script_id = read_script_id(rec);
        
        if (const auto* data = rec.find("DATA")) {
            if (data->data.size() >= 24) {
                l.flags = read_uint32(data, 0);
                l.radius = read_float(data, 4);
                l.color.r = read_uint8(data, 8) / 255.0f;
                l.color.g = read_uint8(data, 9) / 255.0f;
                l.color.b = read_uint8(data, 10) / 255.0f;
                l.time = read_float(data, 12);
                l.weight = read_float(data, 16);
                l.value = read_float(data, 20);
                l.light_type = read_uint32(data, 24);
            }
        }
        
        out.push_back(std::move(l));
    return true;
}

bool RecordParser::parse_lights(const ESMReader& reader, std::vector<LightRecord>& out) {
    for (const auto* r : reader.records_of_type("LIGH")) {
        ingest_light(*r, out);
    }
    return true;
}

// ─── Items ──────────────────────────────────────────────────────────────────

bool RecordParser::ingest_weapon(const ESMRecord& rec, std::vector<WeaponRecord>& out,
                                 GameId game_id) {
    WeaponRecord w;
    w.form_id = rec.form_id;
    w.editor_id = rec.get_string("EDID");
    w.model_path = rec.get_string("MODL");
    w.display_name = rec.get_string("FULL");
    w.icon_path = rec.get_string("ICON");
    w.script_id = read_script_id(rec);

    if (game_id == GameId::Fo3 || game_id == GameId::Fnv) {
        if (const auto* data = rec.find("DATA"); data && data->data.size() >= 15) {
            w.value = static_cast<float>(read_int32(data, 0));
            w.health = static_cast<uint32_t>(read_int32(data, 4));
            w.weight = read_float(data, 8);
            w.base_damage = read_int16(data, 12);
            w.min_damage = static_cast<uint16_t>(std::max<int32_t>(0, w.base_damage));
            w.max_damage = w.min_damage;
            w.clip_size = read_uint8(data, 14);
        }
        if (const auto* dnam = rec.find("DNAM")) {
            if (dnam->data.size() >= 4) w.animation_type = read_uint32(dnam, 0);
            if (dnam->data.size() >= 8) w.animation_multiplier = read_float(dnam, 4);
            if (dnam->data.size() >= 12) w.reach = read_float(dnam, 8);
            if (dnam->data.size() >= 13) {
                w.flags = read_uint8(dnam, 12);
                w.weapon_type = w.animation_type;
            }
            if (dnam->data.size() >= 14) w.grip_animation = read_uint8(dnam, 13);
            if (dnam->data.size() >= 15) w.ammo_use = read_uint8(dnam, 14);
            if (dnam->data.size() >= 16) w.reload_animation = read_uint8(dnam, 15);
            if (dnam->data.size() >= 20) w.minimum_spread = read_float(dnam, 16);
            if (dnam->data.size() >= 24) w.spread = read_float(dnam, 20);
            if (dnam->data.size() >= 32) w.sight_fov = read_float(dnam, 28);
            if (dnam->data.size() >= 40) w.projectile_id = read_formid(dnam, 36);
            if (dnam->data.size() >= 41) w.base_vats_hit_chance = read_uint8(dnam, 40);
            if (dnam->data.size() >= 42) w.attack_animation = read_uint8(dnam, 41);
            if (dnam->data.size() >= 43) w.projectile_count = read_uint8(dnam, 42);
            if (dnam->data.size() >= 44) w.embedded_weapon_actor_value = read_uint8(dnam, 43);
            if (dnam->data.size() >= 48) w.minimum_range = read_float(dnam, 44);
            if (dnam->data.size() >= 52) w.maximum_range = read_float(dnam, 48);
            if (dnam->data.size() >= 56) w.on_hit = read_uint32(dnam, 52);
            if (dnam->data.size() >= 60) w.flags2 = read_uint32(dnam, 56);
            if (dnam->data.size() >= 68) w.fire_rate = read_float(dnam, 64);
            if (dnam->data.size() >= 96) w.reload_time = read_float(dnam, 92);
            if (dnam->data.size() >= 108) w.weapon_skill = read_int32(dnam, 104);
        }
        if (const auto* crdt = rec.find("CRDT")) {
            if (crdt->data.size() >= 2) w.critical_damage = read_uint16(crdt, 0);
            if (crdt->data.size() >= 8) w.critical_multiplier = read_float(crdt, 4);
            if (crdt->data.size() >= 9) w.critical_flags = read_uint8(crdt, 8);
            if (crdt->data.size() >= 16) w.critical_effect = read_formid(crdt, 12);
        }
        if (const auto* sub = rec.find("EITM")) w.enchantment_id = read_formid(sub);
    } else {
        if (const auto* data = rec.find("DATA"); data && data->data.size() >= 30) {
            w.weapon_type = read_uint32(data, 0);
            w.speed = read_float(data, 4);
            w.reach = read_float(data, 8);
            w.flags = read_uint32(data, 12);
            w.value = static_cast<float>(read_uint32(data, 16));
            w.health = read_uint32(data, 20);
            w.weight = read_float(data, 24);
            w.min_damage = read_uint16(data, 28);
            w.max_damage = w.min_damage;
        }
        if (const auto* charge = rec.find("ANAM")) w.enchantment = read_uint16(charge);
        if (const auto* enam = rec.find("ENAM")) w.enchantment_id = read_formid(enam);
        if (const auto* crdt = rec.find("CRDT"); crdt && crdt->data.size() >= 4)
            w.critical_effect = read_formid(crdt, 0);
    }

    const auto read_link = [&rec](const char* type) -> FormID {
        const auto* sub = rec.find(type);
        return sub && sub->data.size() >= 4 ? RecordParser::read_formid(sub) : 0;
    };
    w.ammo_id = read_link("NAM0");
    w.repair_list_id = read_link("REPL");
    w.biped_model_list_id = read_link("BIPL");
    w.pickup_sound_id = read_link("YNAM");
    w.drop_sound_id = read_link("ZNAM");
    w.scope_effect_id = read_link("EFSD");
    w.impact_dataset_id = read_link("INAM");
    w.first_person_model_id = read_link("WNAM");
    w.shoot_sound_3d_id = read_link("SNAM");
    w.shoot_sound_2d_id = read_link("XNAM");
    w.looping_shoot_sound_id = read_link("NAM7");
    w.no_ammo_sound_id = read_link("TNAM");
    w.block_sound_id = read_link("NAM6");
    w.idle_sound_id = read_link("UNAM");
    w.equip_sound_id = read_link("NAM9");
    w.unequip_sound_id = read_link("NAM8");
    if (const auto* etyp = rec.find("ETYP")) w.equipment_type = read_int32(etyp);
    if (game_id == GameId::Fnv) {
        for (const auto& sub : rec.subrecords)
            if (sub.type == "WMI1" && sub.data.size() >= 4)
                w.weapon_mod_ids.push_back(read_formid(&sub));
    }

    out.push_back(std::move(w));
    return true;
}

bool RecordParser::parse_weapons(const ESMReader& reader, std::vector<WeaponRecord>& out) {
    for (const auto* r : reader.records_of_type("WEAP")) {
        ingest_weapon(*r, out, reader.game_id());
    }
    return true;
}

bool RecordParser::ingest_ammunition(const ESMRecord& rec,
                                     std::vector<AmmunitionRecord>& out,
                                     GameId game_id) {
    if (game_id != GameId::Fo3 && game_id != GameId::Fnv) return false;

    AmmunitionRecord ammo;
    ammo.form_id = rec.form_id;
    ammo.editor_id = rec.get_string("EDID");
    ammo.display_name = rec.get_string("FULL");
    ammo.short_name = rec.get_string("ONAM");
    ammo.model_path = rec.get_string("MODL");
    ammo.icon_path = rec.get_string("ICON");
    ammo.small_icon_path = rec.get_string("MICO");
    if (const auto* data = rec.find("DATA")) {
        if (data->data.size() >= 4) ammo.speed = read_float(data, 0);
        if (data->data.size() >= 5) ammo.flags = read_uint8(data, 4);
        if (data->data.size() >= 12) ammo.value = read_int32(data, 8);
        if (data->data.size() >= 13) ammo.clip_rounds = read_uint8(data, 12);
    }
    if (const auto* sound = rec.find("YNAM")) ammo.pickup_sound_id = read_formid(sound);
    if (const auto* sound = rec.find("ZNAM")) ammo.drop_sound_id = read_formid(sound);
    if (game_id == GameId::Fnv) {
        ammo.script_id = read_script_id(rec);
        if (const auto* effect = rec.find("RCIL")) ammo.ammo_effect_id = read_formid(effect);
        if (const auto* data2 = rec.find("DAT2")) {
            if (data2->data.size() >= 4) ammo.projectiles_per_shot = read_uint32(data2, 0);
            if (data2->data.size() >= 8) ammo.projectile_id = read_formid(data2, 4);
            if (data2->data.size() >= 12) ammo.weight = read_float(data2, 8);
            if (data2->data.size() >= 16) ammo.consumed_ammo_id = read_formid(data2, 12);
            if (data2->data.size() >= 20) ammo.consumed_percentage = read_float(data2, 16);
        }
    }
    out.push_back(std::move(ammo));
    return true;
}

bool RecordParser::parse_ammunition(const ESMReader& reader,
                                    std::vector<AmmunitionRecord>& out) {
    for (const auto* rec : reader.records_of_type("AMMO"))
        ingest_ammunition(*rec, out, reader.game_id());
    return true;
}

bool RecordParser::ingest_armor(const ESMRecord& rec, std::vector<ArmorRecord>& out,
                                GameId game_id) {
        ArmorRecord a;
        a.form_id = rec.form_id;
        a.editor_id = rec.get_string("EDID");
        a.model_path = rec.get_string("MODL");
        a.display_name = rec.get_string("FULL");
        a.icon_path = rec.get_string("ICON");
        
        if (const auto* data = rec.find("DATA")) {
            if (game_id == GameId::Tes4 && data->data.size() >= 14) {
                a.armor_strength = read_uint16(data, 0);
                a.value = static_cast<float>(read_uint32(data, 2));
                a.health = read_uint32(data, 6);
                a.weight = read_float(data, 10);
            } else if ((game_id == GameId::Fo3 || game_id == GameId::Fnv) &&
                       data->data.size() >= 12) {
                a.value = static_cast<float>(read_int32(data, 0));
                a.health = static_cast<uint32_t>(read_int32(data, 4));
                a.weight = read_float(data, 8);
            }
        }
        
        if (const auto* bmdt = rec.find("BMDT"); bmdt && bmdt->data.size() >= 4) {
            a.biped_flags = read_uint32(bmdt, 0);
            if (bmdt->data.size() >= 5) a.general_flags = read_uint8(bmdt, 4);
        }
        if (const auto* dnam = rec.find("DNAM"); dnam && dnam->data.size() >= 8 &&
            (game_id == GameId::Fo3 || game_id == GameId::Fnv)) {
            a.armor_rating = static_cast<float>(read_int16(dnam, 0)) / 100.0f;
            a.armor_flags = read_uint16(dnam, 2);
            a.damage_threshold = read_float(dnam, 4);
        }
        if (const auto* enam = rec.find("EITM")) a.enchantment_id = read_formid(enam);
        else if (const auto* enam = rec.find("ENAM")) a.enchantment_id = read_formid(enam);
        a.script_id = read_script_id(rec);
        if (const auto* link = rec.find("REPL")) a.repair_list_id = read_formid(link);
        if (const auto* link = rec.find("BIPL")) a.biped_model_list_id = read_formid(link);
        if (const auto* link = rec.find("YNAM")) a.pickup_sound_id = read_formid(link);
        if (const auto* link = rec.find("ZNAM")) a.drop_sound_id = read_formid(link);
        if (const auto* link = rec.find("ETYP")) a.equipment_type = read_int32(link);
        a.male_world_model_path = rec.get_string("MOD2");
        a.female_model_path = rec.get_string("MOD3");
        a.female_world_model_path = rec.get_string("MOD4");
        a.female_icon_path = rec.get_string("ICO2");
        a.message_icon_path = rec.get_string("MICO");
        a.female_message_icon_path = rec.get_string("MIC2");
        
        out.push_back(std::move(a));
    return true;
}

bool RecordParser::parse_armors(const ESMReader& reader, std::vector<ArmorRecord>& out) {
    for (const auto* r : reader.records_of_type("ARMO")) {
        ingest_armor(*r, out, reader.game_id());
    }
    return true;
}

bool RecordParser::ingest_clothing(const ESMRecord& rec, std::vector<ClothingRecord>& out,
                                   GameId game_id) {
        ClothingRecord c;
        c.form_id = rec.form_id;
        c.editor_id = rec.get_string("EDID");
        c.model_path = rec.get_string("MODL");
        c.display_name = rec.get_string("FULL");
        c.icon_path = rec.get_string("ICON");
        
        if (const auto* data = rec.find("DATA")) {
            if (game_id == GameId::Tes4 && data->data.size() >= 8) {
                c.value = static_cast<float>(read_uint32(data, 0));
                c.weight = read_float(data, 4);
            }
        }
        if (const auto* bmdt = rec.find("BMDT"); bmdt && bmdt->data.size() >= 4)
            c.biped_flags = read_uint32(bmdt, 0);
        if (const auto* charge = rec.find("ANAM")) c.enchantment_charge = read_uint16(charge);
        if (const auto* enam = rec.find("ENAM")) c.enchantment_id = read_formid(enam);
        c.script_id = read_script_id(rec);
        c.male_world_model_path = rec.get_string("MOD2");
        c.female_model_path = rec.get_string("MOD3");
        c.female_world_model_path = rec.get_string("MOD4");
        c.female_icon_path = rec.get_string("ICO2");
        
        out.push_back(std::move(c));
    return true;
}

bool RecordParser::parse_clothings(const ESMReader& reader, std::vector<ClothingRecord>& out) {
    for (const auto* r : reader.records_of_type("CLOT")) {
        ingest_clothing(*r, out, reader.game_id());
    }
    return true;
}

bool RecordParser::ingest_book(const ESMRecord& rec, std::vector<BookRecord>& out,
                               GameId game_id) {
        BookRecord b;
        b.form_id = rec.form_id;
        b.editor_id = rec.get_string("EDID");
        b.model_path = rec.get_string("MODL");
        b.display_name = rec.get_string("FULL");
        b.icon_path = rec.get_string("ICON");
        b.small_icon_path = rec.get_string("MICO");

        if (const auto* data = rec.find("DATA")) {
            if ((game_id == GameId::Tes4 || game_id == GameId::Fo3 ||
                 game_id == GameId::Fnv) && data->data.size() >= 10) {
                b.flags = read_uint8(data, 0);
                b.skill_id = static_cast<int8_t>(read_uint8(data, 1));
                b.value = read_int32(data, 2);
                b.weight = read_float(data, 6);
            }
        }

        b.text = rec.get_string("DESC");
        if (const auto* charge = rec.find("ANAM")) b.enchantment_charge = read_uint16(charge);
        if (const auto* enam = rec.find("ENAM")) b.enchantment_id = read_formid(enam);
        else if (const auto* effect = rec.find("EITM")) b.enchantment_id = read_formid(effect);
        b.script_id = read_script_id(rec);
        if (const auto* sound = rec.find("YNAM")) b.pickup_sound_id = read_formid(sound);
        if (const auto* sound = rec.find("ZNAM")) b.drop_sound_id = read_formid(sound);
        
        out.push_back(std::move(b));
    return true;
}

bool RecordParser::parse_books(const ESMReader& reader, std::vector<BookRecord>& out) {
    for (const auto* r : reader.records_of_type("BOOK")) {
        ingest_book(*r, out, reader.game_id());
    }
    return true;
}

// ─── GAME SYSTEMS ──────────────────────────────────────────────────────────

bool RecordParser::ingest_gmst(const ESMRecord& rec, std::vector<GMSTRecord>& out) {
        GMSTRecord g;
        g.editor_id = rec.get_string("EDID");
        
        if (const auto* data = rec.find("DATA")) {
            if (data->data.size() >= 4) {
                uint32_t type = read_uint32(data, 0);
                if (type == 0) {
                    g.type = GMSTRecord::String;
                    g.string_value = read_string_at_offset(data, 4);
                } else if (type == 1) {
                    g.type = GMSTRecord::Integer;
                    g.int_value = read_int32(data, 4);
                } else if (type == 2) {
                    g.type = GMSTRecord::Float;
                    g.float_value = read_float(data, 4);
                }
            }
        }
        
        out.push_back(std::move(g));
    return true;
}

bool RecordParser::parse_gmst(const ESMReader& reader, std::vector<GMSTRecord>& out) {
    for (const auto* r : reader.records_of_type("GMST")) {
        ingest_gmst(*r, out);
    }
    return true;
}

bool RecordParser::ingest_global(const ESMRecord& rec, std::vector<GlobalRecord>& out) {
        GlobalRecord g;
        g.form_id = rec.form_id;
        g.editor_id = rec.get_string("EDID");
        
        if (const auto* data = rec.find("DATA")) {
            if (data->data.size() >= 4) {
                g.value = read_float(data, 0);
            }
        }
        
        out.push_back(std::move(g));
    return true;
}

bool RecordParser::parse_globals(const ESMReader& reader, std::vector<GlobalRecord>& out) {
    for (const auto* r : reader.records_of_type("GLOB")) {
        ingest_global(*r, out);
    }
    return true;
}

bool RecordParser::ingest_spell(const ESMRecord& rec, std::vector<SpellRecord>& out) {
    SpellRecord spell;
    spell.form_id = rec.form_id;
    spell.editor_id = rec.get_string("EDID");
    spell.display_name = rec.get_string("FULL");
    spell.script_id = read_script_id(rec);
    if (const auto* spit = rec.find("SPIT"); spit && spit->data.size() >= 16) {
        spell.type = read_uint32(spit, 0);
        spell.cost = read_uint32(spit, 4);
        spell.level = read_uint32(spit, 8);
        spell.flags = spit->data[12];
    }
    for (const auto& sub : rec.subrecords) {
        if (sub.type == "EFID" && sub.data.size() >= 4) {
            spell.effects.push_back({read_formid(&sub), {}, {}});
        } else if (sub.type == "EFIT" && !spell.effects.empty()) {
            spell.effects.back().data = sub.data;
        } else if (sub.type == "CTDA" && !spell.effects.empty()) {
            spell.effects.back().conditions.push_back(sub.data);
        }
    }
    out.push_back(std::move(spell));
    return true;
}

bool RecordParser::parse_spells(const ESMReader& reader, std::vector<SpellRecord>& out) {
    for (const auto* r : reader.records_of_type("SPEL")) {
        ingest_spell(*r, out);
    }
    return true;
}

bool RecordParser::ingest_enchantment(const ESMRecord& rec, std::vector<EnchantmentRecord>& out) {
    EnchantmentRecord enchantment;
    enchantment.form_id = rec.form_id;
    enchantment.editor_id = rec.get_string("EDID");
    enchantment.display_name = rec.get_string("FULL");
    if (const auto* enit = rec.find("ENIT"); enit && enit->data.size() >= 16) {
        enchantment.type = read_uint32(enit, 0);
        enchantment.charge = read_uint32(enit, 4);
        enchantment.cost = read_uint32(enit, 8);
        enchantment.flags = enit->data[12];
    }
    for (const auto& sub : rec.subrecords) {
        if (sub.type == "EFID" && sub.data.size() >= 4) {
            enchantment.effects.push_back({read_formid(&sub), {}, {}});
        } else if (sub.type == "EFIT" && !enchantment.effects.empty()) {
            enchantment.effects.back().data = sub.data;
        } else if (sub.type == "CTDA" && !enchantment.effects.empty()) {
            enchantment.effects.back().conditions.push_back(sub.data);
        }
    }
    out.push_back(std::move(enchantment));
    return true;
}

bool RecordParser::parse_enchantments(const ESMReader& reader, std::vector<EnchantmentRecord>& out) {
    for (const auto* r : reader.records_of_type("ENCH")) {
        ingest_enchantment(*r, out);
    }
    return true;
}

// ─── LTEX Atlas ─────────────────────────────────────────────────────────────

LtexAtlas RecordParser::generate_ltex_atlas(
    const std::vector<LtexRecord>& ltex_records,
    const std::string& output_dir,
    int max_atlas_size,
    std::function<void(float, const std::string&)> progress) {
    
    LtexAtlas atlas;
    atlas.name = "oblivion_terrain_atlas";
    atlas.width = 0;
    atlas.height = 0;
    atlas.output_path = fs::path(output_dir) / "terrain_atlas.png";
    
    if (progress) progress(0.0f, "Building LTEX atlas...");
    
    // Sort by form ID
    std::vector<const LtexRecord*> sorted;
    for (const auto& ltex : ltex_records) {
        sorted.push_back(&ltex);
    }
    std::sort(sorted.begin(), sorted.end(), 
        [](const LtexRecord* a, const LtexRecord* b) {
            return a->form_id < b->form_id;
        });
    
    // Simple packing algorithm
    int entries_per_row = 8;
    int texture_size = 256;
    
    for (size_t i = 0; i < sorted.size(); ++i) {
        const auto* ltex = sorted[i];
        LtexAtlasEntry entry;
        entry.ltex_id = ltex->form_id;
        entry.texture_path = ltex->texture_path;
        entry.index = static_cast<int32_t>(i);
        
        int row = static_cast<int>(i / entries_per_row);
        int col = static_cast<int>(i % entries_per_row);
        entry.atlas_x = col * texture_size;
        entry.atlas_y = row * texture_size;
        entry.atlas_width = texture_size;
        entry.atlas_height = texture_size;
        
        atlas.entries.push_back(entry);
        
        if (progress) {
            float p = static_cast<float>(i) / sorted.size() * 0.8f + 0.1f;
            progress(p, "Processing " + ltex->editor_id);
        }
    }
    
    int rows = (static_cast<int>(sorted.size()) + entries_per_row - 1) / entries_per_row;
    atlas.width = entries_per_row * texture_size;
    atlas.height = rows * texture_size;
    
    if (atlas.width > max_atlas_size) {
        atlas.width = max_atlas_size;
        entries_per_row = max_atlas_size / texture_size;
        atlas.height = ((static_cast<int>(sorted.size()) + entries_per_row - 1) / entries_per_row) * texture_size;
    }
    
    if (progress) progress(0.95f, "Atlas generated: " + std::to_string(atlas.width) + "x" + std::to_string(atlas.height));
    
    // Atlas metadata remains in memory; JSON is reserved for settings/configuration.

    if (progress) progress(1.0f, "LTEX atlas complete");
    
    return atlas;
}

// ─── parse_all ─────────────────────────────────────────────────────────────

bool RecordParser::parse_all(const std::string& plugin_path, WorldData& world) {
    ESMReader reader;
    if (!reader.load(plugin_path)) {
        std::cerr << "[TES4 RecordParser] load failed: " << reader.last_error() << "\n";
        return false;
    }
    return parse_all(reader, world);
}

bool RecordParser::parse_all(const ESMReader& reader, WorldData& world) {
    world = WorldData{};
    return parse_layer(reader, world);
}

bool RecordParser::parse_layer(const ESMReader& reader, WorldData& world,
                               bool index_all_reference_parents) {
    ParseContext ctx{world, *this, reader.game_id()};
    const auto& registry = tes4_record_registry();
    const auto is_placed_reference = [](const ESMRecord& record) {
        return record.type == "REFR" || record.type == "ACHR" || record.type == "ACRE";
    };
    bool ok = true;
    for (const auto& record : reader.get_records()) {
        if (!is_placed_reference(record)) ok = registry.dispatch(record, ctx) && ok;
    }

    // XTEL points to a destination door REFR, not directly to its CELL. The
    // container reader indexes reference parents from lightweight record
    // headers even when their bodies are filtered out, avoiding a full
    // reference materialization pass just to enable cell transitions.
    if (index_all_reference_parents) {
        for (const auto& [reference_id, parent] : reader.reference_parent_index()) {
            if ((parent.record_flags & 0x00000020u) != 0)
                world.reference_parent_by_id.erase(reference_id);
            else
                world.reference_parent_by_id[reference_id] = parent.parent_form_id;
        }
    }

    // CELL records are full FormID overrides. Keep one effective cell per ID,
    // retaining prior fields omitted by a later partial override and preserving
    // its placed references. Deleted CELL records remove the cell from the
    // effective world. Placed REFR/ACHR/ACRE records are applied after this
    // merge so references in the current plugin can replace or relocate older
    // instances against the final CELL set.
    std::unordered_map<FormID, const ESMRecord*> raw_cells;
    for (const auto* record : reader.records_of_type("CELL"))
        raw_cells[record->form_id] = record;

    std::vector<std::optional<CellRecord>> effective_cells;
    effective_cells.reserve(world.cells.size());
    std::unordered_map<FormID, size_t> effective_cell_indices;
    effective_cell_indices.reserve(world.cells.size());
    for (auto& cell : world.cells) {
        const auto raw_it = raw_cells.find(cell.form_id);
        const ESMRecord* raw = raw_it == raw_cells.end() ? nullptr : raw_it->second;
        const bool deleted = raw != nullptr && (raw->flags & 0x00000020u) != 0;
        const auto found = effective_cell_indices.find(cell.form_id);
        if (deleted) {
            if (found != effective_cell_indices.end()) {
                effective_cells[found->second].reset();
                effective_cell_indices.erase(found);
            }
            continue;
        }
        if (found == effective_cell_indices.end()) {
            effective_cell_indices.emplace(cell.form_id, effective_cells.size());
            effective_cells.emplace_back(std::move(cell));
            continue;
        }

        CellRecord& previous = *effective_cells[found->second];
        const auto has = [raw](const char* type) { return raw != nullptr && raw->find(type) != nullptr; };
        if (!has("EDID")) cell.editor_id = previous.editor_id;
        if (!has("FULL")) cell.display_name = previous.display_name;
        if (!has("DATA")) {
            cell.flags = previous.flags;
            cell.is_interior = previous.is_interior;
            cell.has_water = previous.has_water;
            cell.is_public = previous.is_public;
            cell.force_hide_land = previous.force_hide_land;
            cell.no_lod_water = previous.no_lod_water;
        }
        if (!has("XCLC")) {
            cell.grid_x = previous.grid_x;
            cell.grid_y = previous.grid_y;
            cell.force_hide_land_flags = previous.force_hide_land_flags;
        }
        const bool has_worldspace = raw != nullptr && std::any_of(
            raw->group_path.begin(), raw->group_path.end(),
            [](const Tes4GroupHeader& group) { return group.type == 1; });
        if (!has_worldspace) cell.worldspace_id = previous.worldspace_id;
        if (!has("XCLL")) {
            cell.ambient_color = previous.ambient_color;
            cell.sunlight_color = previous.sunlight_color;
            cell.fog_color = previous.fog_color;
            cell.fog_near = previous.fog_near;
            cell.fog_far = previous.fog_far;
            cell.directional_rotation_xy = previous.directional_rotation_xy;
            cell.directional_rotation_z = previous.directional_rotation_z;
            cell.directional_fade = previous.directional_fade;
            cell.fog_clip_distance = previous.fog_clip_distance;
            cell.fog_power = previous.fog_power;
        }
        if (!has("XCLW")) cell.water_height = previous.water_height;
        if (!has("XCWT")) cell.water_type_id = previous.water_type_id;
        if (!has("XNAM")) cell.water_noise_texture = previous.water_noise_texture;
        if (!has("XCIM")) cell.image_space_id = previous.image_space_id;
        if (!has("XEZN")) cell.encounter_zone_id = previous.encounter_zone_id;
        if (!has("XCCM")) cell.climate_id = previous.climate_id;
        if (!has("XCAS")) cell.acoustic_space_id = previous.acoustic_space_id;
        if (!has("XCMO")) cell.music_type_id = previous.music_type_id;
        if (!has("XOWN")) cell.owner_id = previous.owner_id;
        if (!has("XRNK")) cell.owner_rank = previous.owner_rank;
        if (!has("XCLR")) {
            cell.region_id = previous.region_id;
            cell.region_ids = previous.region_ids;
        }
        if (!has("XWFL")) {
            cell.water_flow_x = previous.water_flow_x;
            cell.water_flow_y = previous.water_flow_y;
            cell.water_flow_scale = previous.water_flow_scale;
        }
        cell.land_id = previous.land_id;
        cell.references.insert(cell.references.begin(), previous.references.begin(), previous.references.end());
        cell.creature_ids.insert(cell.creature_ids.begin(), previous.creature_ids.begin(), previous.creature_ids.end());
        cell.pathgrid_ids.insert(cell.pathgrid_ids.begin(), previous.pathgrid_ids.begin(), previous.pathgrid_ids.end());
        cell.dialogue_ids.insert(cell.dialogue_ids.begin(), previous.dialogue_ids.begin(), previous.dialogue_ids.end());
        previous = std::move(cell);
    }
    world.cells.clear();
    world.cells.reserve(effective_cells.size());
    for (auto& cell : effective_cells) {
        if (cell) world.cells.push_back(std::move(*cell));
    }

    // The disk order may put a child group ahead of its CELL record.
    // Build the complete parent index before resolving placed references.
    build_indexes(world);
    for (const auto& record : reader.get_records()) {
        if (is_placed_reference(record)) ok = registry.dispatch(record, ctx) && ok;
    }

    // Keep explicit coverage information for real-world Oblivion plugins.
    // Unknown record types are intentionally not treated as parse failures: the
    // format-agnostic ESMReader still retains their raw records losslessly.
    for (const auto& [type, count] : reader.get_type_counts()) {
        if (type != "GRUP" && !registry.has(type))
            world.unhandled_type_counts[type] += count;
    }

    world.total_records += reader.get_records().size();
    world.version = static_cast<uint32_t>(reader.get_hedr().version);
    world.author = reader.get_hedr().author;
    world.description = reader.get_hedr().description;

    if (world.masters.empty()) {
        for (const auto& master : reader.get_hedr().masters)
            world.masters.push_back(master.name);
    }

    world.total_objects = world.statics.size() + world.static_collections.size() + world.movable_statics.size() +
                          world.furniture.size() + world.containers.size() +
                          world.doors.size() + world.activators.size() + world.lights.size();
    world.total_items = world.weapons.size() + world.ammunition.size() + world.armors.size() +
                        world.clothings.size() + world.books.size() +
                        world.alchemies.size() + world.ingredients.size() +
                        world.misc_items.size();
    world.total_characters = world.npcs.size() + world.creatures.size();
    return ok;
}

void RecordParser::build_indexes(WorldData& world) {
    world.worldspaces_by_id.clear();
    world.weathers_by_id.clear();
    world.climates_by_id.clear();
    world.waters_by_id.clear();
    world.grasses_by_id.clear();
    world.trees_by_id.clear();
    world.cells_by_id.clear();
    world.cells_by_editor_id.clear();
    world.lands_by_grid.clear();
    world.lands_by_world_grid.clear();
    world.lands_by_id.clear();
    world.lands_by_cell_id.clear();
    world.statics_by_id.clear();
    world.static_collections_by_id.clear();
    world.movable_statics_by_id.clear();
    world.furniture_by_id.clear();
    world.npcs_by_id.clear();
    world.races_by_id.clear();
    world.weapons_by_id.clear();
    world.ammunition_by_id.clear();
    world.armors_by_id.clear();
    world.armor_addons_by_id.clear();
    world.eyes_by_id.clear();
    world.head_parts_by_id.clear();
    world.hairs_by_id.clear();
    world.creatures_by_id.clear();
    world.body_part_data_by_id.clear();
    world.impact_datasets_by_id.clear();
    world.impacts_by_id.clear();
    world.containers_by_id.clear();
    world.doors_by_id.clear();
    world.scripts_by_id.clear();
    world.packages_by_id.clear();
    world.leveled_lists_by_id.clear();
    world.form_lists_by_id.clear();
    world.key_items_by_id.clear();
    
    for (auto& ws : world.worldspaces) {
        world.worldspaces_by_id[ws.form_id] = &ws;
    }
    for (auto& movable : world.movable_statics)
        world.movable_statics_by_id[movable.form_id] = &movable;
    for (auto& collection : world.static_collections)
        world.static_collections_by_id[collection.form_id] = &collection;
    for (auto& weather : world.weathers)
        world.weathers_by_id[weather.form_id] = &weather;
    for (auto& climate : world.climates)
        world.climates_by_id[climate.form_id] = &climate;
    for (auto& water : world.waters)
        world.waters_by_id[water.form_id] = &water;
    for (auto& grass : world.grasses)
        world.grasses_by_id[grass.form_id] = &grass;
    for (auto& tree : world.trees)
        world.trees_by_id[tree.form_id] = &tree;
    
    for (auto& cell : world.cells) {
        world.cells_by_id[cell.form_id] = &cell;
        if (!cell.editor_id.empty()) {
            world.cells_by_editor_id[cell.editor_id] = &cell;
        }
    }
    
    for (auto& land : world.lands) {
        world.lands_by_id[land.form_id] = &land;
        if (land.cell_id != 0)
            world.lands_by_cell_id[land.cell_id] = &land;
        const auto cell = world.cells_by_id.find(land.cell_id);
        if (land.cell_id != 0 && cell != world.cells_by_id.end()) {
            land.grid_x = cell->second->grid_x;
            land.grid_y = cell->second->grid_y;
            land.worldspace_id = cell->second->worldspace_id;
            cell->second->land_id = land.form_id;
        }
        if (land.cell_id != 0) {
            world.lands_by_grid[land.grid_key()] = &land;
            world.lands_by_world_grid[land.world_grid_key()] = &land;
        }
    }
    
    for (auto& s : world.statics) {
        world.statics_by_id[s.form_id] = &s;
    }
    for (auto& furniture : world.furniture)
        world.furniture_by_id[furniture.form_id] = &furniture;
    
    for (auto& w : world.weapons) {
        world.weapons_by_id[w.form_id] = &w;
    }

    for (auto& ammo : world.ammunition)
        world.ammunition_by_id[ammo.form_id] = &ammo;
    
    for (auto& a : world.armors) {
        world.armors_by_id[a.form_id] = &a;
    }
    for (auto& addon : world.armor_addons)
        world.armor_addons_by_id[addon.form_id] = &addon;
    for (auto& eyes : world.eyes)
        world.eyes_by_id[eyes.form_id] = &eyes;
    for (auto& head_part : world.head_parts)
        world.head_parts_by_id[head_part.form_id] = &head_part;
    for (auto& hair : world.hairs)
        world.hairs_by_id[hair.form_id] = &hair;
    
    for (auto& c : world.creatures) {
        world.creatures_by_id[c.form_id] = &c;
    }
    for (auto& race : world.races)
        world.races_by_id[race.form_id] = &race;
    for (auto& body : world.body_part_data)
        world.body_part_data_by_id[body.form_id] = &body;
    for (auto& impact_dataset : world.impact_datasets)
        world.impact_datasets_by_id[impact_dataset.form_id] = &impact_dataset;
    for (auto& impact : world.impacts)
        world.impacts_by_id[impact.form_id] = &impact;
    
    for (auto& c : world.containers) {
        world.containers_by_id[c.form_id] = &c;
    }
    
    for (auto& d : world.doors) {
        world.doors_by_id[d.form_id] = &d;
    }
    
    for (auto& s : world.scripts) {
        world.scripts_by_id[s.form_id] = &s;
    }
    for (auto& p : world.packages) {
        if (p.form_id) world.packages_by_id[p.form_id] = &p;
    }
    for (auto& list : world.leveled_lists) {
        if (list.form_id) world.leveled_lists_by_id[list.form_id] = &list;
    }
    for (auto& list : world.form_lists) {
        if (list.form_id) world.form_lists_by_id[list.form_id] = &list;
    }
    for (auto& item : world.key_items) {
        if (item.form_id) world.key_items_by_id[item.form_id] = &item;
    }
}

} // namespace keening::tes4
