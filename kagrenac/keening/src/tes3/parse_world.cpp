/**
 * @file keening/src/tes3/parse_world.cpp
 * @brief parse world.
 */

// TES3 domain parser (split from record_parser.cpp)
#include "keening/tes3/record_parser.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace keening::tes3 {

void RecordParser::parse_full_reference(const ESMRecord& rec, CellReference& ref) {
    ref = CellReference{};
    for (const auto& sub : rec.subrecords) {
        if (sub.type == "NAME") ref.object_id = sub.as_string();
        else if (sub.type == "FRMR" && sub.data.size() >= 4) {
            ref.refr_index = read_uint32(&sub, 0);
            ref.master_index = static_cast<uint8_t>(ref.refr_index >> 24);
        }
        else if (sub.type == "DELE") ref.deleted = true;
        else if (sub.type == "DATA" && sub.data.size() >= 24) { ref.position = read_vector3(&sub,0); ref.rotation = read_vector3(&sub,12); }
        else if (sub.type == "XSCL" && sub.data.size() >= 4) { ref.scale=read_float(&sub,0); ref.has_scale=true; }
        else if (sub.type == "FLAG" && sub.data.size() >= 4) ref.flags=read_uint32(&sub,0);
        else if (sub.type == "ANAM" || sub.type == "ONAM") ref.owner=sub.as_string();
        else if (sub.type == "RNAM" && sub.data.size() >= 4) ref.owner_rank=read_int32(&sub,0);
        else if (sub.type == "GNAM" || sub.type == "BNAM") ref.global_variable=sub.as_string();
        else if (sub.type == "SCRI") ref.script_id=sub.as_string();
        else if (sub.type == "SNAM") ref.sound_id=sub.as_string();
        else if (sub.type == "NPCO" && sub.data.size() >= 5) { int32_t count=read_int32(&sub,0); std::string id(reinterpret_cast<const char*>(sub.data.data()+4),sub.data.size()-4); id=id.c_str(); ref.inventory.emplace_back(std::move(id),count); }
        else if (sub.type == "DODT" && sub.data.size() >= 24) { ref.destination_position=read_vector3(&sub,0); ref.destination_rotation=read_vector3(&sub,12); ref.has_destination=true; }
        else if (sub.type == "DNAM") ref.destination_cell=sub.as_string();
        else if (sub.type == "CNDT" && sub.data.size() >= 8) { ref.destination_grid_x=read_int32(&sub,0); ref.destination_grid_y=read_int32(&sub,4); ref.has_destination_grid=true; }
        else if (sub.type == "LKID") ref.lock_id=sub.as_string();
        else if ((sub.type == "LKDT" || sub.type == "FLTV") && sub.data.size() >= 4) { ref.lock_level=read_int32(&sub,0); if(sub.type=="FLTV") { ref.lock_level_fl_tv=read_int32(&sub,0); ref.has_lock_level_fl_tv=true; } }
        else if (sub.type == "TNAM") ref.trap_id=sub.as_string();
        else if (sub.type == "KNAM") ref.key_id=sub.as_string();
        else if (sub.type == "HNAM" && sub.data.size() >= 4) ref.health=read_float(&sub,0);
        else if (sub.type == "ENAM") ref.enchantment_id=sub.as_string();
        else if (sub.type == "XNAM" && sub.data.size() >= 4) ref.enchantment_charge=read_int32(&sub,0);
        else if (sub.type == "XCHG" && sub.data.size() >= 4) ref.enchantment_charge_float=read_float(&sub,0);
        else if (sub.type == "XSOL") ref.soul_id=sub.as_string();
        else if (sub.type == "FNAM") ref.owner_faction=sub.as_string();
        else if (sub.type == "INTV" && sub.data.size() >= 4) { ref.uses_remaining=read_int32(&sub,0); ref.has_uses_remaining=true; }
        else if (sub.type == "NAM9" && sub.data.size() >= 4) ref.nam9=read_uint32(&sub,0);
        else if (sub.type == "UNAM") ref.blocked=true;
    }
    ref.marker_purpose = editor_marker_purpose(ref.object_id);
}

void RecordParser::parse_cell_references(const ESMRecord& rec, CellRecord& cell) {
    ESMRecord reference;
    std::optional<std::pair<int32_t, int32_t>> moved_to_grid;
    const auto flush = [&] {
        if (reference.subrecords.empty()) return;
        CellReference parsed;
        parse_full_reference(reference, parsed);
        parsed.moved_to_grid = moved_to_grid;
        moved_to_grid.reset();
        cell.references.push_back(std::move(parsed));
        reference.subrecords.clear();
    };
    for (const auto& sub : rec.subrecords) {
        if (sub.type == "MVRF" || sub.type == "NAM0") {
            flush();
            moved_to_grid.reset();
        } else if (sub.type == "CNDT" && reference.subrecords.empty() && sub.data.size() >= 8) {
            moved_to_grid = {read_int32(&sub, 0), read_int32(&sub, 4)};
        } else if (sub.type == "FRMR") {
            flush();
            if (sub.data.size() < 4) {
                moved_to_grid.reset();
                continue;
            }
            reference.subrecords.push_back(sub);
        } else if (!reference.subrecords.empty()) {
            reference.subrecords.push_back(sub);
        }
    }
    flush();
}

bool RecordParser::ingest_land(const ESMRecord& rec, std::vector<LandRecord>& out) {
        LandRecord land;
        if (const auto* intv = rec.find("INTV")) {
            if (intv->data.size() >= 8) {
                land.grid_x = read_int32(intv, 0);
                land.grid_y = read_int32(intv, 4);
            }
        }
        if (const auto* data = rec.find("DATA")) {
            if (data->data.size() >= 4) land.flags = read_uint32(data, 0);
        }
        if (const auto* vhgt = rec.find("VHGT")) {
            // TES3 VHGT is a 4-byte offset, 65x65 signed deltas, then 3 trailer bytes.
            constexpr size_t kHeightSamples = 65u * 65u;
            constexpr size_t kHeightDataOffset = sizeof(float);
            constexpr size_t kHeightDataEnd = kHeightDataOffset + kHeightSamples;
            if (vhgt->data.size() >= kHeightDataEnd) {
                land.height_offset = read_float(vhgt, 0);
                land.heights.assign(vhgt->data.begin() + kHeightDataOffset,
                                    vhgt->data.begin() + kHeightDataEnd);
                if (vhgt->data.size() >= 4232) {
                    for (size_t i = 0; i < land.height_trailer.size(); ++i)
                        land.height_trailer[i] = read_uint8(vhgt, kHeightDataEnd + i);
                }
                land.has_heights = true;
                land.heightmap.resize(65 * 65);
                // Each sample is a signed delta. Columns accumulate across the row.
                // The first column of a row accumulates from the first column of the
                // previous row, starting at height_offset. Morrowind then scales by 8.
                float row = land.height_offset;
                for (int y = 0; y < 65; ++y) {
                    row += static_cast<float>(land.heights[static_cast<size_t>(y * 65)]);
                    float h = row;
                    for (int x = 0; x < 65; ++x) {
                        if (x > 0)
                            h += static_cast<float>(land.heights[static_cast<size_t>(y * 65 + x)]);
                        land.heightmap[static_cast<size_t>(y * 65 + x)] = h * 8.0f;
                    }
                }
            }
        }
        if (const auto* vnml = rec.find("VNML")) {
            land.normals.assign(vnml->data.begin(), vnml->data.end());
            land.has_normals = true;
        }
        if (const auto* vclr = rec.find("VCLR")) {
            land.colors.assign(vclr->data.begin(), vclr->data.end());
            land.has_colors = true;
        }
        if (const auto* vtex = rec.find("VTEX")) {
            if (vtex->data.size() >= 16 * 16 * 2) {
                land.texture_indices.resize(16 * 16);
                std::memcpy(land.texture_indices.data(), vtex->data.data(), 16 * 16 * 2);
                land.has_textures = true;
            }
        }
        if (const auto* wnam = rec.find("WNAM")) {
            land.world_map.assign(wnam->data.begin(), wnam->data.end());
            land.has_world_map = true;
        }
        out.push_back(std::move(land));
    return true;
}

bool RecordParser::parse_lands(const ESMReader& reader, std::vector<LandRecord>& out) {
    for (const auto* r : reader.records_of_type("LAND")) {
        ingest_land(*r, out);
    }
    return true;
}

bool RecordParser::ingest_cell(const ESMRecord& rec, std::vector<CellRecord>& out) {
    CellRecord cell;
    const SubRecord* data = nullptr;
    for (const auto& sub : rec.subrecords) {
        if (sub.type == "FRMR" || sub.type == "MVRF") break;
        if (sub.type == "NAME") cell.editor_id = sub.as_string();
        else if (sub.type == "DATA" && sub.data.size() == 12) data = &sub;
        else if (sub.type == "RGNN") cell.region = sub.as_string();
        else if (sub.type == "NAM5" && sub.data.size() >= 4) {
            cell.map_color = read_uint32(&sub, 0);
            cell.has_map_color = true;
        } else if (sub.type == "NAM9" && sub.data.size() >= 4) {
            cell.nam9 = read_uint32(&sub, 0);
        } else if ((sub.type == "WHGT" || sub.type == "INTV") && sub.data.size() >= 4) {
            const float height = sub.type == "WHGT"
                ? read_float(&sub, 0) : static_cast<float>(read_int32(&sub, 0));
            if (std::isfinite(height)) {
                cell.water_height = height;
                cell.has_water_height = true;
            }
        } else if (sub.type == "AMBI" && sub.data.size() >= 16) {
            cell.ambient_color = read_uint32(&sub, 0);
            cell.sunlight_color = read_uint32(&sub, 4);
            cell.fog_color = read_uint32(&sub, 8);
            const float density = read_float(&sub, 12);
            cell.fog_density = std::isfinite(density) ? density : 0.0f;
            cell.has_ambient = true;
        }
    }
    if (!data) return false;
    cell.flags = read_uint32(data, 0);
    cell.is_interior = (cell.flags & 0x01) != 0;
    cell.has_water = (cell.flags & 0x02) != 0;
    cell.illegal_to_sleep = (cell.flags & 0x04) != 0;
    cell.behave_like_exterior = (cell.flags & 0x80) != 0;
    if (cell.is_exterior()) {
        cell.grid_x = read_int32(data, 4);
        cell.grid_y = read_int32(data, 8);
        if (cell.editor_id.empty()) cell.editor_id = cell.grid_key();
    }
    if (const auto* nam0 = rec.find("NAM0"); nam0 && nam0->data.size() >= 4) {
        cell.reference_count = read_uint32(nam0, 0);
        cell.has_reference_count = true;
    }
    parse_cell_references(rec, cell);
    out.push_back(std::move(cell));
    return true;
}

bool RecordParser::parse_cells(const ESMReader& reader, std::vector<CellRecord>& out) {
    for (const auto* r : reader.records_of_type("CELL")) {
        if (!ingest_cell(*r, out)) return false;
    }
    return true;
}

bool RecordParser::ingest_ltex(const ESMRecord& rec, std::vector<LtexRecord>& out) {
        LtexRecord r;
        r.editor_id = rec.get_string("NAME");
        if (const auto* intv = rec.find("INTV")) r.index = read_int32(intv, 0);
        if (const auto* data = rec.find("DATA")) r.texture_path = read_string(data);
        out.push_back(std::move(r));
    return true;
}

bool RecordParser::parse_ltex(const ESMReader& reader, std::vector<LtexRecord>& out) {
    for (const auto* r : reader.records_of_type("LTEX")) {
        ingest_ltex(*r, out);
    }
    return true;
}

bool RecordParser::ingest_region(const ESMRecord& rec, std::vector<RegionRecord>& out) {
    RegionRecord r;
    r.editor_id=rec.get_string("NAME"); r.display_name=rec.get_string("FNAM"); r.map_name=rec.get_string("BNAM");
    if(const auto* w=rec.find("WEAT")){ if(w->data.size()>=8){ for(size_t i=0;i<8;++i) r.weather_chances[i]=w->data[i]; r.has_weather_chances=true; } }
    for(const auto& sub:rec.subrecords) if(sub.type=="SNAM") {
        std::string sound_id;
        uint8_t chance = 100;
        if (sub.data.size() >= 33) {
            const auto end = std::find(sub.data.begin(), sub.data.begin() + 32, uint8_t{0});
            sound_id.assign(sub.data.begin(), end);
            while (!sound_id.empty() && (sound_id.back() == ' ' || sound_id.back() == '\0'))
                sound_id.pop_back();
            chance = sub.data[32];
        } else {
            sound_id = sub.as_string();
        }
        r.sounds.push_back(std::move(sound_id));
        r.sound_chances.push_back(chance);
    }
    out.push_back(std::move(r)); return true;
}

bool RecordParser::parse_regions(const ESMReader& reader, std::vector<RegionRecord>& out) {
    for (const auto* r : reader.records_of_type("REGN")) {
        ingest_region(*r, out);
    }
    return true;
}

bool RecordParser::ingest_pathgrid(const ESMRecord& rec, std::vector<PathGridRecord>& out) {
        PathGridRecord r;
        r.editor_id = rec.get_string("NAME");
        if (const auto* data = rec.find("DATA")) {
            if (data->data.size() >= 8) {
                r.width = read_int32(data, 0);
                r.height = read_int32(data, 4);
            }
        }
        if (const auto* pgrp = rec.find("PGRP")) {
            size_t n = pgrp->data.size() / 16;
            for (size_t i = 0; i < n; ++i) {
                PathGridRecord::PathPoint pt;
                const size_t offset = i * 16;
                // TES3 stores PGRP coordinates as signed 32-bit game units.
                // TES4 uses floating-point coordinates in its similarly sized
                // PGRP layout, so keep this game-specific decoding here.
                pt.position = {
                    static_cast<float>(read_int32(pgrp, offset)),
                    static_cast<float>(read_int32(pgrp, offset + 4)),
                    static_cast<float>(read_int32(pgrp, offset + 8))
                };
                pt.connections = read_uint32(pgrp, offset + 12);
                pt.flags = pgrp->data[offset + 12];
                pt.connection_count = pgrp->data[offset + 13];
                pt.unknown = static_cast<uint16_t>(pgrp->data[offset + 14])
                    | static_cast<uint16_t>(pgrp->data[offset + 15] << 8);
                r.points.push_back(pt);
            }
        }
        if (const auto* pgrc = rec.find("PGRC")) {
            // PGRC is the compact edge-index stream; each entry is a uint32.
            const size_t n = pgrc->data.size() / 4;
            r.edges.reserve(n);
            for (size_t i = 0; i < n; ++i) r.edges.push_back(read_uint32(pgrc, i * 4));
        }
        out.push_back(std::move(r));
    return true;
}

bool RecordParser::parse_pathgrids(const ESMReader& reader, std::vector<PathGridRecord>& out) {
    for (const auto* r : reader.records_of_type("PGRD")) {
        ingest_pathgrid(*r, out);
    }
    return true;
}

} // namespace keening::tes3
