/**
 * @file keening/src/tes3/parse_scripts.cpp
 * @brief parse scripts.
 */

// TES3 domain parser (split from record_parser.cpp)
#include "keening/tes3/record_parser.hpp"
#include <cstring>

namespace keening::tes3 {

bool RecordParser::ingest_script(const ESMRecord& rec, std::vector<ScriptRecord>& out) {
        ScriptRecord s;
        s.editor_id = rec.get_string("SCHD");
        if (s.editor_id.empty()) s.editor_id = rec.get_string("NAME");
        if (const auto* schd = rec.find("SCHD")) {
            if (schd->data.size() >= 52) {
                s.editor_id = std::string(reinterpret_cast<const char*>(schd->data.data()), 32).c_str();
                s.num_variables = read_uint32(schd, 32);
                s.num_refs = read_uint32(schd, 36);
                s.script_flags = read_uint32(schd, 40);
                s.script_type = read_uint32(schd, 44);
            }
        }
        if (const auto* scdt = rec.find("SCDT")) {
            s.bytecode.assign(scdt->data.begin(), scdt->data.end());
        }
        if (const auto* scvr = rec.find("SCVR")) {
            // Parse variable names
            std::string var_data = scvr->as_string();
            size_t pos = 0;
            while (pos < var_data.size()) {
                ScriptVariable var;
                size_t end = var_data.find('\0', pos);
                if (end == std::string::npos) break;
                var.name = var_data.substr(pos, end - pos);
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
                s.volume = data->data[0] / 255.0f;
                s.min_distance = data->data[1];
                s.max_distance = data->data[2];
            } else if (data->data.size() >= 12) {
                s.volume = read_float(data, 0);
                s.min_distance = read_uint32(data, 4);
                s.max_distance = read_uint32(data, 8);
                s.flags = read_uint32(data, 12);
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
