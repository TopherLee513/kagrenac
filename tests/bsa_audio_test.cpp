/**
 * @file tests/bsa_audio_test.cpp
 * @brief Regression test for TES3 BSA audio discovery and extraction.
 */

#include <sunder/bsa_reader.hpp>
#include <sunder/stream.hpp>

#include <cassert>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include <zlib.h>

namespace fs = std::filesystem;

static uint64_t tes3_hash(std::string path) {
    for (char& c : path) {
        if (c == '/') c = '\\';
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    const unsigned full_len = static_cast<unsigned>(path.size());
    const unsigned half_len = full_len >> 1;
    unsigned sum = 0, off = 0, i = 0;
    for (; i < half_len; ++i) {
        const unsigned temp = static_cast<unsigned>(static_cast<unsigned char>(path[i])) << (off & 0x1Fu);
        sum ^= temp;
        off += 8;
    }
    const uint32_t h1 = sum;
    sum = 0;
    off = 0;
    for (; i < full_len; ++i) {
        const unsigned temp = static_cast<unsigned>(static_cast<unsigned char>(path[i])) << (off & 0x1Fu);
        sum ^= temp;
        const unsigned n = temp & 0x1Fu;
        if (n != 0) sum = (sum << (32u - n)) | (sum >> n);
        off += 8;
    }
    return (static_cast<uint64_t>(sum) << 32) | h1;
}

static void write_test_bsa(const fs::path& path) {
    struct Entry { std::string name; std::vector<uint8_t> data; };
    const std::vector<Entry> entries = {
        {"Sound\\Fx\\test.wav", {'W','A','V'}},
        {"Music\\test.mp3", {'M','P','3'}},
    };

    std::string names;
    std::vector<uint32_t> name_offsets;
    for (const auto& entry : entries) {
        name_offsets.push_back(static_cast<uint32_t>(names.size()));
        names += entry.name;
        names.push_back('\0');
    }

    const uint32_t count = static_cast<uint32_t>(entries.size());
    const uint32_t hash_offset = 12u * count + static_cast<uint32_t>(names.size());
    std::vector<uint8_t> bytes;
    auto append_u32 = [&](uint32_t value) {
        for (unsigned i = 0; i < 4; ++i) bytes.push_back(static_cast<uint8_t>((value >> (i * 8)) & 0xffu));
    };
    auto append_u64 = [&](uint64_t value) {
        for (unsigned i = 0; i < 8; ++i) bytes.push_back(static_cast<uint8_t>((value >> (i * 8)) & 0xffu));
    };

    append_u32(0x100u);
    append_u32(hash_offset);
    append_u32(count);

    uint32_t relative_offset = 0;
    for (const auto& entry : entries) {
        append_u32(static_cast<uint32_t>(entry.data.size()));
        append_u32(relative_offset);
        relative_offset += static_cast<uint32_t>(entry.data.size());
    }
    for (const auto offset : name_offsets) append_u32(offset);
    bytes.insert(bytes.end(), names.begin(), names.end());
    for (const auto& entry : entries) append_u64(tes3_hash(entry.name));
    for (const auto& entry : entries) bytes.insert(bytes.end(), entry.data.begin(), entry.data.end());

    std::ofstream out(path, std::ios::binary);
    assert(out);
    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    assert(out);
}

static void append_u32(std::vector<uint8_t>& bytes, uint32_t value) {
    for (unsigned i = 0; i < 4; ++i) bytes.push_back(static_cast<uint8_t>((value >> (i * 8)) & 0xffu));
}
static void append_u64(std::vector<uint8_t>& bytes, uint64_t value) {
    for (unsigned i = 0; i < 8; ++i) bytes.push_back(static_cast<uint8_t>((value >> (i * 8)) & 0xffu));
}

static const std::vector<uint8_t> tes4_payload = {'O','B','L','A','U','D','I','O'};

static void write_test_tes4_bsa(const fs::path& path) {
    const std::string folder = "Sound";
    const std::string filename = "Test.wav";
    const uint32_t file_name_length = static_cast<uint32_t>(filename.size() + 1);
    const uint32_t file_data_offset = 36u + 16u + 1u + static_cast<uint32_t>(folder.size() + 1) +
                                      16u + file_name_length;
    std::vector<uint8_t> bytes;
    bytes.insert(bytes.end(), {'B','S','A','\0'});
    append_u32(bytes, 103);
    append_u32(bytes, 36);
    append_u32(bytes, 0);
    append_u32(bytes, 1);
    append_u32(bytes, 1);
    append_u32(bytes, static_cast<uint32_t>(folder.size() + 1));
    append_u32(bytes, file_name_length);
    append_u32(bytes, 0);
    append_u64(bytes, 0);
    append_u32(bytes, 1);
    append_u32(bytes, 52u + file_name_length); // TES4 stores block offsets past the filename table.
    bytes.push_back(static_cast<uint8_t>(folder.size() + 1));
    bytes.insert(bytes.end(), folder.begin(), folder.end());
    bytes.push_back('\0');
    append_u64(bytes, 0);
    append_u32(bytes, static_cast<uint32_t>(tes4_payload.size()));
    append_u32(bytes, file_data_offset);
    bytes.insert(bytes.end(), filename.begin(), filename.end());
    bytes.push_back('\0');
    bytes.insert(bytes.end(), tes4_payload.begin(), tes4_payload.end());
    std::ofstream out(path, std::ios::binary);
    assert(out);
    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    assert(out);
}

static std::vector<uint8_t> zlib_payload(const std::vector<uint8_t>& input) {
    uLongf compressed_size = compressBound(static_cast<uLong>(input.size()));
    std::vector<uint8_t> compressed(compressed_size);
    const int result = compress2(compressed.data(), &compressed_size, input.data(),
                                 static_cast<uLong>(input.size()), Z_BEST_SPEED);
    assert(result == Z_OK);
    compressed.resize(compressed_size);
    std::vector<uint8_t> payload;
    payload.reserve(4 + compressed.size());
    append_u32(payload, static_cast<uint32_t>(input.size()));
    payload.insert(payload.end(), compressed.begin(), compressed.end());
    return payload;
}

static void write_test_fo3_bsa(const fs::path& path) {
    const std::string folder = "Meshes";
    const std::vector<std::string> filenames = {"compressed.nif", "stored.nif", "empty.txt"};
    const std::vector<std::vector<uint8_t>> payloads = {
        zlib_payload({'N', 'I', 'F', '-', 'C', 'O', 'M', 'P'}),
        {'N', 'I', 'F', '-', 'R', 'A', 'W'},
        {},
    };
    const uint32_t file_name_length = static_cast<uint32_t>(
        filenames[0].size() + 1 + filenames[1].size() + 1 + filenames[2].size() + 1);
    const uint32_t folder_name_length = static_cast<uint32_t>(folder.size() + 1);
    const uint32_t first_payload_offset = 36u + 16u + 1u + folder_name_length + 3u * 16u + file_name_length;
    const uint32_t second_payload_offset = first_payload_offset + static_cast<uint32_t>(payloads[0].size());
    const uint32_t empty_payload_offset = second_payload_offset + static_cast<uint32_t>(payloads[1].size());

    std::vector<uint8_t> bytes;
    bytes.insert(bytes.end(), {'B', 'S', 'A', '\0'});
    append_u32(bytes, 104); // Fallout 3 BSA version.
    append_u32(bytes, 36);
    append_u32(bytes, 0x4); // Files are compressed unless a file toggles this flag.
    append_u32(bytes, 1); // Folder count.
    append_u32(bytes, 3); // File count.
    append_u32(bytes, folder_name_length);
    append_u32(bytes, file_name_length);
    append_u32(bytes, 0);

    append_u64(bytes, 0); // Folder hash is not used by path lookup.
    append_u32(bytes, 3);
    append_u32(bytes, 52u + file_name_length); // TES4 folder-block offset includes the filename table length.

    bytes.push_back(static_cast<uint8_t>(folder_name_length));
    bytes.insert(bytes.end(), folder.begin(), folder.end());
    bytes.push_back('\0');
    append_u64(bytes, 0);
    append_u32(bytes, static_cast<uint32_t>(payloads[0].size()));
    append_u32(bytes, first_payload_offset);
    append_u64(bytes, 0);
    append_u32(bytes, static_cast<uint32_t>(payloads[1].size()) | 0x40000000u);
    append_u32(bytes, second_payload_offset);
    append_u64(bytes, 0);
    append_u32(bytes, 0x40000000u); // Empty file, explicitly uncompressed.
    append_u32(bytes, empty_payload_offset);

    for (const auto& filename : filenames) {
        bytes.insert(bytes.end(), filename.begin(), filename.end());
        bytes.push_back('\0');
    }
    for (const auto& payload : payloads)
        bytes.insert(bytes.end(), payload.begin(), payload.end());

    assert(bytes.size() == empty_payload_offset);
    std::ofstream out(path, std::ios::binary);
    assert(out);
    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    assert(out);
}

int main() {
    const fs::path root = fs::temp_directory_path() / "kagrenac_bsa_audio_test";
    std::error_code ec;
    fs::remove_all(root, ec);
    fs::create_directories(root, ec);
    const fs::path bsa = root / "Test.bsa";
    write_test_bsa(bsa);

    const sunder::BSAInfo info = sunder::BSAScanner::scan(bsa.string());
    assert(info.type == sunder::BSAType::TES3);
    assert(info.files.size() == 2);
    assert(info.file_index.count("sound\\fx\\test.wav") == 1);
    assert(info.file_index.count("music\\test.mp3") == 1);

    const auto sound = sunder::BSAScanner::extract(bsa.string(), "Sound\\Fx\\test.wav");
    const auto music = sunder::BSAScanner::extract(bsa.string(), "Music\\test.mp3");
    assert(sound == std::vector<uint8_t>({'W','A','V'}));
    assert(music == std::vector<uint8_t>({'M','P','3'}));

    auto archive = sunder::stream_bsa(bsa.string());
    assert(archive && archive->is_open());
    const auto streamed_files = archive->list_files();
    assert(streamed_files.size() == 2);
    auto streamed_sound = archive->open_entry("Sound\\Fx\\test.wav");
    assert(streamed_sound && streamed_sound->read_all() == std::vector<uint8_t>({'W','A','V'}));

    const fs::path tes4_bsa = root / "Oblivion - Test.bsa";
    write_test_tes4_bsa(tes4_bsa);
    const sunder::BSAInfo tes4 = sunder::BSAScanner::scan(tes4_bsa.string());
    assert(tes4.type == sunder::BSAType::TES4);
    assert(tes4.version == 103);
    assert(tes4.files.size() == 1);
    assert(tes4.file_index.count("sound/test.wav") == 1);
    const auto tes4_sound = sunder::BSAScanner::extract(tes4_bsa.string(), "Sound\\Test.wav");
    assert(tes4_sound == tes4_payload);

    const fs::path fo3_bsa = root / "Fallout3 - Test.bsa";
    write_test_fo3_bsa(fo3_bsa);
    const sunder::BSAInfo fo3 = sunder::BSAScanner::scan(fo3_bsa.string());
    assert(fo3.type == sunder::BSAType::TES4);
    assert(fo3.version == 104);
    assert(fo3.files.size() == 3);
    assert(sunder::BSAScanner::extract(fo3_bsa.string(), "Meshes\\compressed.nif") ==
           std::vector<uint8_t>({'N', 'I', 'F', '-', 'C', 'O', 'M', 'P'}));
    assert(sunder::BSAScanner::extract(fo3_bsa.string(), "Meshes\\stored.nif") ==
           std::vector<uint8_t>({'N', 'I', 'F', '-', 'R', 'A', 'W'}));
    assert(sunder::BSAScanner::extract(fo3_bsa.string(), "Meshes\\empty.txt").empty());

    fs::remove_all(root, ec);
    return 0;
}
