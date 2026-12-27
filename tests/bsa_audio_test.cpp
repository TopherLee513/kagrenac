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

static void write_test_tes4_bsa_with_empty_offset_alias(const fs::path& path) {
    const std::string folder = "Sound";
    const std::string payload_name = "Test.wav";
    const std::string empty_name = "Empty.wav";
    const std::vector<uint8_t> payload = {'A','U','D','I','O'};
    const uint32_t filename_table_size = static_cast<uint32_t>(payload_name.size() + 1 + empty_name.size() + 1);
    const uint32_t payload_offset = 36u + 16u + 1u + static_cast<uint32_t>(folder.size() + 1) +
                                   2u * 16u + filename_table_size;
    std::vector<uint8_t> bytes;
    bytes.insert(bytes.end(), {'B','S','A','\0'});
    append_u32(bytes, 103);
    append_u32(bytes, 36);
    append_u32(bytes, 0);
    append_u32(bytes, 1);
    append_u32(bytes, 2);
    append_u32(bytes, static_cast<uint32_t>(folder.size() + 1));
    append_u32(bytes, filename_table_size);
    append_u32(bytes, 0);
    append_u64(bytes, 0);
    append_u32(bytes, 2);
    append_u32(bytes, 52u + filename_table_size);
    bytes.push_back(static_cast<uint8_t>(folder.size() + 1));
    bytes.insert(bytes.end(), folder.begin(), folder.end());
    bytes.push_back('\0');
    append_u64(bytes, 0);
    append_u32(bytes, static_cast<uint32_t>(payload.size()));
    append_u32(bytes, payload_offset);
    append_u64(bytes, 0);
    append_u32(bytes, 0); // The empty file intentionally aliases the next payload offset.
    append_u32(bytes, payload_offset);
    bytes.insert(bytes.end(), payload_name.begin(), payload_name.end());
    bytes.push_back('\0');
    bytes.insert(bytes.end(), empty_name.begin(), empty_name.end());
    bytes.push_back('\0');
    bytes.insert(bytes.end(), payload.begin(), payload.end());
    assert(bytes.size() == payload_offset + payload.size());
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

static std::vector<uint8_t> zlib_payload_without_adler(const std::vector<uint8_t>& input) {
    auto payload = zlib_payload(input);
    assert(payload.size() >= 8);
    payload.resize(payload.size() - 4);
    return payload;
}

static std::vector<uint8_t> zlib_payload_with_bad_adler(const std::vector<uint8_t>& input) {
    auto payload = zlib_payload(input);
    assert(payload.size() >= 8);
    payload.back() ^= 0x01u;
    return payload;
}

static std::vector<uint8_t> embedded_name_payload(const std::string& name,
                                                   const std::vector<uint8_t>& payload) {
    assert(name.size() <= 255);
    std::vector<uint8_t> bytes{static_cast<uint8_t>(name.size())};
    bytes.insert(bytes.end(), name.begin(), name.end());
    bytes.insert(bytes.end(), payload.begin(), payload.end());
    return bytes;
}

static void write_test_fo3_bsa(const fs::path& path) {
    const std::string folder = "Meshes";
    const std::vector<std::string> filenames = {
        "compressed.nif", "stored.nif", "empty.txt", "embedded.nif", "mismatch.nif",
        "checksumless.nif", "bad-checksum.nif"};
    const std::vector<std::vector<uint8_t>> payloads = {
        embedded_name_payload("Meshes\\compressed.nif", zlib_payload({'N', 'I', 'F', '-', 'C', 'O', 'M', 'P'})),
        embedded_name_payload("Meshes\\stored.nif", {'N', 'I', 'F', '-', 'R', 'A', 'W'}),
        embedded_name_payload("Meshes\\empty.txt", {}),
        embedded_name_payload("Meshes\\embedded.nif", zlib_payload({'N', 'I', 'F', '-', 'E', 'M', 'B'})),
        embedded_name_payload("Meshes\\different.nif", {'B', 'A', 'D'}),
        embedded_name_payload("Meshes\\checksumless.nif",
                              zlib_payload_without_adler({'C', 'H', 'K'})),
        embedded_name_payload("Meshes\\bad-checksum.nif",
                              zlib_payload_with_bad_adler({'B', 'A', 'D', '!'})),
    };
    uint32_t file_name_length = 0;
    for (const auto& filename : filenames)
        file_name_length += static_cast<uint32_t>(filename.size() + 1);
    const uint32_t folder_name_length = static_cast<uint32_t>(folder.size() + 1);
    const uint32_t first_payload_offset = 36u + 16u + 1u + folder_name_length +
                                          static_cast<uint32_t>(filenames.size()) * 16u + file_name_length;
    std::vector<uint32_t> payload_offsets(payloads.size());
    payload_offsets[0] = first_payload_offset;
    for (size_t i = 1; i < payloads.size(); ++i)
        payload_offsets[i] = payload_offsets[i - 1] + static_cast<uint32_t>(payloads[i - 1].size());

    std::vector<uint8_t> bytes;
    bytes.insert(bytes.end(), {'B', 'S', 'A', '\0'});
    append_u32(bytes, 104); // Fallout 3 BSA version.
    append_u32(bytes, 36);
    append_u32(bytes, 0x104); // Default zlib compression plus embedded per-file names.
    append_u32(bytes, 1); // Folder count.
    append_u32(bytes, static_cast<uint32_t>(filenames.size())); // File count.
    append_u32(bytes, folder_name_length);
    append_u32(bytes, file_name_length);
    append_u32(bytes, 0);

    append_u64(bytes, 0); // Folder hash is not used by path lookup.
    append_u32(bytes, static_cast<uint32_t>(filenames.size()));
    append_u32(bytes, 52u + file_name_length); // TES4 folder-block offset includes the filename table length.

    bytes.push_back(static_cast<uint8_t>(folder_name_length));
    bytes.insert(bytes.end(), folder.begin(), folder.end());
    bytes.push_back('\0');
    for (size_t i = 0; i < payloads.size(); ++i) {
        append_u64(bytes, 0);
        const bool uncompressed = i == 1 || i == 2 || i == 4;
        append_u32(bytes, static_cast<uint32_t>(payloads[i].size()) |
                          (uncompressed ? 0x40000000u : 0u));
        append_u32(bytes, payload_offsets[i]);
    }

    for (const auto& filename : filenames) {
        bytes.insert(bytes.end(), filename.begin(), filename.end());
        bytes.push_back('\0');
    }
    for (const auto& payload : payloads)
        bytes.insert(bytes.end(), payload.begin(), payload.end());

    assert(bytes.size() == payload_offsets.back() + payloads.back().size());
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

    const fs::path tes4_empty_alias_bsa = root / "Oblivion - Empty Alias.bsa";
    write_test_tes4_bsa_with_empty_offset_alias(tes4_empty_alias_bsa);
    const sunder::BSAInfo tes4_empty_alias = sunder::BSAScanner::scan(tes4_empty_alias_bsa.string());
    assert(tes4_empty_alias.files.size() == 2);
    assert(sunder::BSAScanner::extract(tes4_empty_alias_bsa.string(), "Sound\\Test.wav") ==
           std::vector<uint8_t>({'A','U','D','I','O'}));
    assert(sunder::BSAScanner::extract(tes4_empty_alias_bsa.string(), "Sound\\Empty.wav").empty());

    const fs::path fo3_bsa = root / "Fallout3 - Test.bsa";
    write_test_fo3_bsa(fo3_bsa);
    const sunder::BSAInfo fo3 = sunder::BSAScanner::scan(fo3_bsa.string());
    assert(fo3.type == sunder::BSAType::TES4);
    assert(fo3.version == 104);
    assert(fo3.files.size() == 7);
    assert(sunder::BSAScanner::extract(fo3_bsa.string(), "Meshes\\compressed.nif") ==
           std::vector<uint8_t>({'N', 'I', 'F', '-', 'C', 'O', 'M', 'P'}));
    assert(sunder::BSAScanner::extract(fo3_bsa.string(), "Meshes\\stored.nif") ==
           std::vector<uint8_t>({'N', 'I', 'F', '-', 'R', 'A', 'W'}));
    assert(sunder::BSAScanner::extract(fo3_bsa.string(), "Meshes\\empty.txt").empty());
    assert(sunder::BSAScanner::extract(fo3_bsa.string(), "Meshes\\embedded.nif") ==
           std::vector<uint8_t>({'N', 'I', 'F', '-', 'E', 'M', 'B'}));
    assert(sunder::BSAScanner::extract(fo3_bsa.string(), "Meshes\\mismatch.nif").empty());
    assert(sunder::BSAScanner::extract(fo3_bsa.string(), "Meshes\\checksumless.nif") ==
           std::vector<uint8_t>({'C', 'H', 'K'}));
    assert(sunder::BSAScanner::extract(fo3_bsa.string(), "Meshes\\bad-checksum.nif").empty());

    // Malformed directory sizes must be rejected before allocating the
    // archive entry buffer or the declared decompressed output buffer.
    sunder::TES4BSAParser tes4_parser;
    sunder::BSAInfo oversized_entry;
    oversized_entry.type = sunder::BSAType::TES4;
    oversized_entry.file_index["meshes/oversized.nif"] = 0;
    oversized_entry.files.push_back({"meshes/oversized.nif", 0, 0, 0xffffffffu,
                                     0xffffffffu, false});
    std::vector<uint8_t> rejected_payload;
    assert(!tes4_parser.extract_file(oversized_entry, tes4_bsa.string(),
                                     "meshes/oversized.nif", rejected_payload));
    assert(rejected_payload.empty());

    const fs::path oversized_output_bsa = root / "oversized-output.bin";
    const std::vector<uint8_t> oversized_output_bytes = {0x01, 0x00, 0x00, 0x10, 0x00};
    {
        std::ofstream out(oversized_output_bsa, std::ios::binary);
        out.write(reinterpret_cast<const char*>(oversized_output_bytes.data()),
                  static_cast<std::streamsize>(oversized_output_bytes.size()));
    }
    sunder::BSAInfo oversized_output;
    oversized_output.type = sunder::BSAType::TES4;
    oversized_output.file_index["meshes/oversized.nif"] = 0;
    oversized_output.files.push_back({"meshes/oversized.nif", 0, 0,
                                      static_cast<uint32_t>(oversized_output_bytes.size()),
                                      static_cast<uint32_t>(oversized_output_bytes.size()), true});
    assert(!tes4_parser.extract_file(oversized_output, oversized_output_bsa.string(),
                                     "meshes/oversized.nif", rejected_payload));
    assert(rejected_payload.empty());

    fs::remove_all(root, ec);
    return 0;
}
