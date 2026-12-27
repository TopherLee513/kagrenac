// kagrenac/kagrenac-gx/src/kagrenac_bridge.cpp
#include "godowind/kagrenac_bridge.hpp"

#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/vector3.hpp>
#include <godot_cpp/variant/utility_functions.hpp>
#include <godot_cpp/classes/os.hpp>
#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/engine.hpp>

#include <filesystem>
#include <cstring>

namespace godowind {

namespace fs = std::filesystem;

godot::Array masters_to_array(const keening::HEDRData& h) {
    godot::Array arr;
    for (const auto& m : h.masters) {
        godot::Dictionary d;
        d["name"] = godot::String(m.name.c_str());
        d["size"] = static_cast<int64_t>(m.size);
        arr.push_back(d);
    }
    return arr;
}

godot::Dictionary hedr_to_dict(const keening::HEDRData& h, bool is_master,
                               const std::string& plugin_name,
                               const std::string& path) {
    godot::Dictionary d;
    d["plugin_name"] = godot::String(plugin_name.c_str());
    d["file_path"] = godot::String(path.c_str());
    d["version"] = h.version;
    d["file_type"] = static_cast<int64_t>(h.file_type);
    d["author"] = godot::String(h.author.c_str());
    d["description"] = godot::String(h.description.c_str());
    d["num_records"] = static_cast<int32_t>(h.num_records);
    d["next_object_id"] = static_cast<int64_t>(h.next_object_id);
    d["is_master"] = is_master;
    d["masters"] = masters_to_array(h);
    std::error_code ec;
    const auto file_size = fs::file_size(path, ec);
    d["file_size"] = ec ? int64_t{0} : static_cast<int64_t>(file_size);
    return d;
}

godot::Dictionary type_counts_to_dict(const std::unordered_map<std::string, size_t>& counts) {
    godot::Dictionary d;
    for (const auto& [k, v] : counts)
        d[godot::String(k.c_str())] = static_cast<int64_t>(v);
    return d;
}

std::set<std::string> packed_types_to_set(const godot::PackedStringArray& types) {
    std::set<std::string> out;
    for (int i = 0; i < types.size(); ++i)
        out.insert(std::string(types[i].utf8().get_data()));
    return out;
}

// ─── Record Conversion ──────────────────────────────────────────────────────

godot::Dictionary record_to_dict(const keening::ESMRecord& rec) {
    godot::Dictionary d;
    d["type"] = godot::String(rec.type.c_str());
    d["flags"] = static_cast<int64_t>(rec.flags);
    d["form_id"] = static_cast<int64_t>(rec.form_id);

    godot::Array subs;
    for (const auto& sr : rec.subrecords) {
        godot::Dictionary s;
        s["type"] = godot::String(sr.type.c_str());
        s["size"] = static_cast<int32_t>(sr.data.size());
        const std::string str = sr.as_string();
        bool printable = !str.empty();
        for (unsigned char c : str) {
            if (c < 32 && c != 9 && c != 10 && c != 13) {
                printable = false;
                break;
            }
        }
        if (printable)
            s["string"] = godot::String(str.c_str());
        subs.push_back(s);
    }
    d["subrecords"] = subs;
    
    std::string name = rec.get_string("NAME");
    if (name.empty()) name = rec.get_string("FNAM");
    if (!name.empty())
        d["name"] = godot::String(name.c_str());
    return d;
}

godot::Array records_to_array(const std::vector<keening::ESMRecord>& recs) {
    godot::Array arr;
    arr.resize(static_cast<int64_t>(recs.size()));
    for (size_t i = 0; i < recs.size(); ++i)
        arr[static_cast<int64_t>(i)] = record_to_dict(recs[i]);
    return arr;
}

// ─── Initialize ────────────────────────────────────────────────────────────

void initialize_kagrenac_bridge() {
    godot::UtilityFunctions::print("Godowind: Initialized");
}

} // namespace godowind
