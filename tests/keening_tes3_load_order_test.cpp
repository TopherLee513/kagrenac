#include <keening/core/esm_reader.hpp>
#include <keening/core/esm_writer.hpp>
#include <keening/tes3/record_parser.hpp>

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <iostream>

namespace fs = std::filesystem;

static keening::ESMRecord make_header(const std::string& author) {
    keening::ESMRecord header;
    header.type = "TES3";
    keening::SubRecord hedr;
    hedr.type = "HEDR";
    hedr.data.resize(300);
    std::copy(author.begin(), author.end(), hedr.data.begin() + 8);
    const uint32_t count = 1;
    std::memcpy(hedr.data.data() + 296, &count, sizeof(count));
    header.subrecords.push_back(std::move(hedr));
    return header;
}

static keening::ESMRecord make_unknown_record(uint8_t byte) {
    keening::ESMRecord record;
    record.type = "ZZZZ";
    record.auxiliary = 0x12345678;
    record.flags = 0x87654321;
    keening::SubRecord subrecord;
    subrecord.type = "XTRA";
    subrecord.data = {byte, 0, 0xff};
    record.subrecords.push_back(std::move(subrecord));
    return record;
}

int main() {
    const fs::path root = fs::temp_directory_path() / "kagrenac-tes3-load-order-test";
    const fs::path input = root / "input";
    const fs::path output = root / "output";
    fs::remove_all(root);
    fs::create_directories(input);
    std::string error;

    const auto base_record = make_unknown_record(0x31);
    const auto mod_record = make_unknown_record(0x72);
    if (!keening::ESMWriter::write_tes3((input / "Base.esm").string(), make_header("base"),
                                       {base_record}, error)
        || !keening::ESMWriter::write_tes3((input / "Addon.esp").string(), make_header("addon"),
                                           {mod_record}, error)) {
        std::cerr << error << '\n';
        return 1;
    }

    keening::tes3::WorldData world;
    keening::tes3::RecordParser parser;
    const std::vector<std::string> plugins{
        (input / "Base.esm").string(), (input / "Addon.esp").string()};
    if (!parser.parse_load_order(plugins, world, &error)) {
        std::cerr << error << '\n';
        return 1;
    }
    if (world.plugin_layers.size() != 2 || world.raw_records.size() != 2
        || world.plugin_layers[0].first_record != 0 || world.plugin_layers[0].record_count != 1
        || world.plugin_layers[1].first_record != 1 || world.plugin_layers[1].record_count != 1
        || world.plugin_layers[1].header.author != "addon"
        || world.raw_records[0].subrecords[0].data[0] != 0x31
        || world.raw_records[1].subrecords[0].data[0] != 0x72) {
        std::cerr << "TES3 source layer boundaries or raw payloads were not retained\n";
        return 1;
    }
    if (!parser.save_load_order(world, output.string(), &error)) {
        std::cerr << error << '\n';
        return 1;
    }

    for (const auto& filename : {"Base.esm", "Addon.esp"}) {
        keening::ESMReader reader;
        if (!reader.load((output / filename).string()) || reader.get_records().size() != 1
            || reader.get_records()[0].type != "ZZZZ"
            || reader.get_records()[0].subrecords[0].type != "XTRA") {
            std::cerr << "failed to reload exported TES3 layer " << filename << '\n';
            return 1;
        }
    }
    fs::remove_all(root);
    std::cout << "TES3 load-order layer preservation and export PASS\n";
    return 0;
}
