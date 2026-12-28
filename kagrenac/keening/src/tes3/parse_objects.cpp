/**
 * @file keening/src/tes3/parse_objects.cpp
 * @brief parse objects.
 */

// TES3 domain parser (split from record_parser.cpp)
#include "keening/tes3/record_parser.hpp"
#include <cstring>
#include <cstdint>

namespace keening::tes3 {

bool RecordParser::ingest_static(const ESMRecord& rec, std::vector<StaticRecord>& out) {
        StaticRecord s;
        s.editor_id = rec.get_string("NAME");
        s.model_path = rec.get_string("MODL");
        s.display_name = rec.get_string("FNAM");
        s.script_id = rec.get_string("SCRI");
        out.push_back(std::move(s));
    return true;
}

bool RecordParser::parse_statics(const ESMReader& reader, std::vector<StaticRecord>& out) {
    for (const auto* r : reader.records_of_type("STAT")) {
        ingest_static(*r, out);
    }
    return true;
}

bool RecordParser::ingest_container(const ESMRecord& rec, std::vector<ContainerRecord>& out) {
        ContainerRecord c;
        c.editor_id = rec.get_string("NAME");
        c.model_path = rec.get_string("MODL");
        c.script_id = rec.get_string("SCRI");
        if (const auto* cndt = rec.find("CNDT")) {
            if (cndt->data.size() >= 4) c.weight = read_float(cndt, 0);
        }
        if (const auto* flag = rec.find("FLAG")) {
            if (flag->data.size() >= 4) c.flags = read_uint32(flag, 0);
        }
        if (const auto* data = rec.find("DATA")) {
            if (data->data.size() >= 8) {
                c.capacity = read_uint32(data, 0);
                c.organic = read_uint32(data, 4);
            }
        }
        parse_container_items(rec, c.items);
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
        d.editor_id = rec.get_string("NAME");
        d.model_path = rec.get_string("MODL");
        d.script_id = rec.get_string("SCRI");
        d.teleport_destination = rec.get_string("DNAM");
        d.key_id = rec.get_string("KNAM");
        d.trap_id = rec.get_string("TNAM");
        d.destination_cell = rec.get_string("DODT");
        if (const auto* flag = rec.find("FLAG")) {
            if (flag->data.size() >= 4) d.flags = read_uint32(flag, 0);
        }
        if (const auto* data = rec.find("DATA")) {
            if (data->data.size() >= 4) d.open_delay = read_float(data, 0);
        }
        if (const auto* lkdt = rec.find("LKDT")) {
            if (lkdt->data.size() >= 4) d.lock_level = read_int32(lkdt, 0);
        }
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
        a.editor_id = rec.get_string("NAME");
        a.model_path = rec.get_string("MODL");
        a.script_id = rec.get_string("SCRI");
        a.sound_id = rec.get_string("SNAM");
        a.display_name = rec.get_string("FNAM");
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
        l.editor_id = rec.get_string("NAME");
        l.model_path = rec.get_string("MODL");
        l.texture_path = rec.get_string("ITEX");
        l.script_id = rec.get_string("SCRI");
        l.sound_id = rec.get_string("SNAM");
        if (const auto* lhdt = rec.find("LHDT")) {
            if (lhdt->data.size() >= 24) {
                l.weight = read_float(lhdt, 0);
                l.value = static_cast<float>(read_int32(lhdt, 4));
                l.time = static_cast<float>(read_int32(lhdt, 8));
                l.radius = static_cast<float>(read_int32(lhdt, 12));
                l.color.r = lhdt->data[16] / 255.f;
                l.color.g = lhdt->data[17] / 255.f;
                l.color.b = lhdt->data[18] / 255.f;
                l.flags = read_uint32(lhdt, 20);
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

void RecordParser::parse_container_items(const ESMRecord& rec,
                                         std::vector<ContainerItem>& items) {
    // Same NPCO layout as inventory; negative counts mean restocking
    for (const auto& sub : rec.subrecords) {
        if (sub.type != "NPCO" || sub.data.size() < 5) continue;
        ContainerItem item;
        int32_t count = 0;
        std::memcpy(&count, sub.data.data(), 4);
        item.restocking = count < 0;
        const auto magnitude = count < 0 ? -static_cast<int64_t>(count)
                                         : static_cast<int64_t>(count);
        item.count = static_cast<uint32_t>(magnitude);
        std::string id(reinterpret_cast<const char*>(sub.data.data() + 4),
                       sub.data.size() - 4);
        item.item_id = id.c_str();
        if (!item.item_id.empty())
            items.push_back(std::move(item));
    }
}

} // namespace keening::tes3
