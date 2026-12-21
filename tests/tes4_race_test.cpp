#include <keening/tes4/record_parser.hpp>

#include <cassert>
#include <cstdint>
#include <cstring>
#include <vector>

namespace {

void put_u32(keening::SubRecord& sub, uint32_t value) {
    sub.data.resize(4);
    std::memcpy(sub.data.data(), &value, sizeof(value));
}

void put_float(std::vector<uint8_t>& bytes, size_t offset, float value) {
    std::memcpy(bytes.data() + offset, &value, sizeof(value));
}

keening::SubRecord string_sub(const char* type, const char* value) {
    keening::SubRecord sub;
    sub.type = type;
    for (const char* c = value; *c; ++c) sub.data.push_back(static_cast<uint8_t>(*c));
    sub.data.push_back(0);
    return sub;
}

keening::SubRecord model_index(uint32_t index) {
    keening::SubRecord sub;
    sub.type = "INDX";
    put_u32(sub, index);
    return sub;
}

keening::ESMRecord make_fo3_race() {
    keening::ESMRecord record;
    record.type = "RACE";
    record.form_id = 0x01000001;
    record.subrecords.push_back(string_sub("EDID", "TestRace"));
    record.subrecords.push_back(string_sub("FULL", "Test Race"));

    keening::SubRecord data;
    data.type = "DATA";
    data.data.resize(36, 0);
    data.data[0] = 2; // skill index
    data.data[1] = 5; // skill bonus
    put_float(data.data, 16, 1.1f);
    put_float(data.data, 20, 1.2f);
    put_float(data.data, 24, 0.9f);
    put_float(data.data, 28, 1.0f);
    const uint32_t flags = 1;
    std::memcpy(data.data.data() + 32, &flags, sizeof(flags));
    record.subrecords.push_back(std::move(data));

    auto add_model_part = [&](const char* sex_marker, const char* path) {
        record.subrecords.push_back(string_sub(sex_marker, ""));
        record.subrecords.push_back(model_index(0));
        record.subrecords.push_back(string_sub("MODL", path));
        keening::SubRecord metadata;
        metadata.type = "MODB";
        metadata.data = {1, 2, 3, 4};
        record.subrecords.push_back(std::move(metadata));
    };
    record.subrecords.push_back(string_sub("NAM0", ""));
    add_model_part("MNAM", "Meshes\\Characters\\TestHead.nif");
    add_model_part("FNAM", "Meshes\\Characters\\TestHeadF.nif");
    record.subrecords.push_back(string_sub("NAM1", ""));
    add_model_part("MNAM", "Meshes\\Characters\\TestBody.nif");
    add_model_part("FNAM", "Meshes\\Characters\\TestBodyF.nif");

    keening::SubRecord voices;
    voices.type = "VTCK";
    put_u32(voices, 0x01000010);
    voices.data.resize(8);
    const uint32_t female_voice = 0x01000011;
    std::memcpy(voices.data.data() + 4, &female_voice, sizeof(female_voice));
    record.subrecords.push_back(std::move(voices));
    keening::SubRecord default_hair;
    default_hair.type = "DNAM";
    default_hair.data.resize(8);
    const uint32_t male_hair = 0x01000020;
    const uint32_t female_hair = 0x01000021;
    std::memcpy(default_hair.data.data(), &male_hair, sizeof(male_hair));
    std::memcpy(default_hair.data.data() + 4, &female_hair, sizeof(female_hair));
    record.subrecords.push_back(std::move(default_hair));
    keening::SubRecord hair;
    hair.type = "HNAM";
    hair.data.resize(8);
    std::memcpy(hair.data.data(), &male_hair, sizeof(male_hair));
    std::memcpy(hair.data.data() + 4, &female_hair, sizeof(female_hair));
    record.subrecords.push_back(std::move(hair));
    keening::SubRecord eyes;
    eyes.type = "ENAM";
    eyes.data.resize(4);
    const uint32_t eye_id = 0x01000030;
    std::memcpy(eyes.data.data(), &eye_id, sizeof(eye_id));
    record.subrecords.push_back(std::move(eyes));
    return record;
}

} // namespace

int main() {
    keening::tes4::RecordParser parser;
    auto record = make_fo3_race();

    for (const auto game : {keening::GameId::Fo3, keening::GameId::Fnv}) {
        std::vector<keening::tes4::RaceRecord> races;
        assert(parser.ingest_race(record, races, game));
        assert(races.size() == 1);
        const auto& race = races.front();
        assert(race.editor_id == "TestRace");
        assert(race.skill_bonuses.at(2) == 5);
        assert(race.male_height == 1.1f && race.female_height == 1.2f);
        assert(race.male_weight == 0.9f && race.female_weight == 1.0f);
        assert(race.race_flags == 1);
        assert(race.male_head_parts.size() == 1);
        assert(race.male_head_parts.front().model_path == "Meshes\\Characters\\TestHead.nif");
        assert(race.female_head_parts.front().model_path == "Meshes\\Characters\\TestHeadF.nif");
        assert(race.male_body_parts.front().model_path == "Meshes\\Characters\\TestBody.nif");
        assert(race.female_body_parts.front().model_path == "Meshes\\Characters\\TestBodyF.nif");
        assert(race.male_head_parts.front().model_metadata.at("MODB").size() == 4);
        assert(race.male_voice_id == 0x01000010);
        assert(race.female_voice_id == 0x01000011);
        assert(race.male_default_hair_id == 0x01000020);
        assert(race.female_default_hair_id == 0x01000021);
        assert(race.hair_ids.size() == 2);
        assert(race.eye_ids.size() == 1 && race.eye_ids.front() == 0x01000030);
        assert(race.raw_data.size() == 36);
    }

    // Non-Fallout decoding retains the earlier fields and raw DATA bytes.
    auto oblivion_race = make_fo3_race();
    std::vector<keening::tes4::RaceRecord> oblivion_records;
    assert(parser.ingest_race(oblivion_race, oblivion_records, keening::GameId::Tes4));
    assert(oblivion_records.front().male_head_parts.empty());
    assert(oblivion_records.front().raw_data.size() == 36);
}
