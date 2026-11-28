/**
 * @file runtime.cpp
 * @brief GodowindRuntime — stream Data Files into live Godot nodes.
 */

#include "godowind/runtime.hpp"
#include <godot_cpp/core/memory.hpp>

#include <godot_cpp/classes/box_mesh.hpp>
#include <godot_cpp/classes/dir_access.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/static_body3d.hpp>
#include <godot_cpp/classes/collision_shape3d.hpp>
#include <godot_cpp/classes/concave_polygon_shape3d.hpp>
#include <godot_cpp/classes/omni_light3d.hpp>
#include <godot_cpp/classes/light3d.hpp>
#include <godot_cpp/classes/standard_material3d.hpp>
#include <godot_cpp/classes/base_material3d.hpp>
#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/image_texture.hpp>
#include <godot_cpp/classes/mesh.hpp>
#include <godot_cpp/variant/utility_functions.hpp>
#include <godot_cpp/variant/transform3d.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <keening/esm_reader.hpp>
#include <keening/plugin.hpp>
#include <keening/tes3/record_parser.hpp>
#include <keening/tes3/morrowind_ini.hpp>
#include <sunder/stream.hpp>
#include <sunder/dds_decoder.hpp>
#include <sunder/terrain.hpp>
#include <sunder/world_scale.hpp>
#include <wraithguard/asset_builder.hpp>

#include <algorithm>
#include <cctype>
#include <charconv>
#include <filesystem>
#include <fstream>
#include <cstring>
#include <array>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string_view>

namespace fs = std::filesystem;

namespace godowind {

namespace {

std::string gd_to_std(const godot::String& s) {
    godot::CharString utf = s.utf8();
    return std::string(utf.get_data(), utf.length());
}

godot::String std_to_gd(const std::string& s) {
    return godot::String::utf8(s.c_str());
}

std::string lower_copy(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

int plugin_rank(const std::string& filename_lower) {
    if (filename_lower == "morrowind.esm") return 0;
    if (filename_lower == "tribunal.esm") return 1;
    if (filename_lower == "bloodmoon.esm") return 2;
    if (filename_lower.size() >= 4 && filename_lower.ends_with(".esm")) return 50;
    return 100;
}

std::string sanitize_node_name(std::string s) {
    for (char& c : s) {
        if (c == '/' || c == '\\' || c == ':' || c == '%' || c == '"' || c == '.' || c == ' ')
            c = '_';
    }
    if (s.empty()) s = "ref";
    if (s.size() > 48) s.resize(48);
    return s;
}

// godot-cpp builds with -fno-exceptions; never use std::stoi/try here.
std::optional<int> parse_int_nothrow(std::string_view text) {
    int value = 0;
    const char* first = text.data();
    const char* last = first + text.size();
    auto [ptr, ec] = std::from_chars(first, last, value);
    if (ec != std::errc{} || ptr != last) return std::nullopt;
    return value;
}

} // namespace

GodowindRuntime::GodowindRuntime() = default;

GodowindRuntime::~GodowindRuntime() {
    m_loaded_roots.clear();
    m_bsas.clear();
}

void GodowindRuntime::_bind_methods() {
    using godot::ClassDB;
    using godot::D_METHOD;
    using godot::PropertyInfo;
    using godot::Variant;
    using godot::String;

    ClassDB::bind_method(D_METHOD("set_data_files", "path"), &GodowindRuntime::set_data_files);
    ClassDB::bind_method(D_METHOD("get_data_files"), &GodowindRuntime::get_data_files);
    ClassDB::bind_method(D_METHOD("scan_plugins"), &GodowindRuntime::scan_plugins);
    ClassDB::bind_method(D_METHOD("load_plugin", "plugin_filename"), &GodowindRuntime::load_plugin);
    ClassDB::bind_method(D_METHOD("load_game", "selected_plugins"), &GodowindRuntime::load_game,
                         DEFVAL(godot::PackedStringArray()));
    ClassDB::bind_method(D_METHOD("open_bsa", "bsa_filename"), &GodowindRuntime::open_bsa, DEFVAL(String()));
    ClassDB::bind_method(D_METHOD("mount_all_bsas"), &GodowindRuntime::mount_all_bsas);

    ClassDB::bind_method(D_METHOD("list_interior_cells"), &GodowindRuntime::list_interior_cells);
    ClassDB::bind_method(D_METHOD("list_exterior_cells"), &GodowindRuntime::list_exterior_cells);
    ClassDB::bind_method(D_METHOD("load_cell", "cell_id"), &GodowindRuntime::load_cell);
    ClassDB::bind_method(D_METHOD("load_cell_into", "cell_id", "parent"), &GodowindRuntime::load_cell_into);
    ClassDB::bind_method(D_METHOD("load_terrain", "grid_x", "grid_y", "parent"), &GodowindRuntime::load_terrain, DEFVAL(godot::Variant()));
    ClassDB::bind_method(D_METHOD("resolve_model", "object_id"), &GodowindRuntime::resolve_model);
    ClassDB::bind_method(D_METHOD("unload_cells"), &GodowindRuntime::unload_cells);

    ClassDB::bind_method(D_METHOD("is_ready"), &GodowindRuntime::is_ready);
    ClassDB::bind_method(D_METHOD("get_last_error"), &GodowindRuntime::get_last_error);
    ClassDB::bind_method(D_METHOD("get_status"), &GodowindRuntime::get_status);
    ClassDB::bind_method(D_METHOD("get_cell_count"), &GodowindRuntime::get_cell_count);
    ClassDB::bind_method(D_METHOD("get_static_count"), &GodowindRuntime::get_static_count);

    ClassDB::add_property(
        "GodowindRuntime",
        PropertyInfo(Variant::STRING, "data_files"),
        "set_data_files",
        "get_data_files");
}

void GodowindRuntime::set_data_files(const godot::String& path) {
    m_data_files = gd_to_std(path);
    while (!m_data_files.empty() && (m_data_files.back() == '/' || m_data_files.back() == '\\'))
        m_data_files.pop_back();
    const fs::path selected(m_data_files);
    std::error_code ec;
    if (fs::is_directory(selected / "Data Files", ec))
        m_data_files = (selected / "Data Files").string();
    m_last_error.clear();
    godot::UtilityFunctions::print("GodowindRuntime: Data Files = ", std_to_gd(m_data_files));
}

godot::String GodowindRuntime::get_data_files() const {
    return std_to_gd(m_data_files);
}

godot::PackedStringArray GodowindRuntime::scan_plugins() const {
    godot::PackedStringArray out;
    if (m_data_files.empty() || !fs::is_directory(m_data_files))
        return out;

    struct Entry {
        std::string name;
        int rank = 100;
    };
    std::vector<Entry> entries;
    std::error_code ec;
    for (auto it = fs::directory_iterator(m_data_files, ec); it != fs::directory_iterator(); ++it) {
        if (!it->is_regular_file(ec)) continue;
        std::string name = it->path().filename().string();
        std::string low = lower_copy(name);
        if (!(low.ends_with(".esm") || low.ends_with(".esp") || low.ends_with(".omwaddon")))
            continue;
        entries.push_back({name, plugin_rank(low)});
    }
    std::sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b) {
        if (a.rank != b.rank) return a.rank < b.rank;
        return lower_copy(a.name) < lower_copy(b.name);
    });
    for (const auto& e : entries)
        out.push_back(std_to_gd(e.name));
    return out;
}

bool GodowindRuntime::load_plugin(const godot::String& plugin_filename) {
    m_last_error.clear();
    if (m_data_files.empty()) {
        m_last_error = "Data Files path not set";
        godot::UtilityFunctions::push_error(std_to_gd(m_last_error));
        return false;
    }
    std::string name = gd_to_std(plugin_filename);
    fs::path path = fs::path(m_data_files) / name;
    if (!fs::is_regular_file(path)) {
        m_last_error = "Plugin not found: " + path.string();
        godot::UtilityFunctions::push_error(std_to_gd(m_last_error));
        return false;
    }

    keening::ESMReader reader;
    if (!reader.load(path.string())) {
        m_last_error = reader.last_error();
        godot::UtilityFunctions::push_error("Keening load failed: ", std_to_gd(m_last_error));
        return false;
    }

    keening::tes3::RecordParser parser;
    // A direct plugin load is intentionally a fresh world. load_game() is the
    // load-order path and layers plugins into the same WorldData instance.
    m_world = keening::tes3::WorldData{};
    if (!parser.parse_all(reader, m_world)) {
        m_last_error = "RecordParser::parse_all failed";
        godot::UtilityFunctions::push_error(std_to_gd(m_last_error));
        return false;
    }

    m_plugin_path = path.string();
    m_world_loaded = true;
    godot::UtilityFunctions::print(
        "GodowindRuntime: loaded ", plugin_filename,
        " cells=", static_cast<int64_t>(m_world.cells.size()),
        " statics=", static_cast<int64_t>(m_world.statics.size()));
    return true;
}

bool GodowindRuntime::load_game(const godot::PackedStringArray& selected_plugins) {
    m_last_error.clear();
    m_world_loaded = false;
    if (m_data_files.empty() || !fs::is_directory(m_data_files)) {
        m_last_error = "Data Files path is not set or does not exist";
        return false;
    }

    auto plugins = scan_plugins();
    if (plugins.is_empty()) {
        m_last_error = "No ESM/ESP/OMWAddon plugins found under Data Files";
        return false;
    }

    std::vector<std::string> requested;
    std::set<std::string> requested_keys;
    if (selected_plugins.is_empty()) {
        for (int i = 0; i < plugins.size(); ++i) {
            const std::string name = gd_to_std(plugins[i]);
            if (lower_copy(name) == "morrowind.esm") {
                requested.push_back(name);
                requested_keys.insert(lower_copy(name));
                break;
            }
        }
        if (requested.empty()) {
            m_last_error = "Morrowind.esm was not found; select a supported game plugin.";
            return false;
        }
    } else {
        for (int i = 0; i < selected_plugins.size(); ++i) {
            const std::string wanted = lower_copy(gd_to_std(selected_plugins[i]));
            bool found = false;
            for (int j = 0; j < plugins.size(); ++j) {
                const std::string name = gd_to_std(plugins[j]);
                if (lower_copy(name) != wanted) continue;
                if (requested_keys.insert(wanted).second) requested.push_back(name);
                found = true;
                break;
            }
            if (!found) {
                m_last_error = "Selected plugin is not in Data Files: " + wanted;
                return false;
            }
        }
        if (requested.empty()) {
            m_last_error = "Select Morrowind.esm or another plugin before starting.";
            return false;
        }
    }

    // First establish the user's configured order, then recursively move each
    // plugin's masters in front of it. This mirrors TES3's dependency rule and
    // prevents an INI entry from accidentally loading a child before its master.
    std::vector<std::string> configured;
    const fs::path ini = fs::path(m_data_files).parent_path() / "Morrowind.ini";
    keening::tes3::MorrowindIni ini_reader;
    if (ini_reader.load(ini.string())) {
        std::vector<std::pair<int, std::string>> entries;
        if (const auto it = ini_reader.sections().find("Game Files"); it != ini_reader.sections().end()) {
            for (const auto& [key, value] : it->second) {
                if (lower_copy(key).rfind("gamefile", 0) != 0) continue;
                if (const auto idx = parse_int_nothrow(key.substr(8))) {
                    entries.emplace_back(*idx, value);
                }
            }
        }
        std::sort(entries.begin(), entries.end());
        for (const auto& [idx, value] : entries) {
            (void)idx;
            if (!requested_keys.count(lower_copy(value))) continue;
            for (int i = 0; i < plugins.size(); ++i) {
                if (lower_copy(gd_to_std(plugins[i])) == lower_copy(value)) {
                    configured.push_back(gd_to_std(plugins[i]));
                    break;
                }
            }
        }
    }
    for (const auto& name : requested) {
        if (std::none_of(configured.begin(), configured.end(), [&](const auto& x) { return lower_copy(x) == lower_copy(name); }))
            configured.push_back(name);
    }

    std::vector<std::string> ordered;
    std::set<std::string> emitted;
    std::set<std::string> visiting;
    std::function<void(const std::string&)> append_with_masters = [&](const std::string& name) {
        const std::string key = lower_copy(name);
        if (emitted.count(key)) return;
        if (visiting.count(key)) return; // malformed circular dependency; keep deterministic order.
        visiting.insert(key);
        const fs::path path = fs::path(m_data_files) / name;
        keening::PluginDocument doc;
        if (doc.load(path.string())) {
            for (const auto& master : doc.header().masters) {
                const std::string master_name = fs::path(master.name).filename().string();
                for (int i = 0; i < plugins.size(); ++i) {
                    const std::string available = gd_to_std(plugins[i]);
                    if (lower_copy(available) == lower_copy(master_name)) {
                        append_with_masters(available);
                        break;
                    }
                }
            }
        }
        visiting.erase(key);
        if (emitted.insert(key).second) ordered.push_back(name);
    };
    for (const auto& name : configured) append_with_masters(name);
    m_plugin_load_order = ordered;

    m_bsas.clear();
    m_bsa_path.clear();
    m_world = keening::tes3::WorldData{};
    keening::tes3::RecordParser parser;
    int loaded = 0;
    for (const auto& name : m_plugin_load_order) {
        const fs::path path = fs::path(m_data_files) / name;
        keening::ESMReader reader;
        if (!reader.load(path.string())) {
            m_last_error = "Failed to load plugin " + name + ": " + reader.last_error();
            return false;
        }
        if (!parser.parse_layer(reader, m_world)) {
            m_last_error = "Failed to parse plugin: " + name;
            return false;
        }
        m_plugin_path = path.string();
        ++loaded;
    }

    mount_all_bsas();
    m_world_loaded = loaded > 0;
    godot::UtilityFunctions::print("GodowindRuntime: load order loaded plugins=", loaded,
        " cells=", static_cast<int64_t>(m_world.cells.size()),
        " statics=", static_cast<int64_t>(m_world.statics.size()),
        " bsas=", static_cast<int64_t>(m_bsas.size()));
    return m_world_loaded;
}

bool GodowindRuntime::open_bsa(const godot::String& bsa_filename) {
    m_last_error.clear();
    if (m_data_files.empty()) {
        m_last_error = "Data Files path not set";
        return false;
    }
    std::string name = gd_to_std(bsa_filename);
    if (name.empty()) name = "Morrowind.bsa";
    const fs::path path = fs::path(m_data_files) / name;
    if (!fs::is_regular_file(path)) {
        m_last_error = "BSA not found under Data Files: " + path.string();
        return false;
    }
    auto archive = sunder::stream_bsa(path.string());
    if (!archive || !archive->open(path.string())) {
        m_last_error = archive ? archive->last_error() : "stream_bsa failed";
        return false;
    }
    m_bsa_path = path.string();
    m_bsas.push_back(std::move(archive));
    godot::UtilityFunctions::print("GodowindRuntime: mounted BSA ", std_to_gd(path.string()),
        " files=", static_cast<int64_t>(m_bsas.back()->file_count()));
    return true;
}

bool GodowindRuntime::mount_all_bsas() {
    if (m_data_files.empty() || !fs::is_directory(m_data_files)) return false;
    m_bsas.clear();
    m_bsa_path.clear();

    std::map<std::string, fs::path> available;
    std::error_code ec;
    for (auto it = fs::directory_iterator(m_data_files, ec); it != fs::directory_iterator(); ++it) {
        if (!it->is_regular_file(ec)) continue;
        if (lower_copy(it->path().extension().string()) == ".bsa")
            available[lower_copy(it->path().filename().string())] = it->path();
    }

    std::set<std::string> mounted;
    auto mount = [&](const fs::path& path) {
        const std::string key = lower_copy(path.filename().string());
        if (mounted.count(key)) return;
        auto archive = sunder::stream_bsa(path.string());
        if (!archive || !archive->open(path.string())) return;
        m_bsas.push_back(std::move(archive));
        mounted.insert(key);
        if (m_bsa_path.empty()) m_bsa_path = path.string();
    };

    // TES3 normally pairs plugins and BSAs. Mount only selected plugins and
    // their masters; unrelated add-on archives would waste memory and startup time.
    for (const auto& plugin : m_plugin_load_order) {
        const std::string stem = lower_copy(fs::path(plugin).stem().string() + ".bsa");
        auto it = available.find(stem);
        if (it != available.end()) mount(it->second);
    }
    return !m_bsas.empty();
}

godot::PackedStringArray GodowindRuntime::list_interior_cells() const {
    godot::PackedStringArray out;
    for (const auto& c : m_world.cells) {
        if (c.is_interior)
            out.push_back(std_to_gd(c.editor_id));
    }
    return out;
}

godot::PackedStringArray GodowindRuntime::list_exterior_cells() const {
    godot::PackedStringArray out;
    for (const auto& c : m_world.cells) {
        if (c.is_exterior())
            out.push_back(std_to_gd(c.grid_key()));
    }
    return out;
}

const keening::tes3::CellRecord* GodowindRuntime::find_cell(const std::string& id) const {
    for (auto it = m_world.cells.rbegin(); it != m_world.cells.rend(); ++it) {
        if (it->editor_id == id) return &*it;
        if (it->is_exterior() && it->grid_key() == id) return &*it;
    }
    // Case-insensitive interior match, newest load-order definition first.
    std::string low = lower_copy(id);
    for (auto it = m_world.cells.rbegin(); it != m_world.cells.rend(); ++it) {
        if (lower_copy(it->editor_id) == low) return &*it;
    }
    return nullptr;
}

const keening::tes3::LightRecord* GodowindRuntime::find_light(const std::string& id) const {
    for (auto it = m_world.lights.rbegin(); it != m_world.lights.rend(); ++it) {
        if (it->editor_id == id || lower_copy(it->editor_id) == lower_copy(id)) return &*it;
    }
    return nullptr;
}

const keening::tes3::LandRecord* GodowindRuntime::find_land(int grid_x, int grid_y) const {
    const auto key = std::to_string(grid_x) + "_" + std::to_string(grid_y);
    auto it = m_world.lands_by_grid.find(key);
    return it == m_world.lands_by_grid.end() ? nullptr : it->second;
}

godot::String GodowindRuntime::resolve_model(const godot::String& object_id) const {
    return std_to_gd(resolve_modl(gd_to_std(object_id)));
}


std::string GodowindRuntime::resolve_modl(const std::string& object_id) const {
    auto lookup = [&](const auto& values) -> std::string {
        // Later plugins override earlier definitions. parse_layer() retains all
        // definitions for provenance, so runtime lookup must walk newest first.
        for (auto it = values.rbegin(); it != values.rend(); ++it) {
            if (it->editor_id == object_id && !it->model_path.empty()) return it->model_path;
        }
        const std::string wanted = lower_copy(object_id);
        for (auto it = values.rbegin(); it != values.rend(); ++it) {
            if (lower_copy(it->editor_id) == wanted && !it->model_path.empty()) return it->model_path;
        }
        return {};
    };
    if (auto v = lookup(m_world.statics); !v.empty()) return v;
    if (auto v = lookup(m_world.containers); !v.empty()) return v;
    if (auto v = lookup(m_world.doors); !v.empty()) return v;
    if (auto v = lookup(m_world.activators); !v.empty()) return v;
    if (auto v = lookup(m_world.lights); !v.empty()) return v;
    if (auto v = lookup(m_world.weapons); !v.empty()) return v;
    if (auto v = lookup(m_world.armors); !v.empty()) return v;
    if (auto v = lookup(m_world.clothings); !v.empty()) return v;
    if (auto v = lookup(m_world.books); !v.empty()) return v;
    if (auto v = lookup(m_world.alchemies); !v.empty()) return v;
    if (auto v = lookup(m_world.ingredients); !v.empty()) return v;
    if (auto v = lookup(m_world.misc_items); !v.empty()) return v;
    if (auto v = lookup(m_world.keys); !v.empty()) return v;
    if (auto v = lookup(m_world.apparatuses); !v.empty()) return v;
    if (auto v = lookup(m_world.repair_items); !v.empty()) return v;
    if (auto v = lookup(m_world.lockpicks); !v.empty()) return v;
    if (auto v = lookup(m_world.probes); !v.empty()) return v;
    if (auto v = lookup(m_world.body_parts); !v.empty()) return v;
    if (auto v = lookup(m_world.npcs); !v.empty()) return v;
    if (auto v = lookup(m_world.creatures); !v.empty()) return v;
    return {};
}


std::string GodowindRuntime::find_loose_asset(const std::string& asset_path) const {
    std::string key = asset_path;
    std::replace(key.begin(), key.end(), '\\', '/');
    while (key.rfind("./", 0) == 0) key.erase(0, 2);
    while (!key.empty() && key.front() == '/') key.erase(key.begin());
    const std::string wanted = lower_copy(key);

    auto candidate = fs::path(m_data_files) / fs::path(key);
    std::error_code ec;
    if (fs::is_regular_file(candidate, ec)) return candidate.string();

    // TES3 assets are normally rooted in meshes/, textures/, sound/, music/.
    // Models in records often omit the directory, so try the canonical roots.
    const std::array<const char*, 4> roots = {"meshes", "textures", "sound", "music"};
    for (const char* root : roots) {
        candidate = fs::path(m_data_files) / root / fs::path(key).filename();
        if (fs::is_regular_file(candidate, ec)) return candidate.string();
    }

    // Android/Linux paths are case-sensitive while Bethesda paths are not.
    // Match the complete relative path first, then the basename as a last
    // resort. Never select an unrelated file merely because its basename is
    // similar when a full logical path exists.
    for (fs::recursive_directory_iterator it(m_data_files, ec), end; it != end && !ec; it.increment(ec)) {
        if (!it->is_regular_file(ec)) continue;
        const std::string rel = lower_copy(it->path().lexically_relative(m_data_files).generic_string());
        if (rel == wanted || rel.ends_with("/" + wanted)) return it->path().string();
    }
    return {};
}

sunder::ByteStreamPtr GodowindRuntime::open_asset_stream(const std::string& asset_path) const {
    std::string key = asset_path;
    std::replace(key.begin(), key.end(), '/', '\\');
    while (!key.empty() && key.front() == '\\') key.erase(key.begin());

    // Archives follow plugin load order: later plugin BSAs override masters.
    // Keep loose Data Files as a fallback so runtime matches the asset index.
    for (auto it = m_bsas.rbegin(); it != m_bsas.rend(); ++it) {
        if (!*it || !(*it)->is_open()) continue;
        std::vector<std::string> candidates = {key, lower_copy(key)};
        if (!key.starts_with("meshes\\") && !key.starts_with("textures\\") && !key.starts_with("sound\\") && !key.starts_with("music\\"))
            candidates.push_back("meshes\\" + key);
        for (const auto& candidate : candidates) {
            if ((*it)->has_file(candidate)) {
                auto stream = (*it)->open_entry(candidate);
                if (stream && stream->good()) return stream;
            }
        }
    }

    if (const std::string loose = find_loose_asset(asset_path); !loose.empty()) {
        auto stream = sunder::stream_file(loose);
        if (stream && stream->good()) return stream;
    }
    return {};
}

godot::Node3D* GodowindRuntime::load_cell(const godot::String& cell_id) {
    return load_cell_into(cell_id, this);
}

godot::Node3D* GodowindRuntime::load_cell_into(const godot::String& cell_id, godot::Node3D* parent) {
    m_last_error.clear();
    if (!m_world_loaded) {
        m_last_error = "No plugin loaded";
        godot::UtilityFunctions::push_error(std_to_gd(m_last_error));
        return nullptr;
    }

    std::string id = gd_to_std(cell_id);
    const keening::tes3::CellRecord* cell = find_cell(id);
    if (!cell) {
        m_last_error = "Cell not found: " + id;
        godot::UtilityFunctions::push_error(std_to_gd(m_last_error));
        return nullptr;
    }

    if (m_bsas.empty()) {
        // Best-effort auto mount. This still only opens source archives; it never extracts them.
        mount_all_bsas();
    }

    auto* root = memnew(godot::Node3D);
    root->set_name(std_to_gd("Cell_" + sanitize_node_name(cell->editor_id.empty() ? id : cell->editor_id)));
    root->set_meta("kagrenac_cell", std_to_gd(cell->editor_id));
    root->set_meta("kagrenac_interior", cell->is_interior);
    root->set_meta("kagrenac_grid_x", cell->grid_x);
    root->set_meta("kagrenac_grid_y", cell->grid_y);

    // Shared placeholder mesh for refs without runtime NIF decode yet
    godot::Ref<godot::BoxMesh> box;
    box.instantiate();
    box->set_size(godot::Vector3(0.5f, 0.5f, 0.5f));

    int placed = 0;
    int with_modl = 0;
    int streamed = 0;
    godot::Vector3 center(0, 0, 0);
    int center_count = 0;

    for (const auto& ref : cell->references) {
        auto* mi = memnew(godot::MeshInstance3D);
        std::string n = sanitize_node_name(ref.object_id.empty() ? "ref" : ref.object_id);
        mi->set_name(std_to_gd(n));
        mi->set_mesh(box);

        const float sx = ref.has_scale ? ref.scale : 1.0f;
        // Morrowind: Z-up; Godot: Y-up. Preserve all three Euler rotation axes.
        godot::Vector3 origin(ref.position.x, ref.position.z, -ref.position.y);
        origin *= sunder::tes3_to_godot;
        center += origin;
        ++center_count;
        godot::Basis basis;
        basis = basis.rotated(godot::Vector3(1, 0, 0), ref.rotation.x);
        basis = basis.rotated(godot::Vector3(0, 1, 0), -ref.rotation.z);
        basis = basis.rotated(godot::Vector3(0, 0, 1), -ref.rotation.y);
        basis = basis.scaled(godot::Vector3(sx, sx, sx));
        godot::Transform3D xf(basis, origin);
        mi->set_transform(xf);

        mi->set_meta("object_id", std_to_gd(ref.object_id));
        std::string modl = resolve_modl(ref.object_id);
        if (!modl.empty()) {
            mi->set_meta("modl", std_to_gd(modl));
            ++with_modl;
            auto stream = open_asset_stream(modl);
            std::vector<uint8_t> nif_bytes;
            if (stream && stream->good()) nif_bytes = stream->read_all();
            if (!nif_bytes.empty()) {
                wraithguard::AssetBuilder builder;
                godot::PackedByteArray gd_bytes;
                gd_bytes.resize(static_cast<int64_t>(nif_bytes.size()));
                std::memcpy(gd_bytes.ptrw(), nif_bytes.data(), nif_bytes.size());
                auto mesh = builder.build_nif_bytes_with_textures(
                    gd_bytes, godot::String(modl.c_str()),
                    [this](const std::string& texture_path) {
                        auto tex_stream = open_asset_stream(texture_path);
                        return tex_stream && tex_stream->good() ? tex_stream->read_all() : std::vector<uint8_t>{};
                    });
                if (mesh.is_valid()) {
                    mi->set_mesh(mesh);
                    mi->set_meta("nif_decoded", true);
                    ++streamed;
                } else {
                    mi->set_meta("nif_decode_error", builder.last_error());
                }
            }
            mi->set_meta("asset_streamed_in_memory", !nif_bytes.empty());
        }

        // Build collision directly from the in-memory Godot mesh. No collision asset is exported.
        if (mi->get_mesh().is_valid() && mi->get_mesh()->get_surface_count() > 0) {
            godot::PackedVector3Array faces = mi->get_mesh()->get_faces();
            if (!faces.is_empty()) {
                auto* body = memnew(godot::StaticBody3D);
                body->set_name(std_to_gd(n + "_Collision"));
                body->set_transform(xf);
                auto* shape_node = memnew(godot::CollisionShape3D);
                auto shape = godot::Ref<godot::ConcavePolygonShape3D>();
                shape.instantiate();
                shape->set_faces(faces);
                shape_node->set_shape(shape);
                body->add_child(shape_node);
                root->add_child(body);
            }
        }

        if (const auto* light = find_light(ref.object_id)) {
            auto* node = memnew(godot::OmniLight3D);
            node->set_name(std_to_gd(n + "_Light"));
            node->set_transform(xf);
            node->set_param(godot::Light3D::PARAM_RANGE,
                sunder::to_godot(light->radius > 0.0f ? light->radius : 128.0f));
            node->set_color(godot::Color(light->color.r, light->color.g, light->color.b, 1.0f));
            node->set_meta("tes3_light_id", std_to_gd(light->editor_id));
            node->set_meta("tes3_light_time", light->time);
            node->set_meta("tes3_light_flags", static_cast<int64_t>(light->flags));
            root->add_child(node);
        }

        root->add_child(mi);
        ++placed;
    }

    if (center_count > 0) center /= static_cast<float>(center_count);
    root->set_meta("kagrenac_center", center);
    root->set_meta("kagrenac_reference_count", placed);
    if (!parent) parent = this;
    parent->add_child(root);
    m_loaded_roots.push_back(root);
    godot::UtilityFunctions::print(
        "GodowindRuntime: cell '", cell_id, "' refs=", placed,
        " modl=", with_modl, " bsa_hit=", streamed);
    return root;
}

godot::Node3D* GodowindRuntime::load_terrain(int grid_x, int grid_y, godot::Node3D* parent) {
    if (!m_world_loaded) { m_last_error = "No plugin loaded"; return nullptr; }
    const auto* land = find_land(grid_x, grid_y);
    if (!land) { m_last_error = "LAND not found: " + std::to_string(grid_x) + "_" + std::to_string(grid_y); return nullptr; }

    std::vector<float> heights = land->heightmap;
    if (heights.empty() && !land->heights.empty()) {
        if (!sunder::terrain::TerrainProcessor::decompress_vhgt(land->heights, land->height_offset, heights)) {
            m_last_error = "Failed to decode VHGT for LAND " + land->grid_key(); return nullptr;
        }
    }
    // LAND records without VHGT are valid in practice (notably ocean-floor
    // and partially authored cells). Keep the cell renderable instead of
    // dropping it; the canonical Morrowind terrain fallback is a flat floor.
    if (heights.empty() && !land->has_heights) heights.assign(65u * 65u, -512.0f);
    if (heights.size() != 65u * 65u) { m_last_error = "LAND has invalid 65x65 heightmap: " + land->grid_key(); return nullptr; }

    auto* root = memnew(godot::Node3D);
    root->set_name(std_to_gd("Terrain_" + land->grid_key()));
    root->set_meta("kagrenac_grid_x", grid_x);
    root->set_meta("kagrenac_grid_y", grid_y);

    godot::PackedVector3Array vertices;
    vertices.resize(65 * 65);
    for (int z = 0; z < 65; ++z) for (int x = 0; x < 65; ++x) {
        const int i = z * 65 + x;
        // Morrowind Z-up / Godot Y-up; preserve world X and invert the old Y axis.
        const float wx = (grid_x * sunder::tes3_cell_size + x * sunder::tes3_land_step) * sunder::tes3_to_godot;
        const float wz = -(grid_y * sunder::tes3_cell_size + z * sunder::tes3_land_step) * sunder::tes3_to_godot;
        vertices.set(i, godot::Vector3(wx, heights[i] * sunder::tes3_to_godot, wz));
    }
    godot::PackedInt32Array indices;
    indices.resize(64 * 64 * 6);
    int at = 0;
    for (int z = 0; z < 64; ++z) for (int x = 0; x < 64; ++x) {
        const int i = z * 65 + x, n = i + 65;
        indices.set(at++, i); indices.set(at++, n); indices.set(at++, i + 1);
        indices.set(at++, i + 1); indices.set(at++, n); indices.set(at++, n + 1);
    }
    // Build one surface per LTEX used by this LAND tile. This keeps terrain
    // tiled while preserving Bethesda's per-cell texture assignment; no atlas
    // or giant combined mesh is required.
    std::map<int32_t, godot::PackedInt32Array> indices_by_ltex;
    if (land->texture_indices.size() == 16u * 16u) {
        for (int z = 0; z < 64; ++z) for (int x = 0; x < 64; ++x) {
            const size_t ti = static_cast<size_t>((z / 4) * 16 + (x / 4));
            const int32_t ltex = static_cast<int32_t>(land->texture_indices[ti]);
            auto& out = indices_by_ltex[ltex];
            const int i = z * 65 + x, n = i + 65;
            out.append(i); out.append(n); out.append(i + 1);
            out.append(i + 1); out.append(n); out.append(n + 1);
        }
    } else {
        auto& out = indices_by_ltex[-1];
        for (int z = 0; z < 64; ++z) for (int x = 0; x < 64; ++x) {
            const int i = z * 65 + x, n = i + 65;
            out.append(i); out.append(n); out.append(i + 1);
            out.append(i + 1); out.append(n); out.append(n + 1);
        }
    }

    godot::Ref<godot::ArrayMesh> mesh; mesh.instantiate();
    for (const auto& [ltex_index, tile_indices] : indices_by_ltex) {
        godot::Array arrays; arrays.resize(godot::Mesh::ARRAY_MAX);
        arrays[godot::Mesh::ARRAY_VERTEX] = vertices;
        arrays[godot::Mesh::ARRAY_INDEX] = tile_indices;
        const int surface = mesh->get_surface_count();
        mesh->add_surface_from_arrays(godot::Mesh::PRIMITIVE_TRIANGLES, arrays);

        if (ltex_index >= 0 && static_cast<size_t>(ltex_index) < m_world.ltex.size()) {
            const auto& ltex = m_world.ltex[static_cast<size_t>(ltex_index)];
            if (!ltex.texture_path.empty()) {
                auto stream = open_asset_stream(ltex.texture_path);
                if (stream && stream->good()) {
                    const auto bytes = stream->read_all();
                    godot::PackedByteArray packed;
                    packed.resize(static_cast<int64_t>(bytes.size()));
                    if (!bytes.empty()) std::memcpy(packed.ptrw(), bytes.data(), bytes.size());
                    godot::Ref<godot::Image> image;
                    std::string tex = lower_copy(ltex.texture_path);
                    godot::Error result = godot::ERR_FILE_UNRECOGNIZED;
                    if (tex.ends_with(".dds")) {
                        int width = 0, height = 0;
                        [[maybe_unused]] int channels = 0;
                        std::vector<uint8_t> rgba;
                        if (sunder::decode_dds(bytes, width, height, channels, rgba)) {
                            packed.resize(static_cast<int64_t>(rgba.size()));
                            std::memcpy(packed.ptrw(), rgba.data(), rgba.size());
                            image = godot::Image::create_from_data(
                                width, height, false, godot::Image::FORMAT_RGBA8, packed);
                            if (image.is_valid()) result = godot::OK;
                        }
                    } else {
                        image.instantiate();
                        if (tex.ends_with(".tga")) result = image->load_tga_from_buffer(packed);
                        else if (tex.ends_with(".png")) result = image->load_png_from_buffer(packed);
                        else if (tex.ends_with(".jpg") || tex.ends_with(".jpeg")) result = image->load_jpg_from_buffer(packed);
                    }
                    if (result == godot::OK) {
                        godot::Ref<godot::ImageTexture> texture = godot::ImageTexture::create_from_image(image);
                        if (texture.is_valid()) {
                            godot::Ref<godot::StandardMaterial3D> material; material.instantiate();
                            material->set_texture(godot::BaseMaterial3D::TEXTURE_ALBEDO, texture);
                            mesh->surface_set_material(surface, material);
                        }
                    }
                }
            }
        }
    }

    auto* mi = memnew(godot::MeshInstance3D);
    mi->set_name("LAND"); mi->set_mesh(mesh);
    root->add_child(mi);

    auto* body = memnew(godot::StaticBody3D);
    body->set_name("TerrainCollision");
    auto* shape_node = memnew(godot::CollisionShape3D);
    godot::Ref<godot::ConcavePolygonShape3D> shape; shape.instantiate();
    shape->set_faces(mesh->get_faces());
    shape_node->set_shape(shape); body->add_child(shape_node); root->add_child(body);

    if (!parent) parent = this;
    parent->add_child(root);
    return root;
}

void GodowindRuntime::unload_cells() {
    for (auto* root : m_loaded_roots) {
        if (!root) continue;
        godot::Node* parent = root->get_parent();
        if (parent) parent->remove_child(root);
        root->queue_free();
    }
    m_loaded_roots.clear();

    // Backward-compatible cleanup for callers that loaded cells directly under
    // the runtime before loaded-root tracking was introduced.
    std::vector<godot::Node*> legacy;
    for (int i = 0; i < get_child_count(); ++i) {
        godot::Node* c = get_child(i);
        if (c && godot::String(c->get_name()).begins_with("Cell_")) legacy.push_back(c);
    }
    for (auto* c : legacy) { remove_child(c); c->queue_free(); }
}

bool GodowindRuntime::is_ready() const {
    return m_world_loaded && !m_data_files.empty();
}

godot::String GodowindRuntime::get_last_error() const {
    return std_to_gd(m_last_error);
}

godot::String GodowindRuntime::get_status() const {
    std::string s = "data_files=";
    s += m_data_files.empty() ? "(none)" : m_data_files;
    s += " plugin=";
    s += m_plugin_path.empty() ? "(none)" : fs::path(m_plugin_path).filename().string();
    s += " bsa_mounts=" + std::to_string(m_bsas.size());
    s += " cells=" + std::to_string(m_world.cells.size());
    s += " statics=" + std::to_string(m_world.statics.size());
    return std_to_gd(s);
}

int GodowindRuntime::get_cell_count() const {
    return static_cast<int>(m_world.cells.size());
}

int GodowindRuntime::get_static_count() const {
    return static_cast<int>(m_world.statics.size());
}

} // namespace godowind
