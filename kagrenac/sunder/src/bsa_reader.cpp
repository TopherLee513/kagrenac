/**
 * @file sunder/src/bsa_reader.cpp
 * @brief bsa reader.
 */

// sunder/src/bsa_reader.cpp
// Correct TES3 BSA (UESP / Ghostwheel), verified on Tribunal.bsa

#include "sunder/bsa_format.hpp"
#include "sunder/bsa_reader.hpp"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <mutex>
#include "inflate_buffer.hpp"

namespace sunder {

namespace {

constexpr uint32_t TES3_VERSION = 0x00000100u;
constexpr uint32_t TES3_HEADER_SIZE = 12u;
// A single Bethesda archive entry larger than this is not a practical mesh,
// texture, or stream payload for the current pipeline. Reject it before a
// corrupted directory size can drive a multi-gigabyte allocation.
constexpr uint32_t MAX_BSA_ENTRY_BYTES = 256u * 1024u * 1024u;

uint32_t read_u32(std::ifstream& f) {
    uint32_t v = 0;
    f.read(reinterpret_cast<char*>(&v), 4);
    return v;
}

uint32_t read_u32_le(const uint8_t* data) {
    return static_cast<uint32_t>(data[0])
        | (static_cast<uint32_t>(data[1]) << 8)
        | (static_cast<uint32_t>(data[2]) << 16)
        | (static_cast<uint32_t>(data[3]) << 24);
}

bool read_u32_le(std::ifstream& stream, uint32_t& value) {
    uint8_t bytes[4]{};
    stream.read(reinterpret_cast<char*>(bytes), sizeof(bytes));
    if (stream.gcount() != static_cast<std::streamsize>(sizeof(bytes))) return false;
    value = read_u32_le(bytes);
    return true;
}

bool read_u64_le(std::ifstream& stream, uint64_t& value) {
    uint8_t bytes[8]{};
    stream.read(reinterpret_cast<char*>(bytes), sizeof(bytes));
    if (stream.gcount() != static_cast<std::streamsize>(sizeof(bytes))) return false;
    value = 0;
    for (size_t i = 0; i < sizeof(bytes); ++i)
        value |= static_cast<uint64_t>(bytes[i]) << (8 * i);
    return true;
}

std::string normalize_archive_name(std::string name) {
    std::replace(name.begin(), name.end(), '\\', '/');
    while (!name.empty() && name.front() == '/') name.erase(name.begin());
    for (char& ch : name)
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return name;
}

bool strip_embedded_name(std::vector<uint8_t>& bytes, const std::string& expected_name) {
    if (bytes.empty()) return false;
    const std::string expected = normalize_archive_name(expected_name);
    // A v104 embedded path is a length-prefixed string with a trailing NUL.
    // Require the decoded path to match the directory table before skipping it.
    for (const size_t length_width : {size_t{2}, size_t{1}}) {
        if (bytes.size() < length_width) continue;
        const size_t name_length = length_width == 1
            ? bytes[0]
            : static_cast<size_t>(bytes[0]) | (static_cast<size_t>(bytes[1]) << 8);
        const size_t terminator_length = length_width == 2 ? 1 : 0;
        if (name_length == 0 || name_length + terminator_length > bytes.size() - length_width) continue;
        const std::string embedded(bytes.begin() + static_cast<std::ptrdiff_t>(length_width),
                                   bytes.begin() + static_cast<std::ptrdiff_t>(length_width + name_length));
        if (terminator_length != 0 && bytes[length_width + name_length] != 0) continue;
        if (normalize_archive_name(embedded) != expected) continue;
        bytes.erase(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(length_width + name_length + terminator_length));
        return true;
    }
    return false;
}

bool inflate_raw_stream_without_adler(const uint8_t* data, size_t size,
                                      std::vector<uint8_t>& output, uint32_t expected_size) {
    if (data == nullptr || size < 2 || size - 2 > std::numeric_limits<uInt>::max() ||
        expected_size > std::numeric_limits<uInt>::max()) return false;

    const uint8_t cmf = data[0];
    const uint8_t flg = data[1];
    const uint16_t zlib_header = static_cast<uint16_t>((static_cast<uint16_t>(cmf) << 8) | flg);
    if ((cmf & 0x0Fu) != Z_DEFLATED || (cmf >> 4) > 7 || zlib_header % 31u != 0 ||
        (flg & 0x20u) != 0) return false;

    z_stream stream{};
    if (inflateInit2(&stream, -MAX_WBITS) != Z_OK) return false;
    struct InflateEndGuard {
        z_stream* stream;
        ~InflateEndGuard() { inflateEnd(stream); }
    } guard{&stream};

    Bytef empty_output = 0;
    output.resize(expected_size);
    stream.next_in = const_cast<Bytef*>(reinterpret_cast<const Bytef*>(data + 2));
    stream.avail_in = static_cast<uInt>(size - 2);
    stream.next_out = output.empty() ? &empty_output : output.data();
    stream.avail_out = output.empty() ? 1u : static_cast<uInt>(output.size());
    const int result = inflate(&stream, Z_FINISH);
    if (result != Z_STREAM_END || stream.total_out != expected_size || stream.avail_in != 0) {
        output.clear();
        return false;
    }
    return true;
}

} // namespace

namespace tes3 {

std::string TES3BSAParser::normalize_path(const std::string& path) {
    std::string p = path;
    std::replace(p.begin(), p.end(), '/', '\\');
    for (char& c : p)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    while (!p.empty() && p[0] == '\\')
        p.erase(0, 1);
    return p;
}

uint64_t TES3BSAParser::hash_path(const std::string& path) {
    const std::string name = normalize_path(path);
    if (name.empty())
        return 0;
    const unsigned full_len = static_cast<unsigned>(name.size());
    const unsigned half_len = full_len >> 1;
    unsigned sum = 0, off = 0, i = 0;
    for (; i < half_len; ++i) {
        const unsigned temp =
            (static_cast<unsigned>(static_cast<unsigned char>(name[i])) << (off & 0x1Fu));
        sum ^= temp;
        off += 8;
    }
    const uint32_t hash1 = sum;
    sum = 0;
    off = 0;
    for (; i < full_len; ++i) {
        const unsigned temp =
            (static_cast<unsigned>(static_cast<unsigned char>(name[i])) << (off & 0x1Fu));
        sum ^= temp;
        const unsigned n = temp & 0x1Fu;
        if (n != 0)
            sum = (sum << (32u - n)) | (sum >> n);
        off += 8;
    }
    const uint32_t hash2 = sum;
    return (static_cast<uint64_t>(hash2) << 32) | static_cast<uint64_t>(hash1);
}

} // namespace tes3

BSAType BSATypeDetector::detect_type(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file.is_open())
        return BSAType::Unknown;
    char magic[4] = {};
    file.read(magic, 4);
    if (!file)
        return BSAType::Unknown;
    if (magic[0] == 'B' && magic[1] == 'S' && magic[2] == 'A' && magic[3] == '\0')
        return BSAType::TES4;
    const uint32_t version = read_u32_le(reinterpret_cast<const uint8_t*>(magic));
    if (version == TES3_VERSION)
        return BSAType::TES3;
    return BSAType::Unknown;
}

BSAType BSATypeDetector::detect_type(const std::vector<uint8_t>& data) {
    if (data.size() < 4)
        return BSAType::Unknown;
    if (data[0] == 'B' && data[1] == 'S' && data[2] == 'A' && data[3] == '\0')
        return BSAType::TES4;
    const uint32_t version = read_u32_le(data.data());
    if (version == TES3_VERSION)
        return BSAType::TES3;
    return BSAType::Unknown;
}

namespace tes3 {

bool TES3BSAParser::parse_file(const std::string& path, BSAInfo& info) {
    info = BSAInfo{};
    info.path = path;
    info.type = BSAType::TES3;

    std::ifstream f(path, std::ios::binary);
    if (!f.is_open()) {
        info.error = "Cannot open: " + path;
        return false;
    }
    f.seekg(0, std::ios::end);
    const auto file_size = static_cast<uint64_t>(f.tellg());
    f.seekg(0);

    const uint32_t version = read_u32(f);
    const uint32_t hash_offset = read_u32(f);
    const uint32_t file_count = read_u32(f);
    if (!f) {
        info.error = "Truncated TES3 header";
        return false;
    }
    if (version != TES3_VERSION) {
        info.error = "Not TES3 BSA (expected version 0x100)";
        info.type = BSAType::Unknown;
        return false;
    }
    if (file_count == 0 || file_count > 2000000u) {
        info.error = "Invalid TES3 file count";
        return false;
    }

    info.version = version;
    info.num_files = file_count;

    const uint32_t name_offs_pos = TES3_HEADER_SIZE + 8u * file_count;
    const uint32_t names_pos = name_offs_pos + 4u * file_count;
    const uint32_t hashes_pos = TES3_HEADER_SIZE + hash_offset;
    if (hashes_pos <= names_pos || hashes_pos + 8ull * file_count > file_size) {
        info.error = "Invalid TES3 hashOffset / layout";
        return false;
    }
    const uint32_t data_start = hashes_pos + 8u * file_count;

    std::vector<uint32_t> sizes(file_count), rel_offs(file_count), name_offs(file_count);
    f.seekg(TES3_HEADER_SIZE);
    for (uint32_t i = 0; i < file_count; ++i) {
        sizes[i] = read_u32(f);
        rel_offs[i] = read_u32(f);
    }
    f.seekg(name_offs_pos);
    for (uint32_t i = 0; i < file_count; ++i)
        name_offs[i] = read_u32(f);

    const uint32_t names_len = hashes_pos - names_pos;
    std::vector<char> names_blob(names_len);
    f.seekg(names_pos);
    f.read(names_blob.data(), static_cast<std::streamsize>(names_len));
    if (!f) {
        info.error = "Truncated TES3 name table";
        return false;
    }

    f.seekg(hashes_pos);
    std::vector<uint64_t> hashes(file_count);
    for (uint32_t i = 0; i < file_count; ++i) {
        const uint32_t h1 = read_u32(f);
        const uint32_t h2 = read_u32(f);
        hashes[i] = (static_cast<uint64_t>(h2) << 32) | h1;
    }

    info.files.resize(file_count);
    for (uint32_t i = 0; i < file_count; ++i) {
        BSAFileEntry& e = info.files[i];
        e.size = sizes[i];
        e.compressed_size = sizes[i];
        e.compressed = false;
        e.offset = data_start + rel_offs[i];
        e.hash = hashes[i];
        if (e.offset + static_cast<uint64_t>(e.size) > file_size) {
            info.error = "TES3 entry past EOF at index " + std::to_string(i);
            return false;
        }
        const uint32_t no = name_offs[i];
        if (no >= names_len) {
            info.error = "Bad name offset at index " + std::to_string(i);
            return false;
        }
        const char* start = names_blob.data() + no;
        const char* end = static_cast<const char*>(std::memchr(start, '\0', names_len - no));
        if (!end) {
            info.error = "Unterminated name at index " + std::to_string(i);
            return false;
        }
        e.name.assign(start, end);
        const std::string key = normalize_path(e.name);
        info.file_index[key] = i;
        info.hash_index[e.hash] = i;
    }
    return true;
}

bool TES3BSAParser::extract_file(const BSAInfo& info, const std::string& archive_path,
                                 const std::string& filename, std::vector<uint8_t>& output) {
    output.clear();
    if (info.type != BSAType::TES3 || info.files.empty())
        return false;
    const std::string key = normalize_path(filename);
    uint32_t idx = 0;
    auto it = info.file_index.find(key);
    if (it != info.file_index.end()) {
        idx = it->second;
    } else {
        auto hit = info.hash_index.find(hash_path(key));
        if (hit == info.hash_index.end())
            return false;
        idx = hit->second;
    }
    if (idx >= info.files.size()) return false;
    const BSAFileEntry& e = info.files[idx];
    if (e.size > MAX_BSA_ENTRY_BYTES) return false;
    std::ifstream f(archive_path, std::ios::binary);
    if (!f.is_open())
        return false;
    f.seekg(0, std::ios::end);
    const auto archive_end = f.tellg();
    if (archive_end < 0 || e.offset > static_cast<uint64_t>(archive_end) ||
        e.size > static_cast<uint64_t>(archive_end) - e.offset)
        return false;
    f.seekg(e.offset);
    output.resize(e.size);
    if (e.size > 0) {
        f.read(reinterpret_cast<char*>(output.data()), static_cast<std::streamsize>(e.size));
        if (!f) {
            output.clear();
            return false;
        }
    }
    return true;
}

} // namespace tes3

bool TES4BSAParser::parse_file(const std::string& path, BSAInfo& info) {
    info = BSAInfo{};
    info.path = path;
    info.type = BSAType::TES4;

    std::ifstream f(path, std::ios::binary);
    if (!f) { info.error = "Cannot open: " + path; return false; }
    f.seekg(0, std::ios::end);
    const uint64_t file_size = static_cast<uint64_t>(f.tellg());
    f.seekg(0);

    char magic[4] = {};
    uint32_t version=0, offset=0, flags=0, folders=0, files=0, folder_names_len=0, file_names_len=0, file_flags=0;
    f.read(magic,4);
    if (!read_u32_le(f, version) || !read_u32_le(f, offset) ||
        !read_u32_le(f, flags) || !read_u32_le(f, folders) ||
        !read_u32_le(f, files) || !read_u32_le(f, folder_names_len) ||
        !read_u32_le(f, file_names_len) || !read_u32_le(f, file_flags)) {
        info.error = "Truncated TES4 BSA header"; return false;
    }
    if (std::memcmp(magic,"BSA\0",4)!=0 || !is_supported_tes4_bsa_version(version)) {
        info.error = "Unsupported TES4 BSA version (expected 103 or 104)"; return false;
    }
    if (folders==0 || folders>1000000u || files>5000000u) { info.error="Invalid TES4 BSA counts"; return false; }
    constexpr uint64_t header_size = 36;
    const uint64_t folder_table_size = static_cast<uint64_t>(folders) * 16u;
    if (offset < header_size || static_cast<uint64_t>(offset) + folder_table_size > file_size) {
        info.error="Invalid TES4 BSA folder record table offset"; return false;
    }

    struct FolderRec { uint64_t hash = 0; uint32_t count = 0; uint32_t offset = 0; };
    struct FileRec { uint64_t hash = 0; uint32_t size = 0; uint32_t offset = 0; };
    std::vector<FolderRec> folder_records(folders);
    f.seekg(static_cast<std::streamoff>(offset), std::ios::beg);
    for (auto& folder : folder_records) {
        if (!read_u64_le(f, folder.hash) || !read_u32_le(f, folder.count) ||
            !read_u32_le(f, folder.offset)) {
            info.error="Truncated folder records"; return false;
        }
    }

    // In TES4 BSA v103/v104 each folder block contains its name followed by
    // that folder's file records. The block offset in the folder table points
    // past the shared file-name table, so subtract its declared length.
    std::vector<std::string> folder_names;
    std::vector<std::vector<FileRec>> folder_files(folders);
    folder_names.reserve(folders);
    uint64_t name_table_start = offset + folder_table_size;
    uint64_t parsed_file_count = 0;
    for (uint32_t folder_index = 0; folder_index < folders; ++folder_index) {
        const auto& folder_record = folder_records[folder_index];
        if (folder_record.offset < file_names_len) {
            info.error="Invalid TES4 BSA folder block offset"; return false;
        }
        const uint64_t block_start = static_cast<uint64_t>(folder_record.offset) - file_names_len;
        if (block_start < offset + folder_table_size || block_start >= file_size) {
            info.error="TES4 BSA folder block outside archive"; return false;
        }
        if (folder_record.count > files || parsed_file_count + folder_record.count > files) {
            info.error="TES4 BSA folder file count exceeds archive file count"; return false;
        }
        f.seekg(static_cast<std::streamoff>(block_start), std::ios::beg);
        uint8_t name_length = 0;
        if (!f.read(reinterpret_cast<char*>(&name_length), 1) || name_length == 0) {
            info.error="Invalid or truncated TES4 BSA folder name length"; return false;
        }
        std::string folder_name(name_length, '\0');
        if (!f.read(folder_name.data(), name_length) || folder_name.back() != '\0') {
            info.error="Invalid or truncated TES4 BSA folder name"; return false;
        }
        folder_name.pop_back();
        folder_names.push_back(std::move(folder_name));

        auto& records = folder_files[folder_index];
        records.resize(folder_record.count);
        for (auto& record : records) {
            if (!read_u64_le(f, record.hash) || !read_u32_le(f, record.size) ||
                !read_u32_le(f, record.offset)) {
                info.error="Truncated TES4 BSA folder file records"; return false;
            }
        }
        const auto block_end = static_cast<uint64_t>(f.tellg());
        if (block_end > file_size) {
            info.error="TES4 BSA folder block exceeds archive"; return false;
        }
        name_table_start = std::max(name_table_start, block_end);
        parsed_file_count += folder_record.count;
    }
    if (parsed_file_count != files || name_table_start + file_names_len > file_size) {
        info.error="TES4 BSA folder/file table counts or name table bounds are invalid"; return false;
    }

    f.seekg(static_cast<std::streamoff>(name_table_start), std::ios::beg);
    std::vector<std::string> file_names;
    file_names.reserve(files);
    std::string all_names(file_names_len,'\0');
    if(file_names_len && !f.read(all_names.data(), file_names_len)){info.error="Truncated file name table";return false;}
    size_t np=0;
    while(np<all_names.size() && file_names.size()<files){
        size_t q=all_names.find('\0',np);
        if(q==std::string::npos){info.error="Unterminated TES4 BSA file name";return false;}
        file_names.push_back(all_names.substr(np,q-np)); np=q+1;
    }
    if(file_names.size()!=files){info.error="TES4 BSA file-name count mismatch";return false;}

    info.version=version; info.flags=flags; info.num_files=files; info.files.resize(files);
    uint32_t file_index=0;
    for(uint32_t fi=0;fi<folders;++fi){
        for(uint32_t j=0;j<folder_files[fi].size();++j){
            if(file_index>=files){info.error="Folder file count exceeds archive file count";return false;}
            auto& e=info.files[file_index]; const auto& rr0=folder_files[fi][j];
            std::string folder=folder_names[fi];
            std::replace(folder.begin(),folder.end(),'\\','/');
            std::string name=folder.empty()?file_names[file_index]:folder+"/"+file_names[file_index];
            std::replace(name.begin(),name.end(),'\\','/');
            for(char& c:name)c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            e.name=name; e.hash=rr0.hash; e.offset=rr0.offset;
            const bool compression_toggle=(rr0.size&0x40000000u)!=0;
            e.size=rr0.size&0x3fffffffu;
            e.compressed=((flags&0x4u)!=0) != compression_toggle;
            e.compressed_size=e.size;
            info.file_index[name]=file_index; info.hash_index[e.hash]=file_index;
            ++file_index;
        }
    }
    // File records give the stored block size. Empty files may share the
    // offset of a following payload, and multiple names may alias one payload,
    // so validate ranges by distinct start offset rather than treating every
    // record as the next payload boundary.
    std::vector<uint32_t> order(files); for(uint32_t i=0;i<files;++i)order[i]=i;
    std::sort(order.begin(),order.end(),[&](uint32_t a,uint32_t b){
        if(info.files[a].offset!=info.files[b].offset) return info.files[a].offset<info.files[b].offset;
        return info.files[a].size>info.files[b].size;
    });
    for(size_t i=0;i<order.size();){
        const uint32_t start=info.files[order[i]].offset;
        if(start>file_size){info.error="TES4 BSA file payload outside archive or overlapping another payload";return false;}
        uint64_t group_end=start;
        size_t group_end_index=i;
        while(group_end_index<order.size() && info.files[order[group_end_index]].offset==start){
            const auto& entry=info.files[order[group_end_index]];
            group_end=std::max(group_end,static_cast<uint64_t>(entry.offset)+entry.size);
            ++group_end_index;
        }
        const uint64_t next=group_end_index<order.size()?info.files[order[group_end_index]].offset:file_size;
        if(next>file_size || next<start || group_end>next){info.error="TES4 BSA file payload outside archive or overlapping another payload";return false;}
        i=group_end_index;
    }
    return true;
}

bool TES4BSAParser::extract_file(const BSAInfo& info, const std::string& archive_path,
                                 const std::string& filename, std::vector<uint8_t>& output) {
    output.clear();
    auto normalize=[](std::string s){
        std::replace(s.begin(),s.end(),'\\','/');
        for(char& c:s)c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        while(!s.empty()&&s.front()=='/')s.erase(s.begin());
        return s;
    };
    const std::string key=normalize(filename);
    auto it=info.file_index.find(key);
    uint32_t idx=0;
    if(it!=info.file_index.end()) idx=it->second;
    else { auto hi=info.hash_index.find(tes3::TES3BSAParser::hash_path(key)); if(hi==info.hash_index.end()) return false; idx=hi->second; }
    if(idx>=info.files.size()) return false;
    const auto& e=info.files[idx];
    if (e.size > MAX_BSA_ENTRY_BYTES) return false;
    std::ifstream f(archive_path,std::ios::binary); if(!f)return false;
    f.seekg(0, std::ios::end);
    const auto archive_end = f.tellg();
    if (archive_end < 0 || e.offset > static_cast<uint64_t>(archive_end) ||
        e.size > static_cast<uint64_t>(archive_end) - e.offset)
        return false;
    f.seekg(e.offset); if(!f)return false;
    std::vector<uint8_t> payload(e.size);
    if(!payload.empty()&&!f.read(reinterpret_cast<char*>(payload.data()),payload.size()))return false;
    if (info.version >= 104 && (info.flags & 0x100u) != 0
        && !strip_embedded_name(payload, e.name)) return false;
    if(!e.compressed){
        output = std::move(payload);
        return true;
    }
    if (payload.size() < 4) return false;
    const uint32_t output_size = read_u32_le(payload.data());
    if (output_size > MAX_BSA_ENTRY_BYTES) return false;
    const uint8_t* compressed_data = payload.data() + 4;
    const size_t compressed_size = payload.size() - 4;
    output.resize(output_size);
    uLongf dest=output_size;
    const int z=kagrenac::inflate_buffer(output.data(),&dest,compressed_data,compressed_size);
    if(z!=Z_OK || dest!=output_size){
        output.clear();
        // A retail Fallout 3 BSA entry has a valid zlib header and complete
        // raw DEFLATE payload but omits the Adler-32 trailer. Accept only that
        // exact case: raw inflate must reach stream end, consume every byte,
        // and produce the declared size. A corrupt checksum leaves trailing
        // bytes and remains an extraction error.
        return inflate_raw_stream_without_adler(compressed_data, compressed_size,
                                                output, output_size);
    }
    return true;
}

std::string BSAScanner::strip_quotes(const std::string& s) {
    if (s.size() >= 2 &&
        ((s.front() == '"' && s.back() == '"') || (s.front() == '\'' && s.back() == '\'')))
        return s.substr(1, s.size() - 2);
    return s;
}

std::unique_ptr<BSAParser> BSAScanner::create_parser(BSAType type) {
    switch (type) {
        case BSAType::TES3: return std::make_unique<tes3::TES3BSAParser>();
        case BSAType::TES4:
        case BSAType::FO3:
        case BSAType::FONV: return std::make_unique<TES4BSAParser>();
        default: return nullptr;
    }
}

namespace {

struct ArchiveCacheKey {
    std::string path;
    std::uintmax_t size = 0;
    std::filesystem::file_time_type mtime{};

    bool operator==(const ArchiveCacheKey& other) const {
        return path == other.path && size == other.size && mtime == other.mtime;
    }
};

struct ArchiveCacheKeyHash {
    std::size_t operator()(const ArchiveCacheKey& key) const noexcept {
        std::size_t hash = std::hash<std::string>{}(key.path);
        hash ^= std::hash<std::uintmax_t>{}(key.size) + 0x9e3779b97f4a7c15ull + (hash << 6) + (hash >> 2);
        const auto ticks = static_cast<std::int64_t>(key.mtime.time_since_epoch().count());
        hash ^= std::hash<std::int64_t>{}(ticks) + 0x9e3779b97f4a7c15ull + (hash << 6) + (hash >> 2);
        return hash;
    }
};

struct ArchiveCache {
    std::mutex mutex;
    std::unordered_map<ArchiveCacheKey, std::shared_ptr<const BSAInfo>, ArchiveCacheKeyHash> entries;
};

ArchiveCache& archive_cache() {
    static ArchiveCache cache;
    return cache;
}

} // namespace

std::shared_ptr<const BSAInfo> BSAScanner::cached_archive(const std::string& path) {
    const std::string clean = strip_quotes(path);
    std::error_code status;
    const auto size = std::filesystem::file_size(clean, status);
    const auto mtime = status ? std::filesystem::file_time_type{} : std::filesystem::last_write_time(clean, status);
    const bool stat_ok = !status;
    const ArchiveCacheKey key{clean, stat_ok ? size : 0, stat_ok ? mtime : std::filesystem::file_time_type{}};

    auto& cache = archive_cache();
    if (stat_ok) {
        std::lock_guard<std::mutex> lock(cache.mutex);
        const auto existing = cache.entries.find(key);
        if (existing != cache.entries.end()) return existing->second;
    }

    auto parsed = std::make_shared<BSAInfo>();
    parsed->path = clean;
    auto parser = create_parser(BSATypeDetector::detect_type(clean));
    if (!parser) {
        parsed->error = "Unknown BSA type: " + clean;
        return parsed;
    }
    const bool parsed_ok = parser->parse_file(clean, *parsed);
    if (!parsed_ok && parsed->error.empty())
        parsed->error = "Failed to parse BSA: " + clean;
    if (!stat_ok || !parsed_ok || parsed->num_files == 0) return parsed;

    std::lock_guard<std::mutex> lock(cache.mutex);
    const auto [entry, inserted] = cache.entries.emplace(key, parsed);
    (void)inserted;
    return entry->second;
}

BSAInfo BSAScanner::scan(const std::string& path) {
    if (const auto info = cached_archive(path)) return *info;
    return {};
}

std::vector<uint8_t> BSAScanner::extract(const BSAInfo& info, const std::string& file_path) {
    if (info.num_files == 0 || info.path.empty()) return {};
    auto parser = create_parser(info.type);
    if (!parser) return {};
    std::vector<uint8_t> out;
    parser->extract_file(info, info.path, file_path, out);
    return out;
}

std::vector<uint8_t> BSAScanner::extract(const std::string& bsa_path, const std::string& file_path) {
    const auto info = cached_archive(bsa_path);
    if (!info) return {};
    return extract(*info, file_path);
}

bool BSAScanner::has_file(const std::string& bsa_path, const std::string& file_path) {
    const auto info = cached_archive(bsa_path);
    if (!info || info->num_files == 0) return false;
    const std::string key = tes3::TES3BSAParser::normalize_path(file_path);
    if (info->file_index.count(key)) return true;
    return info->hash_index.count(tes3::TES3BSAParser::hash_path(key)) != 0;
}

std::vector<std::string> BSAScanner::list_files(const std::string& path) {
    const auto info = cached_archive(path);
    std::vector<std::string> files;
    if (!info) return files;
    files.reserve(info->files.size());
    for (const auto& entry : info->files)
        if (!entry.name.empty()) files.push_back(entry.name);
    return files;
}

} // namespace sunder
