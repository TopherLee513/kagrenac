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
    last_dial_topic_id = d.editor_id;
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
    i.info_id = rec.get_string("INAM");
    i.topic_id = last_dial_topic_id;
    i.previous_info = rec.get_string("PNAM");
    if (const auto* next = rec.find("NNAM"); next && next->data.size() >= 4)
        i.next_info = read_uint32(next, 0);
    i.actor = rec.get_string("ONAM");
    i.speaker = i.actor;
    i.race = rec.get_string("RNAM");
    i.class_id = rec.get_string("CNAM");
    i.faction = rec.get_string("FNAM");
    i.cell = rec.get_string("ANAM");
    i.player_faction = rec.get_string("DNAM");
    i.response_text = rec.get_string("NAME");
    i.result_script = rec.get_string("BNAM");
    i.sound = rec.get_string("SNAM");
    i.quest_result = rec.get_string("QSTR");
    if (const auto* qstf = rec.find("QSTF")) if (!qstf->data.empty()) i.quest_stage_flags = qstf->data[0];
    i.flags = static_cast<int32_t>(rec.flags);
    if (const auto* data = rec.find("DATA")) {
        // DATA is 12 bytes: DIAL type/unknown, disposition, speaker rank,
        // speaker gender, player rank, and one reserved byte.
        if (data->data.size() >= 4) i.data_type = read_int32(data, 0);
        if (data->data.size() >= 8) {
            i.disposition = read_int32(data, 4);
            i.condition_value = static_cast<float>(i.disposition);
        }
        if (data->data.size() >= 9) {
            const uint8_t rank = read_uint8(data, 8);
            i.speaker_rank = rank == 0xff ? -1 : static_cast<int32_t>(rank);
        }
        if (data->data.size() >= 10) {
            const uint8_t gender = read_uint8(data, 9);
            i.speaker_gender = gender == 0xff ? -1 : static_cast<int32_t>(gender);
        }
        if (data->data.size() >= 11) {
            const uint8_t rank = read_uint8(data, 10);
            i.player_rank = rank == 0xff ? -1 : static_cast<int32_t>(rank);
        }
        if (data->data.size() >= 12) i.data_unknown = read_uint8(data, 11);
    }
    i.type = last_dial_type; // inherit parent DIAL type
    DialogueCondition* pending_condition = nullptr;
    for (const auto& sub : rec.subrecords) {
        if (sub.type == "SCVR") {
            DialogueCondition condition;
            condition.raw_scv = sub.data;
            if (sub.data.size() >= 5) {
                condition.index_code = static_cast<char>(sub.data[0]);
                condition.type_code = static_cast<char>(sub.data[1]);
                condition.function_code.assign(
                    reinterpret_cast<const char*>(sub.data.data() + 2), 2);
                condition.comparison_code = static_cast<char>(sub.data[4]);
                // TES3 encodes function conditions without a variable name.
                // For the other condition types, retain the trailing ID bytes
                // without assuming that they are NUL terminated.
                if (condition.type_code != '1' && sub.data.size() > 5) {
                    const auto* begin = reinterpret_cast<const char*>(sub.data.data() + 5);
                    std::size_t length = sub.data.size() - 5;
                    while (length > 0 && begin[length - 1] == '\0') --length;
                    condition.name.assign(begin, length);
                }
            }
            i.parsed_conditions.push_back(std::move(condition));
            pending_condition = &i.parsed_conditions.back();
        } else if (sub.type == "INTV" && pending_condition && sub.data.size() >= 4) {
            pending_condition->int_value = read_int32(&sub);
            pending_condition->has_int_value = true;
            pending_condition = nullptr;
        } else if (sub.type == "FLTV" && pending_condition && sub.data.size() >= 4) {
            pending_condition->float_value = read_float(&sub);
            pending_condition->has_float_value = true;
            pending_condition = nullptr;
        }
    }
    out.push_back(std::move(i));
    return true;
}

bool RecordParser::parse_dialogue_infos(const ESMReader& reader, std::vector<DialogueInfoRecord>& out) {
    last_dial_type = -1;
    last_dial_topic_id.clear();
    for (const auto& record : reader.get_records()) {
        if (record.type == "DIAL") {
            std::vector<DialogueRecord> ignored;
            ingest_dialogue(record, ignored);
        } else if (record.type == "INFO" && last_dial_type != kDialTypeJournal && last_dial_type >= 0) {
            ingest_dialogue_info(record, out);
        }
    }
    last_dial_type = -1;
    last_dial_topic_id.clear();
    return true;
}

bool RecordParser::ingest_journal(const ESMRecord& rec, std::vector<JournalRecord>& out) {
    // Only valid when parent DIAL is Journal (type 4). Registry enforces exclusivity;
    // this guard keeps selective parse_journals() from treating every INFO as journal.
    JournalRecord j;
    j.info_id = rec.get_string("INAM");
    j.text = rec.get_string("NAME");
    j.quest_name = last_dial_topic_id;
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
    last_dial_type = -1;
    last_dial_topic_id.clear();
    for (const auto& record : reader.get_records()) {
        if (record.type == "DIAL") {
            std::vector<DialogueRecord> ignored;
            ingest_dialogue(record, ignored);
        } else if (record.type == "INFO" && last_dial_type == kDialTypeJournal) {
            ingest_journal(record, out);
        }
    }
    last_dial_type = -1;
    last_dial_topic_id.clear();
    return true;
}

bool RecordParser::ingest_quest(const ESMRecord& rec, std::vector<QuestRecord>& out) {
    QuestRecord q;
    q.source_subrecords = rec.subrecords;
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
