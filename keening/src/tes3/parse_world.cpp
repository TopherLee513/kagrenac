/**
 * @file keening/src/tes3/parse_world.cpp
 * @brief parse world.
 */

// TES3 domain parser (split from record_parser.cpp)
#include "keening/tes3/record_parser.hpp"
#include <cstring>

namespace keening::tes3 {

void RecordParser::parse_full_reference(const ESMRecord& rec, CellReference& ref) {
    ref = CellReference{};
    for (const auto& sub : rec.subrecords) {
        if (sub.type == "NAME") ref.object_id = sub.as_string();
        else if (sub.type == "FRMR" && sub.data.size() >= 4) ref.refr_index = read_uint32(&sub, 0);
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
}

void RecordParser::parse_cell_references(const ESMRecord& rec, CellRecord& cell) {
    CellReference cur; bool have_ref=false;
    for (const auto& sub : rec.subrecords) {
        // A TES3 CELL is an ordered stream of FRMR + reference subrecords.
        // Preserve that ordering in the raw record store; this semantic pass only
        // builds the convenient per-reference view.
        if (sub.type == "FRMR") {
            if (have_ref) cell.references.push_back(std::move(cur));
            cur=CellReference{}; have_ref=true;
        } else if (!have_ref) {
            continue;
        } else if (sub.type == "NAME") cur.object_id=sub.as_string();
        else if (sub.type == "DELE") cur.deleted=true;
        else if (sub.type == "DATA" && sub.data.size() >= 24) { cur.position=read_vector3(&sub,0); cur.rotation=read_vector3(&sub,12); }
        else if (sub.type == "XSCL" && sub.data.size() >= 4) { cur.scale=read_float(&sub,0); cur.has_scale=true; }
        else if (sub.type == "FLAG" && sub.data.size() >= 4) cur.flags=read_uint32(&sub,0);
        else if (sub.type == "ANAM" || sub.type == "ONAM") cur.owner=sub.as_string();
        else if (sub.type == "RNAM" && sub.data.size() >= 4) cur.owner_rank=read_int32(&sub,0);
        else if (sub.type == "GNAM" || sub.type == "BNAM") cur.global_variable=sub.as_string();
        else if (sub.type == "SCRI") cur.script_id=sub.as_string();
        else if (sub.type == "SNAM") cur.sound_id=sub.as_string();
        else if (sub.type == "NPCO" && sub.data.size() >= 5) { int32_t count=read_int32(&sub,0); std::string id(reinterpret_cast<const char*>(sub.data.data()+4),sub.data.size()-4); id=id.c_str(); cur.inventory.emplace_back(std::move(id),count); }
        else if (sub.type == "DODT" && sub.data.size() >= 24) { cur.destination_position=read_vector3(&sub,0); cur.destination_rotation=read_vector3(&sub,12); cur.has_destination=true; }
        else if (sub.type == "DNAM") cur.destination_cell=sub.as_string();
        else if (sub.type == "CNDT" && sub.data.size() >= 8) { cur.destination_grid_x=read_int32(&sub,0); cur.destination_grid_y=read_int32(&sub,4); cur.has_destination_grid=true; }
        else if (sub.type == "LKID") cur.lock_id=sub.as_string();
        else if ((sub.type == "LKDT" || sub.type == "FLTV") && sub.data.size() >= 4) { cur.lock_level=read_int32(&sub,0); if(sub.type=="FLTV") { cur.lock_level_fl_tv=read_int32(&sub,0); cur.has_lock_level_fl_tv=true; } }
        else if (sub.type == "TNAM") cur.trap_id=sub.as_string();
        else if (sub.type == "KNAM") cur.key_id=sub.as_string();
        else if (sub.type == "HNAM" && sub.data.size() >= 4) cur.health=read_float(&sub,0);
        else if (sub.type == "ENAM") cur.enchantment_id=sub.as_string();
        else if (sub.type == "XNAM" && sub.data.size() >= 4) cur.enchantment_charge=read_int32(&sub,0);
        else if (sub.type == "XCHG" && sub.data.size() >= 4) cur.enchantment_charge_float=read_float(&sub,0);
        else if (sub.type == "XSOL") cur.soul_id=sub.as_string();
        else if (sub.type == "FNAM") cur.owner_faction=sub.as_string();
        else if (sub.type == "INTV" && sub.data.size() >= 4) { cur.uses_remaining=read_int32(&sub,0); cur.has_uses_remaining=true; }
        else if (sub.type == "NAM9" && sub.data.size() >= 4) cur.nam9=read_uint32(&sub,0);
        else if (sub.type == "UNAM") cur.blocked=true;
    }
    if (have_ref) cell.references.push_back(std::move(cur));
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
            // height_offset float + 65*65 int8 deltas (+ optional unk)
            if (vhgt->data.size() >= 4 + 65 * 65) {
                land.height_offset = read_float(vhgt, 0);
                land.heights.assign(vhgt->data.begin() + 4, vhgt->data.begin() + 4 + 65 * 65);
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
        cell.editor_id = rec.get_string("NAME");
        if (const auto* data = rec.find("DATA")) {
            if (data->data.size() >= 4) {
                cell.flags = read_uint32(data, 0);
                cell.is_interior = (cell.flags & 0x01) != 0;
                cell.has_water = (cell.flags & 0x02) != 0;
                cell.illegal_to_sleep = (cell.flags & 0x04) != 0;
                cell.behave_like_exterior = (cell.flags & 0x80) != 0;
            }
            if (!cell.is_interior && data->data.size() >= 12) {
                cell.grid_x = read_int32(data, 4);
                cell.grid_y = read_int32(data, 8);
            }
        }
        cell.region = rec.get_string("RGNN");
        if (const auto* nam0 = rec.find("NAM0")) {
            if (nam0->data.size() >= 4) { cell.reference_count = read_uint32(nam0, 0); cell.has_reference_count = true; }
        }
        if (const auto* nam5 = rec.find("NAM5")) {
            if (nam5->data.size() >= 4) { cell.map_color = read_uint32(nam5, 0); cell.has_map_color = true; }
        }
        if (const auto* nam9 = rec.find("NAM9")) {
            if (nam9->data.size() >= 4) cell.nam9 = read_uint32(nam9, 0);
        }
        if (const auto* whgt = rec.find("WHGT")) {
            cell.water_height = read_float(whgt, 0);
            cell.has_water_height = true;
        }
        if (const auto* ambi = rec.find("AMBI")) {
            if (ambi->data.size() >= 16) {
                cell.ambient_color = read_uint32(ambi, 0);
                cell.sunlight_color = read_uint32(ambi, 4);
                cell.fog_color = read_uint32(ambi, 8);
                cell.fog_density = read_float(ambi, 12);
                cell.has_ambient = true;
            }
        }
        parse_cell_references(rec, cell);
        // Exterior cells often have empty NAME — use grid key as stable identity.
        if (cell.editor_id.empty() && !cell.is_interior) {
            cell.editor_id = cell.grid_key();
        }
        out.push_back(std::move(cell));
    return true;
}

bool RecordParser::parse_cells(const ESMReader& reader, std::vector<CellRecord>& out) {
    for (const auto* r : reader.records_of_type("CELL")) {
        ingest_cell(*r, out);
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
    for(const auto& sub:rec.subrecords) if(sub.type=="SNAM") r.sounds.push_back(sub.as_string());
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
                pt.position = read_vector3(pgrp, i * 16);
                if (pgrp->data.size() >= i * 16 + 16)
                    pt.connections = read_uint32(pgrp, i * 16 + 12);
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
