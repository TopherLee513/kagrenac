/**
 * @file keening/src/tes3/parse_scripts.cpp
 * @brief parse scripts.
 */

// TES3 domain parser (split from record_parser.cpp)
#include "keening/tes3/record_parser.hpp"
#include <algorithm>
#include <cstring>

namespace keening::tes3 {

bool RecordParser::ingest_script(const ESMRecord& rec, std::vector<ScriptRecord>& out) {
        ScriptRecord s;
        s.source_subrecords = rec.subrecords;
        s.editor_id = rec.get_string("SCHD");
        if (s.editor_id.empty()) s.editor_id = rec.get_string("NAME");
        if (const auto* schd = rec.find("SCHD")) {
            if (schd->data.size() >= 52) {
                const auto name_end = std::find(schd->data.begin(), schd->data.begin() + 32, 0);
                s.editor_id = std::string(reinterpret_cast<const char*>(schd->data.data()),
                    static_cast<size_t>(name_end - schd->data.begin()));
                s.num_shorts = read_uint32(schd, 32);
                s.num_longs = read_uint32(schd, 36);
                s.num_floats = read_uint32(schd, 40);
                s.script_data_size = read_uint32(schd, 44);
                s.local_variable_size = read_uint32(schd, 48);
                s.num_variables = s.num_shorts + s.num_longs + s.num_floats;
            }
        }
        if (const auto* scdt = rec.find("SCDT")) {
            s.bytecode.assign(scdt->data.begin(), scdt->data.end());
        }
        if (const auto* scvr = rec.find("SCVR")) {
            // SCVR is a sequence of NUL-terminated names. Read the raw bytes:
            // as_string() deliberately strips trailing NULs and drops the final name.
            const auto& var_data = scvr->data;
            size_t pos = 0;
            while (pos < var_data.size()) {
                ScriptVariable var;
                const auto end_it = std::find(var_data.begin() + static_cast<std::ptrdiff_t>(pos),
                    var_data.end(), uint8_t{0});
                if (end_it == var_data.end()) break;
                const size_t end = static_cast<size_t>(end_it - var_data.begin());
                var.name.assign(reinterpret_cast<const char*>(var_data.data() + pos), end - pos);
                const size_t index = s.variables.size();
                var.index = static_cast<int32_t>(index);
                if (index < s.num_shorts) var.type = "short";
                else if (index < static_cast<size_t>(s.num_shorts) + s.num_longs) var.type = "long";
                else if (index < s.num_variables) var.type = "float";
                s.variables.push_back(var);
                pos = end + 1;
            }
        }
        s.source_code = rec.get_string("SCTX");
        out.push_back(std::move(s));
    return true;
}

bool RecordParser::parse_scripts(const ESMReader& reader, std::vector<ScriptRecord>& out) {
    for (const auto* r : reader.records_of_type("SCPT")) {
        ingest_script(*r, out);
    }
    return true;
}

bool RecordParser::ingest_start_script(const ESMRecord& rec, std::vector<StartScriptRecord>& out) {
        StartScriptRecord s;
        s.editor_id = rec.get_string("DATA");
        if (s.editor_id.empty()) s.editor_id = rec.get_string("NAME");
        s.script_id = rec.get_string("NAME");
        out.push_back(std::move(s));
    return true;
}

bool RecordParser::parse_start_scripts(const ESMReader& reader, std::vector<StartScriptRecord>& out) {
    for (const auto* r : reader.records_of_type("SSCR")) {
        ingest_start_script(*r, out);
    }
    return true;
}

bool RecordParser::ingest_sound(const ESMRecord& rec, std::vector<SoundRecord>& out) {
        SoundRecord s;
        s.editor_id = rec.get_string("NAME");
        s.sound_path = rec.get_string("FNAM");
        s.display_name = rec.get_string("FNAM");
        if (const auto* data = rec.find("DATA")) {
            if (data->data.size() == 3) {
                s.volume_byte = data->data[0];
                s.min_range = data->data[1];
                s.max_range = data->data[2];
                s.volume = static_cast<float>(s.volume_byte) / 255.0f;
                s.min_distance = s.min_range;
                s.max_distance = s.max_range;
            }
        }
        out.push_back(std::move(s));
    return true;
}

bool RecordParser::parse_sounds(const ESMReader& reader, std::vector<SoundRecord>& out) {
    for (const auto* r : reader.records_of_type("SOUN")) {
        ingest_sound(*r, out);
    }
    return true;
}

bool RecordParser::ingest_sound_generator(const ESMRecord& rec, std::vector<SoundGeneratorRecord>& out) {
        SoundGeneratorRecord s;
        s.editor_id = rec.get_string("NAME");
        s.sound_id = rec.get_string("SNAM");
        if (const auto* data = rec.find("DATA")) {
            if (data->data.size() >= 8) {
                s.type = read_uint32(data, 0);
                s.flags = read_uint32(data, 4);
            }
        }
        out.push_back(std::move(s));
    return true;
}

bool RecordParser::parse_sound_generators(const ESMReader& reader, std::vector<SoundGeneratorRecord>& out) {
    for (const auto* r : reader.records_of_type("SNDG")) {
        ingest_sound_generator(*r, out);
    }
    return true;
}

} // namespace keening::tes3
