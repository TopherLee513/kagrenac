/**
 * @file keening/src/tes3/world_serializer.cpp
 * @brief world serializer.
 */

// keening/src/tes3/world_serializer.cpp
// TES3 semantic/world serialization. The binary format stores original raw
// record payloads instead of compressed JSON so every source record survives export.
#include "keening/tes3/world_serializer.hpp"
#include "keening/tes3/record_parser.hpp"
#include "keening/tes3/record_registry.hpp"
#include <fstream>
#include <iostream>
#include <iomanip>
#include <sstream>
#include <filesystem>
#include <algorithm>
#include <cstring>
#include <limits>
#include <type_traits>

namespace fs = std::filesystem;
namespace keening::tes3 {

namespace {
void ensure_parent(const std::string& path) { auto p=fs::path(path).parent_path(); if(!p.empty()) fs::create_directories(p); }
constexpr char kMagic[] = "KAGR";
constexpr char kLandMagic[] = "KLAND";
constexpr char kRefsMagic[] = "KREF";
constexpr char kPgrdMagic[] = "KPGR";
constexpr uint32_t kContainerVersion = 3;
constexpr uint32_t kSpatialVersion = 1;

template <typename To, typename From>
To bit_copy(const From& value) {
    static_assert(sizeof(To) == sizeof(From), "bit_copy requires equal-sized types");
    static_assert(std::is_trivially_copyable_v<To> && std::is_trivially_copyable_v<From>,
                  "bit_copy requires trivially copyable types");
    To result{};
    std::memcpy(&result, &value, sizeof(result));
    return result;
}

void write_u64(std::ofstream& f, uint64_t v) {
    for (unsigned i = 0; i < 8; ++i) f.put(static_cast<char>(v >> (i * 8)));
}
void write_u32(std::ofstream& f, uint32_t v) {
    for (unsigned i = 0; i < 4; ++i) f.put(static_cast<char>(v >> (i * 8)));
}
void write_i32(std::ofstream& f, int32_t v) { write_u32(f, bit_copy<uint32_t>(v)); }
void write_u16(std::ofstream& f, uint16_t v) {
    f.put(static_cast<char>(v));
    f.put(static_cast<char>(v >> 8));
}
void write_u8(std::ofstream& f, uint8_t v) { f.write(reinterpret_cast<const char*>(&v), sizeof(v)); }
void write_f32(std::ofstream& f, float v) {
    static_assert(sizeof(float) == sizeof(uint32_t) && std::numeric_limits<float>::is_iec559,
                  "Kagrenac binaries require IEEE-754 binary32 floats");
    write_u32(f, bit_copy<uint32_t>(v));
}

bool read_u64(std::ifstream& f, uint64_t& v) {
    v = 0;
    for (unsigned i = 0; i < 8; ++i) {
        const int byte = f.get();
        if (byte == std::char_traits<char>::eof()) return false;
        v |= static_cast<uint64_t>(static_cast<uint8_t>(byte)) << (i * 8);
    }
    return true;
}
bool read_u32(std::ifstream& f, uint32_t& v) {
    v = 0;
    for (unsigned i = 0; i < 4; ++i) {
        const int byte = f.get();
        if (byte == std::char_traits<char>::eof()) return false;
        v |= static_cast<uint32_t>(static_cast<uint8_t>(byte)) << (i * 8);
    }
    return true;
}
bool read_i32(std::ifstream& f, int32_t& v) {
    uint32_t raw = 0;
    if (!read_u32(f, raw)) return false;
    v = bit_copy<int32_t>(raw);
    return true;
}
bool read_u16(std::ifstream& f, uint16_t& v) {
    const int lo = f.get(), hi = f.get();
    if (lo == std::char_traits<char>::eof() || hi == std::char_traits<char>::eof()) return false;
    v = static_cast<uint16_t>(static_cast<uint8_t>(lo))
      | static_cast<uint16_t>(static_cast<uint16_t>(static_cast<uint8_t>(hi)) << 8);
    return true;
}
bool read_u8(std::ifstream& f, uint8_t& v) { return static_cast<bool>(f.read(reinterpret_cast<char*>(&v), sizeof(v))); }
bool read_f32(std::ifstream& f, float& v) {
    uint32_t raw = 0;
    if (!read_u32(f, raw)) return false;
    v = bit_copy<float>(raw);
    return true;
}

void write_string_raw(std::ofstream& f, const std::string& s) {
    write_u32(f, static_cast<uint32_t>(s.size()));
    if (!s.empty()) f.write(s.data(), static_cast<std::streamsize>(s.size()));
}
bool read_string_raw(std::ifstream& f, std::string& s) {
    uint32_t n = 0;
    if (!read_u32(f, n)) return false;
    if (n > (1u << 28)) return false;
    s.resize(n);
    return n == 0 || static_cast<bool>(f.read(s.data(), n));
}
void write_bytes(std::ofstream& f, const std::vector<uint8_t>& b) {
    write_u32(f, static_cast<uint32_t>(b.size()));
    if (!b.empty()) f.write(reinterpret_cast<const char*>(b.data()), static_cast<std::streamsize>(b.size()));
}
bool read_bytes(std::ifstream& f, std::vector<uint8_t>& b) {
    uint32_t n = 0;
    if (!read_u32(f, n) || n > (1u << 30)) return false;
    b.resize(n);
    return n == 0 || static_cast<bool>(f.read(reinterpret_cast<char*>(b.data()), n));
}

void write_plugin_header(std::ofstream& f, const ESMRecord& record) {
    uint64_t payload = 0;
    for (const auto& subrecord : record.subrecords) payload += 8ull + subrecord.data.size();
    f.write(record.type.data(), 4);
    write_u32(f, static_cast<uint32_t>(payload));
    write_u32(f, record.auxiliary);
    write_u32(f, record.flags);
    for (const auto& subrecord : record.subrecords) {
        f.write(subrecord.type.data(), 4);
        write_u32(f, static_cast<uint32_t>(subrecord.data.size()));
        if (!subrecord.data.empty())
            f.write(reinterpret_cast<const char*>(subrecord.data.data()),
                    static_cast<std::streamsize>(subrecord.data.size()));
    }
}

bool read_plugin_header(std::ifstream& f, ESMRecord& record) {
    char type[4];
    uint32_t payload = 0;
    if (!f.read(type, 4) || !read_u32(f, payload) || !read_u32(f, record.auxiliary)
        || !read_u32(f, record.flags) || payload > (1u << 30)) return false;
    record.type.assign(type, 4);
    uint32_t remaining = payload;
    while (remaining >= 8) {
        char sub_type[4];
        uint32_t size = 0;
        if (!f.read(sub_type, 4) || !read_u32(f, size)) return false;
        remaining -= 8;
        if (size > remaining) return false;
        SubRecord subrecord;
        subrecord.type.assign(sub_type, 4);
        subrecord.data.resize(size);
        if (size && !f.read(reinterpret_cast<char*>(subrecord.data.data()), size)) return false;
        remaining -= size;
        record.subrecords.push_back(std::move(subrecord));
    }
    return remaining == 0;
}

uint64_t fnv1a64(const std::string& s) {
    uint64_t h = 14695981039346656037ull;
    for (unsigned char c : s) { h ^= c; h *= 1099511628211ull; }
    return h;
}

void rebuild_semantics(WorldData& world) {
    world.lands.clear(); world.cells.clear(); world.ltex.clear(); world.regions.clear(); world.pathgrids.clear();
    world.statics.clear(); world.containers.clear(); world.doors.clear(); world.activators.clear(); world.lights.clear();
    world.weapons.clear(); world.armors.clear(); world.clothings.clear(); world.books.clear(); world.alchemies.clear(); world.ingredients.clear(); world.misc_items.clear(); world.keys.clear(); world.apparatuses.clear(); world.repair_items.clear(); world.lockpicks.clear(); world.probes.clear();
    world.npcs.clear(); world.creatures.clear(); world.classes.clear(); world.races.clear(); world.factions.clear(); world.birthsigns.clear(); world.body_parts.clear(); world.leveled_items.clear(); world.leveled_creatures.clear(); world.start_scripts.clear();
    world.gmst.clear(); world.globals.clear(); world.skills.clear(); world.attributes.clear(); world.magic_effects.clear(); world.spells.clear(); world.enchantments.clear();
    world.dialogues.clear(); world.dialogue_infos.clear(); world.journals.clear(); world.quests.clear(); world.scripts.clear(); world.sounds.clear(); world.sound_generators.clear();
    RecordParser parser;
    ParseContext ctx{world, parser};
    tes3_record_registry().dispatch_all(world.raw_records, ctx);
    RecordParser::build_indexes(world);
    world.total_records = world.raw_records.size();
    world.total_objects = world.statics.size() + world.containers.size() + world.doors.size() + world.activators.size() + world.lights.size();
    world.total_items = world.weapons.size() + world.armors.size() + world.clothings.size() + world.books.size() + world.alchemies.size() + world.ingredients.size() + world.misc_items.size() + world.keys.size();
    world.total_characters = world.npcs.size() + world.creatures.size();
}

void write_land_payload(std::ofstream& f, const LandRecord& l) {
    write_i32(f, l.grid_x); write_i32(f, l.grid_y); write_u32(f, l.flags); write_f32(f, l.height_offset);
    uint32_t flags = (l.has_heights ? 1u : 0u) | (l.has_normals ? 2u : 0u) | (l.has_colors ? 4u : 0u) | (l.has_textures ? 8u : 0u) | (l.has_world_map ? 16u : 0u);
    write_u32(f, flags);
    write_bytes(f, std::vector<uint8_t>(l.heights.begin(), l.heights.end()));
    write_bytes(f, std::vector<uint8_t>(l.normals.begin(), l.normals.end())); write_bytes(f, l.colors);
    write_u32(f, static_cast<uint32_t>(l.texture_indices.size()));
    for (auto v : l.texture_indices) write_u16(f, v);
    write_bytes(f, std::vector<uint8_t>(l.world_map.begin(), l.world_map.end()));
}
bool read_land_payload(std::ifstream& f, LandRecord& l) {
    uint32_t flags=0, n=0;
    if (!read_i32(f,l.grid_x)||!read_i32(f,l.grid_y)||!read_u32(f,l.flags)||!read_f32(f,l.height_offset)||!read_u32(f,flags)) return false;
    l.has_heights=flags&1; l.has_normals=flags&2; l.has_colors=flags&4; l.has_textures=flags&8; l.has_world_map=flags&16;
    std::vector<uint8_t> b;
    if (!read_bytes(f,b)) return false;
    l.heights.assign(b.begin(), b.end());
    if (!read_bytes(f,b)) return false;
    l.normals.assign(b.begin(), b.end());
    if (!read_bytes(f,l.colors)||!read_u32(f,n)||n>(1u<<20)) return false;
    l.texture_indices.resize(n); for(auto& v:l.texture_indices) if(!read_u16(f,v)) return false;
    if (!read_bytes(f,b)) return false;
    l.world_map.assign(b.begin(), b.end());
    if (l.has_heights && l.heights.size() == 65*65) {
        l.heightmap.resize(65*65); float row_start=0.f, x_val=0.f;
        for(int y=0;y<65;++y) for(int x=0;x<65;++x) { float d=l.heights[y*65+x]; if(x==0){x_val=(y==0?l.height_offset:row_start)+d; row_start=x_val;} else x_val+=d; l.heightmap[y*65+x]=x_val*8.f; }
    }
    return true;
}

void write_ref(std::ofstream& f, const CellReference& r) {
    write_u32(f,r.refr_index); write_string_raw(f,r.object_id);
    for(float v:{r.position.x,r.position.y,r.position.z,r.rotation.x,r.rotation.y,r.rotation.z}) write_f32(f,v);
    write_f32(f,r.scale); write_u8(f,r.has_scale?1:0); write_u32(f,r.flags);
    write_string_raw(f,r.owner); write_i32(f,r.owner_rank); write_string_raw(f,r.global_variable); write_string_raw(f,r.script_id); write_string_raw(f,r.sound_id);
    write_u32(f,static_cast<uint32_t>(r.inventory.size())); for(const auto& [id,c]:r.inventory){write_string_raw(f,id);write_i32(f,c);}
    write_string_raw(f,r.destination_cell); for(float v:{r.destination_position.x,r.destination_position.y,r.destination_position.z}) write_f32(f,v);
    write_string_raw(f,r.lock_id); write_i32(f,r.lock_level); write_string_raw(f,r.trap_id); write_string_raw(f,r.key_id); write_f32(f,r.health); write_string_raw(f,r.enchantment_id); write_i32(f,r.enchantment_charge); write_string_raw(f,r.owner_faction); write_f32(f,r.owner_disposition);
}
bool read_ref(std::ifstream& f, CellReference& r) {
    uint8_t hs=0; uint32_t n=0; if(!read_u32(f,r.refr_index)||!read_string_raw(f,r.object_id)) return false;
    float* vals[]={&r.position.x,&r.position.y,&r.position.z,&r.rotation.x,&r.rotation.y,&r.rotation.z}; for(auto* v:vals) if(!read_f32(f,*v)) return false;
    if(!read_f32(f,r.scale)||!read_u8(f,hs)||!read_u32(f,r.flags)) return false;
    r.has_scale=hs!=0;
    if(!read_string_raw(f,r.owner)||!read_i32(f,r.owner_rank)||!read_string_raw(f,r.global_variable)||!read_string_raw(f,r.script_id)||!read_string_raw(f,r.sound_id)||!read_u32(f,n)||n>(1u<<20)) return false;
    r.inventory.clear(); for(uint32_t i=0;i<n;++i){std::string id;int32_t c;if(!read_string_raw(f,id)||!read_i32(f,c))return false;r.inventory.emplace_back(std::move(id),c);}
    if(!read_string_raw(f,r.destination_cell)||!read_f32(f,r.destination_position.x)||!read_f32(f,r.destination_position.y)||!read_f32(f,r.destination_position.z)||!read_string_raw(f,r.lock_id)||!read_i32(f,r.lock_level)||!read_string_raw(f,r.trap_id)||!read_string_raw(f,r.key_id)||!read_f32(f,r.health)||!read_string_raw(f,r.enchantment_id)||!read_i32(f,r.enchantment_charge)||!read_string_raw(f,r.owner_faction)||!read_f32(f,r.owner_disposition)) return false;
    r.marker_purpose = editor_marker_purpose(r.object_id);
    return true;
}
}

std::string WorldSerializer::bytes_to_hex(const std::vector<uint8_t>& data) {
    std::ostringstream o; o << std::hex << std::setfill('0'); for(uint8_t b:data) o<<std::setw(2)<<static_cast<unsigned>(b); return o.str();
}
bool WorldSerializer::hex_to_bytes(const std::string& text, std::vector<uint8_t>& data) {
    if(text.size()%2) return false;
    data.clear(); data.reserve(text.size()/2);
    auto hex=[](char c)->int { if(c>='0'&&c<='9')return c-'0'; if(c>='a'&&c<='f')return c-'a'+10; if(c>='A'&&c<='F')return c-'A'+10; return -1; };
    for(size_t i=0;i<text.size();i+=2){int a=hex(text[i]),b=hex(text[i+1]);if(a<0||b<0)return false;data.push_back(static_cast<uint8_t>((a<<4)|b));} return true;
}

bool WorldSerializer::write_raw_records(std::ofstream& f,const WorldData& world){
    // Compact TES3 record encoding: retain the native 16-byte record header and
    // native 8-byte subrecord headers instead of repeating string lengths/types.
    for(const auto& r:world.raw_records){
        const uint32_t payload_size = [&](){ uint64_t n=0; for(const auto& s:r.subrecords) n += 8ull + s.data.size(); return static_cast<uint32_t>(n); }();
        f.write(r.type.data(),4); write_u32(f,payload_size); write_u32(f,r.auxiliary); write_u32(f,r.flags);
        for(const auto& s:r.subrecords){ f.write(s.type.data(),4); write_u32(f,static_cast<uint32_t>(s.data.size())); if(!s.data.empty()) f.write(reinterpret_cast<const char*>(s.data.data()),static_cast<std::streamsize>(s.data.size())); }
    }
    return static_cast<bool>(f);
}

bool WorldSerializer::read_raw_records(std::ifstream& f,uint32_t count,WorldData& world){
    if(count>(1u<<28))return false;
    world.raw_records.clear(); world.raw_records.reserve(count);
    for(uint32_t i=0;i<count;++i){
        ESMRecord r; char type[4]; uint32_t payload=0;
        if(!f.read(type,4)||!read_u32(f,payload)||!read_u32(f,r.auxiliary)||!read_u32(f,r.flags)) return false;
        r.type.assign(type,4); if(payload>(1u<<30))return false;
        uint32_t remaining=payload;
        while(remaining>=8){
            char stype[4]; uint32_t n=0; if(!f.read(stype,4)||!read_u32(f,n))return false; remaining-=8;
            if (n > remaining) return false;
            SubRecord s;
            s.type.assign(stype, 4);
            s.data.resize(n);
            if (n && !f.read(reinterpret_cast<char*>(s.data.data()), n)) return false;
            remaining -= n;
            r.subrecords.push_back(std::move(s));
        }
        if(remaining!=0)return false;
        world.raw_records.push_back(std::move(r));
    }
    return true;
}

bool WorldSerializer::serialize_binary(const WorldData& world,const std::string& path){
    for (const auto& layer : world.plugin_layers) {
        if (layer.header_record.type != "TES3"
            || layer.first_record > world.raw_records.size()
            || layer.record_count > world.raw_records.size() - layer.first_record) return false;
    }
    ensure_parent(path); std::ofstream f(path,std::ios::binary); if(!f)return false;
    std::map<std::string,uint32_t> groups; for(const auto& r:world.raw_records)++groups[r.type];
    f.write(kMagic,4); write_u32(f,kContainerVersion); write_u32(f,static_cast<uint32_t>(world.raw_records.size()));
    // The TES3 header uses compact record framing, so every source header byte
    // survives. No JSON or semantic duplication is stored in this file.
    f.write("TES3",4); uint32_t hp=0; for(const auto& s:world.raw_header_record.subrecords) hp += 8u + static_cast<uint32_t>(s.data.size());
    write_u32(f,hp); write_u32(f,world.raw_header_record.auxiliary); write_u32(f,world.raw_header_record.flags);
    for(const auto& s:world.raw_header_record.subrecords){f.write(s.type.data(),4);write_u32(f,static_cast<uint32_t>(s.data.size()));if(!s.data.empty())f.write(reinterpret_cast<const char*>(s.data.data()),static_cast<std::streamsize>(s.data.size()));}
    write_u32(f, static_cast<uint32_t>(world.plugin_layers.size()));
    for (const auto& layer : world.plugin_layers) {
        write_string_raw(f, layer.path);
        write_string_raw(f, layer.name);
        write_u64(f, layer.first_record);
        write_u64(f, layer.record_count);
        write_plugin_header(f, layer.header_record);
        write_f32(f, layer.header.version);
        write_u32(f, layer.header.file_type);
        write_string_raw(f, layer.header.author);
        write_string_raw(f, layer.header.description);
        write_u32(f, layer.header.num_records);
        write_u32(f, layer.header.next_object_id);
        write_u32(f, static_cast<uint32_t>(layer.header.masters.size()));
        for (const auto& master : layer.header.masters) {
            write_string_raw(f, master.name);
            write_u64(f, master.size);
        }
    }
    // Compact type directory. Counts permit fast type-level planning; the record
    // stream remains in original source order so mod/load-order semantics survive.
    write_u32(f,static_cast<uint32_t>(groups.size())); for(const auto& [type,count]:groups){f.write(type.data(),4);write_u32(f,count);}
    return write_raw_records(f,world);
}

bool WorldSerializer::deserialize_binary(const std::string& path,WorldData& world){
    std::ifstream f(path,std::ios::binary);if(!f)return false; char magic[4]; uint32_t version=0,count=0;
    if(!f.read(magic,4)||std::memcmp(magic,kMagic,4)!=0||!read_u32(f,version)||(version!=2&&version!=kContainerVersion)||!read_u32(f,count))return false;
    world=WorldData{};
    char htype[4];uint32_t hp=0;if(!f.read(htype,4)||std::memcmp(htype,"TES3",4)!=0||!read_u32(f,hp)||!read_u32(f,world.raw_header_record.auxiliary)||!read_u32(f,world.raw_header_record.flags)||hp>(1u<<30))return false;
    world.raw_header_record.type="TES3";uint32_t rem=hp;while(rem>=8){char st[4];uint32_t n=0;if(!f.read(st,4)||!read_u32(f,n))return false;rem-=8;if(n>rem)return false;SubRecord s;s.type.assign(st,4);s.data.resize(n);if(n&&!f.read(reinterpret_cast<char*>(s.data.data()),n))return false;rem-=n;world.raw_header_record.subrecords.push_back(std::move(s));}if(rem)return false;
    // Reconstruct canonical HEDR metadata from its retained raw HEDR/MAST/DATA subrecords.
    for(size_t i=0;i<world.raw_header_record.subrecords.size();++i){const auto& s=world.raw_header_record.subrecords[i];if(s.type=="HEDR"&&s.data.size()>=300){std::memcpy(&world.header.version,s.data.data(),4);std::memcpy(&world.header.file_type,s.data.data()+4,4);const char* a=reinterpret_cast<const char*>(s.data.data()+8);const char* d=reinterpret_cast<const char*>(s.data.data()+40);world.header.author.assign(a,std::find(a, a + 32, '\0'));world.header.description.assign(d,std::find(d, d + 256, '\0'));std::memcpy(&world.header.num_records,s.data.data()+296,4);}else if(s.type=="MAST"){MasterInfo m;m.name=s.as_string();world.header.masters.push_back(std::move(m));}else if(s.type=="DATA"&&!world.header.masters.empty()&&s.data.size()>=8){std::memcpy(&world.header.masters.back().size,s.data.data(),8);}}
    if (version >= 3) {
        uint32_t layer_count = 0;
        if (!read_u32(f, layer_count) || layer_count > (1u << 20)) return false;
        world.plugin_layers.resize(layer_count);
        for (auto& layer : world.plugin_layers) {
            uint64_t first_record = 0, record_count = 0;
            uint32_t master_count = 0;
            if (!read_string_raw(f, layer.path) || !read_string_raw(f, layer.name)
                || !read_u64(f, first_record) || !read_u64(f, record_count)
                || first_record > std::numeric_limits<size_t>::max()
                || record_count > std::numeric_limits<size_t>::max()
                || !read_plugin_header(f, layer.header_record)
                || !read_f32(f, layer.header.version) || !read_u32(f, layer.header.file_type)
                || !read_string_raw(f, layer.header.author)
                || !read_string_raw(f, layer.header.description)
                || !read_u32(f, layer.header.num_records)
                || !read_u32(f, layer.header.next_object_id)
                || !read_u32(f, master_count) || master_count > (1u << 20)) return false;
            layer.first_record = static_cast<size_t>(first_record);
            layer.record_count = static_cast<size_t>(record_count);
            if (layer.header_record.type != "TES3") return false;
            layer.header.masters.resize(master_count);
            for (auto& master : layer.header.masters)
                if (!read_string_raw(f, master.name) || !read_u64(f, master.size)) return false;
        }
    }
    uint32_t groups=0;if(!read_u32(f,groups)||groups>(1u<<16))return false;uint64_t indexed=0;for(uint32_t i=0;i<groups;++i){char type[4];uint32_t n=0;if(!f.read(type,4)||!read_u32(f,n)||n>count)return false;indexed+=n;}if(indexed!=count)return false;
    if (!read_raw_records(f, count, world)) return false;
    for (const auto& layer : world.plugin_layers)
        if (layer.first_record > world.raw_records.size()
            || layer.record_count > world.raw_records.size() - layer.first_record) return false;
    rebuild_semantics(world);
    return true;
}

bool WorldSerializer::serialize_land_binary(const WorldData& world,const std::string& path){
    ensure_parent(path);
    std::ofstream f(path,std::ios::binary); if(!f) return false;
    const uint32_t count=static_cast<uint32_t>(world.lands.size());
    const uint64_t header_size=5+4+4+8+8;
    const uint64_t entry_size=4+4+4+8+8;
    const uint64_t dir_offset=header_size;
    const uint64_t data_offset=dir_offset+entry_size*count;
    f.write(kLandMagic,5); write_u32(f,kSpatialVersion); write_u32(f,count); write_u64(f,dir_offset); write_u64(f,data_offset);
    struct Entry { int32_t x,y; uint32_t flags; uint64_t off,size; };
    std::vector<Entry> entries; entries.reserve(count);
    uint64_t cursor=data_offset;
    for(const auto& l:world.lands){
        // Reserve the directory now; payloads are emitted after it.
        entries.push_back({l.grid_x,l.grid_y,l.flags,cursor,0});
        // Size is deterministic from a temporary memory stream.
        std::ostringstream payload(std::ios::binary);
        auto put32=[&](uint32_t v){payload.write(reinterpret_cast<const char*>(&v),4);};
        auto puti32=[&](int32_t v){payload.write(reinterpret_cast<const char*>(&v),4);};
        auto putf=[&](float v){payload.write(reinterpret_cast<const char*>(&v),4);};
        auto putbytes=[&](const void* p,size_t n){if(n)payload.write(reinterpret_cast<const char*>(p),n);};
        puti32(l.grid_x); puti32(l.grid_y); put32(l.flags); putf(l.height_offset);
        uint32_t hf=(l.has_heights?1u:0u)|(l.has_normals?2u:0u)|(l.has_colors?4u:0u)|(l.has_textures?8u:0u)|(l.has_world_map?16u:0u); put32(hf);
        std::vector<uint8_t> h(l.heights.begin(),l.heights.end()), w(l.world_map.begin(),l.world_map.end()), n(l.normals.begin(),l.normals.end());
        put32(static_cast<uint32_t>(h.size())); putbytes(h.data(),h.size());
        put32(static_cast<uint32_t>(n.size())); putbytes(n.data(),n.size());
        put32(static_cast<uint32_t>(l.colors.size())); putbytes(l.colors.data(),l.colors.size());
        put32(static_cast<uint32_t>(l.texture_indices.size())); putbytes(l.texture_indices.data(),l.texture_indices.size()*sizeof(uint16_t));
        put32(static_cast<uint32_t>(w.size())); putbytes(w.data(),w.size());
        const auto str=payload.str(); entries.back().size=str.size(); cursor+=str.size();
    }
    for(const auto& e:entries){write_i32(f,e.x);write_i32(f,e.y);write_u32(f,e.flags);write_u64(f,e.off);write_u64(f,e.size);}
    for(size_t i=0;i<world.lands.size();++i) write_land_payload(f,world.lands[i]);
    return static_cast<bool>(f);
}

bool WorldSerializer::deserialize_land_binary(const std::string& path,WorldData& world){
    std::ifstream f(path,std::ios::binary); if(!f)return false; char m[5]; uint32_t v=0,n=0; uint64_t dir=0,data=0;
    if(!f.read(m,5)||std::memcmp(m,kLandMagic,5)||!read_u32(f,v)||v!=kSpatialVersion||!read_u32(f,n)||n>(1u<<20)||!read_u64(f,dir)||!read_u64(f,data))return false;
    const uint64_t entry_size=28; if(dir<13||data<dir+entry_size*n)return false;
    world.lands.clear(); world.lands.resize(n);
    for(uint32_t i=0;i<n;++i){int32_t x=0,y=0;uint32_t flags=0;uint64_t off=0,size=0;if(!read_i32(f,x)||!read_i32(f,y)||!read_u32(f,flags)||!read_u64(f,off)||!read_u64(f,size)||off<data||size>(1ull<<34))return false;world.lands[i].grid_x=x;world.lands[i].grid_y=y;world.lands[i].flags=flags;world.lands[i].height_offset=0;}
    f.seekg(static_cast<std::streamoff>(data));
    for(auto& l:world.lands)if(!read_land_payload(f,l))return false;
    RecordParser::build_indexes(world); return true;
}

bool WorldSerializer::serialize_refs_binary(const WorldData& world,const std::string& path){
    ensure_parent(path); std::ofstream f(path,std::ios::binary); if(!f)return false;
    const uint32_t count=static_cast<uint32_t>(world.cells.size()); const uint64_t header=4+4+4+4+8+8; const uint64_t entry=8+4+4+4+4+8+8;
    const uint64_t dir=header, data=dir+entry*count; uint32_t total=0; for(const auto& c:world.cells)total+=static_cast<uint32_t>(c.references.size());
    f.write(kRefsMagic,4);write_u32(f,kSpatialVersion);write_u32(f,count);write_u32(f,total);write_u64(f,dir);write_u64(f,data);
    struct E{uint64_t key_hash;uint32_t index,refs;int32_t x,y;uint64_t off,size;}; std::vector<E> es;es.reserve(count); uint64_t cursor=data;
    for(uint32_t i=0;i<count;++i){const auto& c=world.cells[i]; std::ostringstream payload(std::ios::binary);
        // Cell-local payload: full identity plus every reference. Directory keeps lookup metadata.
        (void)payload;
        // Generate payload in an in-memory byte stream using the same compact field order as read_ref.
        std::ostringstream p(std::ios::binary); auto ps=[&](const std::string& x){uint32_t n=static_cast<uint32_t>(x.size());p.write(reinterpret_cast<const char*>(&n),4);if(n)p.write(x.data(),n);}; auto pu32=[&](uint32_t x){p.write(reinterpret_cast<const char*>(&x),4);}; auto pi32=[&](int32_t x){p.write(reinterpret_cast<const char*>(&x),4);}; auto pu8=[&](uint8_t x){p.write(reinterpret_cast<const char*>(&x),1);}; auto pf=[&](float x){p.write(reinterpret_cast<const char*>(&x),4);};
        ps(c.editor_id);pu8(c.is_interior?1:0);pi32(c.grid_x);pi32(c.grid_y);pu32(static_cast<uint32_t>(c.references.size()));
        // Serialize references into a temporary stream by reproducing write_ref's format.
        for(const auto& r:c.references){pu32(r.refr_index);ps(r.object_id);pf(r.position.x);pf(r.position.y);pf(r.position.z);pf(r.rotation.x);pf(r.rotation.y);pf(r.rotation.z);pf(r.scale);pu8(r.has_scale?1:0);pu32(r.flags);ps(r.owner);pi32(r.owner_rank);ps(r.global_variable);ps(r.script_id);ps(r.sound_id);pu32(static_cast<uint32_t>(r.inventory.size()));for(const auto& [id,cnt]:r.inventory){ps(id);pi32(cnt);}ps(r.destination_cell);pf(r.destination_position.x);pf(r.destination_position.y);pf(r.destination_position.z);ps(r.lock_id);pi32(r.lock_level);ps(r.trap_id);ps(r.key_id);pf(r.health);ps(r.enchantment_id);pi32(r.enchantment_charge);ps(r.owner_faction);pf(r.owner_disposition);}
        const auto bytes=p.str(); es.push_back({fnv1a64(c.editor_id),i,static_cast<uint32_t>(c.references.size()),c.grid_x,c.grid_y,cursor,bytes.size()}); cursor+=bytes.size();
    }
    // Fix the accidental no-op stream write above by truncating back to header before directory.
    f.seekp(static_cast<std::streamoff>(dir));
    for(const auto& e:es){write_u64(f,e.key_hash);write_u32(f,e.index);write_u32(f,e.refs);write_i32(f,e.x);write_i32(f,e.y);write_u64(f,e.off);write_u64(f,e.size);}
    // Payloads again, directly and deterministically.
    for(const auto& c:world.cells){write_string_raw(f,c.editor_id);write_u8(f,c.is_interior?1:0);write_i32(f,c.grid_x);write_i32(f,c.grid_y);write_u32(f,static_cast<uint32_t>(c.references.size()));for(const auto& r:c.references)write_ref(f,r);}
    return static_cast<bool>(f);
}

bool WorldSerializer::deserialize_refs_binary(const std::string& path,WorldData& world){
    std::ifstream f(path,std::ios::binary);if(!f)return false;char m[4];uint32_t v=0,n=0,total=0;uint64_t dir=0,data=0;
    if(!f.read(m,4)||std::memcmp(m,kRefsMagic,4)||!read_u32(f,v)||v!=kSpatialVersion||!read_u32(f,n)||n>(1u<<20)||!read_u32(f,total)||!read_u64(f,dir)||!read_u64(f,data))return false;
    if(data<dir+36ull*n)return false;
    world.cells.clear();
    world.cells.resize(n);
    struct E{uint32_t index,refs;int32_t x,y;uint64_t off,size;};std::vector<E> es(n);
    for(uint32_t i=0;i<n;++i){uint64_t hash=0;if(!read_u64(f,hash)||!read_u32(f,es[i].index)||!read_u32(f,es[i].refs)||!read_i32(f,es[i].x)||!read_i32(f,es[i].y)||!read_u64(f,es[i].off)||!read_u64(f,es[i].size)||es[i].index>=n||es[i].off<data)return false;}
    for(const auto& e:es){f.seekg(static_cast<std::streamoff>(e.off));auto& c=world.cells[e.index];uint8_t interior=1;uint32_t rc=0;if(!read_string_raw(f,c.editor_id)||!read_u8(f,interior)||!read_i32(f,c.grid_x)||!read_i32(f,c.grid_y)||!read_u32(f,rc)||rc!=e.refs)return false;c.is_interior=interior!=0;c.references.resize(rc);for(auto& r:c.references)if(!read_ref(f,r))return false;}
    RecordParser::build_indexes(world);return true;
}

bool WorldSerializer::serialize_pathgrid_binary(const WorldData& world,const std::string& path){
    ensure_parent(path); std::ofstream f(path,std::ios::binary); if(!f)return false;
    const uint32_t count=static_cast<uint32_t>(world.pathgrids.size()); const uint64_t header=4+4+4+8+8; const uint64_t entry=8+4+4+4+8+8;
    const uint64_t dir=header, data=dir+entry*count; f.write(kPgrdMagic,4);write_u32(f,kSpatialVersion);write_u32(f,count);write_u64(f,dir);write_u64(f,data);
    struct E{uint64_t hash;uint32_t index;int32_t width,height;uint64_t off,size;}; std::vector<E> es;es.reserve(count);uint64_t cursor=data;
    for(uint32_t i=0;i<count;++i){const auto& g=world.pathgrids[i];std::ostringstream p(std::ios::binary);auto ps=[&](const std::string& x){uint32_t n=static_cast<uint32_t>(x.size());p.write(reinterpret_cast<const char*>(&n),4);if(n)p.write(x.data(),n);};auto pi=[&](int32_t x){p.write(reinterpret_cast<const char*>(&x),4);};auto pu=[&](uint32_t x){p.write(reinterpret_cast<const char*>(&x),4);};auto pf=[&](float x){p.write(reinterpret_cast<const char*>(&x),4);};ps(g.editor_id);pi(g.width);pi(g.height);pu(static_cast<uint32_t>(g.points.size()));for(const auto& pt:g.points){pf(pt.position.x);pf(pt.position.y);pf(pt.position.z);pu(pt.connections);}pu(static_cast<uint32_t>(g.edges.size()));for(auto e:g.edges)pu(e);const auto bytes=p.str();es.push_back({fnv1a64(g.editor_id),i,g.width,g.height,cursor,bytes.size()});cursor+=bytes.size();}
    for(const auto& e:es){write_u64(f,e.hash);write_u32(f,e.index);write_i32(f,e.width);write_i32(f,e.height);write_u64(f,e.off);write_u64(f,e.size);}
    for(const auto& g:world.pathgrids){write_string_raw(f,g.editor_id);write_i32(f,g.width);write_i32(f,g.height);write_u32(f,static_cast<uint32_t>(g.points.size()));for(const auto& pt:g.points){write_f32(f,pt.position.x);write_f32(f,pt.position.y);write_f32(f,pt.position.z);write_u32(f,pt.connections);}write_u32(f,static_cast<uint32_t>(g.edges.size()));for(auto e:g.edges)write_u32(f,e);}
    return static_cast<bool>(f);
}

bool WorldSerializer::deserialize_pathgrid_binary(const std::string& path,WorldData& world){
    std::ifstream f(path,std::ios::binary);if(!f)return false;char m[4];uint32_t v=0,n=0;uint64_t dir=0,data=0;if(!f.read(m,4)||std::memcmp(m,kPgrdMagic,4)||!read_u32(f,v)||v!=kSpatialVersion||!read_u32(f,n)||n>(1u<<20)||!read_u64(f,dir)||!read_u64(f,data)||data<dir+36ull*n)return false;
    struct E{uint32_t index;int32_t width,height;uint64_t off,size;};std::vector<E> es(n);for(uint32_t i=0;i<n;++i){uint64_t hash=0;if(!read_u64(f,hash)||!read_u32(f,es[i].index)||!read_i32(f,es[i].width)||!read_i32(f,es[i].height)||!read_u64(f,es[i].off)||!read_u64(f,es[i].size)||es[i].index>=n||es[i].off<data)return false;}
    world.pathgrids.clear();world.pathgrids.resize(n);for(const auto& e:es){f.seekg(static_cast<std::streamoff>(e.off));auto& g=world.pathgrids[e.index];uint32_t np=0,ne=0;if(!read_string_raw(f,g.editor_id)||!read_i32(f,g.width)||!read_i32(f,g.height)||!read_u32(f,np)||np>(1u<<24))return false;g.points.resize(np);for(auto& pt:g.points){if(!read_f32(f,pt.position.x)||!read_f32(f,pt.position.y)||!read_f32(f,pt.position.z)||!read_u32(f,pt.connections))return false;pt.flags=static_cast<uint8_t>(pt.connections&0xff);pt.connection_count=static_cast<uint8_t>((pt.connections>>8)&0xff);pt.unknown=static_cast<uint16_t>((pt.connections>>16)&0xffff);}if(!read_u32(f,ne)||ne>(1u<<28))return false;g.edges.resize(ne);for(auto& edge:g.edges)if(!read_u32(f,edge))return false;}
    return true;
}

} // namespace keening::tes3
