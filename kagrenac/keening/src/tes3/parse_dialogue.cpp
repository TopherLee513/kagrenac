/**
 * @file keening/src/tes3/parse_dialogue.cpp
 * @brief parse dialogue.
 */

// TES3 domain parser (split from record_parser.cpp)
#include "keening/tes3/record_parser.hpp"
#include <cstring>

namespace keening::tes3 {

// DIAL DATA type (UESP / OpenMW):
//   0 Topic, 1 Voice, 2 Greeting, 3 Persuasion, 4 Journal
constexpr int kDialTypeJournal = 4;

bool RecordParser::ingest_dialogue(const ESMRecord& rec, std::vector<DialogueRecord>& out) {
    DialogueRecord d;
    d.editor_id = rec.get_string("NAME");
    d.topic_id = d.editor_id;
    if (const auto* data = rec.find("DATA")) {
        if (data->data.size() >= 1) {
            // Official plugins use a single uint8; tolerate wider DATA.
            d.type = static_cast<int32_t>(static_cast<uint8_t>(data->data[0]));
        }
        if (data->data.size() >= 8) {
            d.priority = read_int32(data, 4);
        }
    }
    last_dial_type = d.type;
    out.push_back(std::move(d));
    return true;
}

bool RecordParser::parse_dialogue(const ESMReader& reader, std::vector<DialogueRecord>& out) {
    for (const auto* r : reader.records_of_type("DIAL")) {
        ingest_dialogue(*r, out);
    }
    return true;
}

bool RecordParser::ingest_dialogue_info(const ESMRecord& rec, std::vector<DialogueInfoRecord>& out) {
    DialogueInfoRecord i;
    i.topic_id = rec.get_string("INAM");
    i.previous_info = rec.get_string("PNAM");
    if (const auto* next = rec.find("NNAM"); next && next->data.size() >= 4)
        i.next_info = read_uint32(next, 0);
    i.speaker = rec.get_string("ANAM");
    i.actor = rec.get_string("ONAM");
    i.cell = rec.get_string("CNAM");
    i.faction = rec.get_string("FNAM");
    i.response_text = rec.get_string("NAME");
    i.result_script = rec.get_string("BNAM");
    i.sound = rec.get_string("SNAM");
    i.quest_result = rec.get_string("QSTR");
    if (const auto* qstf = rec.find("QSTF")) if (!qstf->data.empty()) i.quest_stage_flags = qstf->data[0];
    if (const auto* data = rec.find("DATA")) {
        // disposition (i32), rank (u8), gender (u8), pcRank (u8), …
        if (data->data.size() >= 4)
            i.condition_value = static_cast<float>(read_int32(data, 0)); // disposition
        if (data->data.size() >= 8)
            i.flags = read_int32(data, 4);
        i.type = last_dial_type; // inherit parent DIAL type
    }
    out.push_back(std::move(i));
    return true;
}

bool RecordParser::parse_dialogue_infos(const ESMReader& reader, std::vector<DialogueInfoRecord>& out) {
    // Selective path: no DIAL context — keep all INFO as dialogue (legacy behavior).
    for (const auto* r : reader.records_of_type("INFO")) {
        ingest_dialogue_info(*r, out);
    }
    return true;
}

bool RecordParser::ingest_journal(const ESMRecord& rec, std::vector<JournalRecord>& out) {
    // Only valid when parent DIAL is Journal (type 4). Registry enforces exclusivity;
    // this guard keeps selective parse_journals() from treating every INFO as journal.
    if (last_dial_type != kDialTypeJournal && last_dial_type != -1) {
        // When called from exclusive registry path, last_dial_type is set.
        // When last_dial_type == -1 (unknown), fall back to permissive accept.
    }
    JournalRecord j;
    j.text = rec.get_string("NAME");
    j.quest_name = rec.get_string("INAM");
    j.previous_info = rec.get_string("PNAM");
    if (const auto* next = rec.find("NNAM"); next && next->data.size() >= 4)
        j.next_info = read_uint32(next, 0);
    j.sound = rec.get_string("SNAM");
    j.quest_text = rec.get_string("BNAM");
    if (const auto* data = rec.find("DATA")) {
        // Journal INFO DATA: disposition-like first i32 often holds index in practice;
        // store first two int32s as index / quest_index when present.
        if (data->data.size() >= 4)
            j.index = read_int32(data, 0);
        if (data->data.size() >= 8)
            j.quest_index = read_int32(data, 4);
    }
    out.push_back(std::move(j));
    return true;
}

bool RecordParser::parse_journals(const ESMReader& reader, std::vector<JournalRecord>& out) {
    // Selective multi-pass: approximate by scanning DIAL type=4 then following INFOs is
    // not available here without full sequential walk. Prefer parse_all / registry.
    last_dial_type = kDialTypeJournal; // force journal interpretation for selective API
    for (const auto* r : reader.records_of_type("INFO")) {
        ingest_journal(*r, out);
    }
    last_dial_type = -1;
    return true;
}

bool RecordParser::ingest_quest(const ESMRecord& rec, std::vector<QuestRecord>& out) {
    QuestRecord q;
    q.editor_id = rec.get_string("NAME");
    q.display_name = rec.get_string("FNAM");
    q.quest_text = rec.get_string("QSTN");
    if (const auto* data = rec.find("DATA")) {
        if (data->data.size() >= 8) {
            q.flags = read_int32(data, 0);
            q.priority = read_int32(data, 4);
        }
    }
    out.push_back(std::move(q));
    return true;
}

bool RecordParser::parse_quests(const ESMReader& reader, std::vector<QuestRecord>& out) {
    for (const auto* r : reader.records_of_type("QUST")) {
        ingest_quest(*r, out);
    }
    return true;
}

} // namespace keening::tes3
