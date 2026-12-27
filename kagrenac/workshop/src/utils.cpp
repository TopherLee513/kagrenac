/**
 * @file kagrenac/workshop/src/utils.cpp
 * @brief utils.
 */

// kagrenac/workshop/src/utils.cpp
#include <vivec/utils.hpp>

#include <keening/esm_reader.hpp>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <iostream>

namespace fs = std::filesystem;

namespace vivec {

// ─── ANSI Colors ──────────────────────────────────────────────────────────

const char* ANSI_RESET = "\033[0m";
const char* ANSI_MASTER = "\033[1;36m";
const char* ANSI_PLUGIN = "\033[1;33m";
const char* ANSI_OK = "\033[32m";
const char* ANSI_WARN = "\033[33m";

// ─── Settings ─────────────────────────────────────────────────────────────

static std::string strip_quotes(const std::string& s) {
    if (s.size() >= 2) {
        if ((s.front() == '"' && s.back() == '"') ||
            (s.front() == '\'' && s.back() == '\'')) {
            return s.substr(1, s.size() - 2);
        }
    }
    return s;
}

void SimpleSettings::load() {
    std::ifstream file("vivec_settings.json");
    if (!file.is_open()) {
        initialized = false;
        return;
    }
    
    nlohmann::json j;
    try {
        file >> j;
        
        if (j.contains("data_files_path")) {
            data_files_path = strip_quotes(j["data_files_path"].get<std::string>());
        }
        if (j.contains("working_plugin")) {
            working_plugin = strip_quotes(j["working_plugin"].get<std::string>());
        }
        if (j.contains("export_path")) {
            export_path = strip_quotes(j["export_path"].get<std::string>());
        }
        if (j.contains("godot_project_path")) {
            godot_project_path = strip_quotes(j["godot_project_path"].get<std::string>());
            // Drop legacy paths that pointed at the Vivec source tree.
            if (is_forbidden_godot_project_path(godot_project_path))
                godot_project_path.clear();
        }
        if (j.contains("game_id")) {
            game_id = strip_quotes(j["game_id"].get<std::string>());
        }
        if (j.contains("enable_tracking")) {
            enable_tracking = j["enable_tracking"].get<bool>();
        }
        if (j.contains("enable_manifests")) {
            enable_manifests = j["enable_manifests"].get<bool>();
        }
        if (j.contains("enable_auditing")) {
            enable_auditing = j["enable_auditing"].get<bool>();
        }
        if (j.contains("verbose")) {
            verbose = j["verbose"].get<bool>();
        }
        if (working_plugin.empty() && !data_files_path.empty()) {
            const fs::path base_plugin = find_morrowind_plugin(data_files_path);
            if (!base_plugin.empty()) working_plugin = base_plugin.filename().string();
        }
        initialized = true;
    } catch (...) {
        initialized = false;
    }
}

void SimpleSettings::save() {
    nlohmann::json j;
    j["data_files_path"] = data_files_path;
    j["working_plugin"] = working_plugin;
    j["export_path"] = export_path;
    j["godot_project_path"] = godot_project_path;
    j["game_id"] = game_id;
    j["initialized"] = initialized;
    j["enable_tracking"] = enable_tracking;
    j["enable_manifests"] = enable_manifests;
    j["enable_auditing"] = enable_auditing;
    j["verbose"] = verbose;
    
    std::ofstream file("vivec_settings.json");
    if (!file.is_open()) {
        file.open("vivec_settings.json", std::ios::out | std::ios::trunc);
        if (!file.is_open()) {
            std::cerr << "Warning: Could not save settings to vivec_settings.json\n";
            return;
        }
    }
    file << j.dump(2) << "\n";
    file.close();
}

SimpleSettings& get_settings() {
    static SimpleSettings settings;
    return settings;
}

// ─── Plugin Utilities ─────────────────────────────────────────────────────

std::vector<PluginEntry> scan_plugins(const fs::path& data_files) {
    std::vector<PluginEntry> out;
    std::error_code ec;
    if (!fs::is_directory(data_files, ec))
        return out;
    for (auto it = fs::directory_iterator(data_files, ec); it != fs::directory_iterator(); ++it) {
        if (!it->is_regular_file(ec)) continue;
        std::string ext = it->path().extension().string();
        for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (ext != ".esm" && ext != ".esp" && ext != ".omwaddon") continue;
        PluginEntry e;
        e.filename = it->path().filename().string();
        e.stem = it->path().stem().string();
        e.is_master = (ext == ".esm");
        fs::path bsa = data_files / (e.stem + ".bsa");
        e.has_bsa = fs::is_regular_file(bsa, ec);
        out.push_back(std::move(e));
    }
    // Vanilla base masters first: Morrowind → Tribunal → Bloodmoon, then other
    // ESMs (alpha), then ESPs (alpha). Case-insensitive filename match.
    auto lower = [](std::string s) {
        for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return s;
    };
    auto rank = [&](const PluginEntry& e) -> int {
        const std::string f = lower(e.filename);
        if (f == "morrowind.esm") return 0;
        if (f == "tribunal.esm") return 1;
        if (f == "bloodmoon.esm") return 2;
        if (e.is_master) return 50;
        return 100;
    };
    std::sort(out.begin(), out.end(), [&](const PluginEntry& a, const PluginEntry& b) {
        const int ra = rank(a), rb = rank(b);
        if (ra != rb) return ra < rb;
        return lower(a.filename) < lower(b.filename);
    });
    return out;
}

fs::path find_morrowind_plugin(const fs::path& data_files) {
    std::error_code ec;
    for (const auto& entry : fs::directory_iterator(data_files, ec)) {
        if (ec) break;
        if (!entry.is_regular_file(ec)) continue;
        std::string name = entry.path().filename().string();
        for (char& c : name) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (name == "morrowind.esm") return entry.path();
    }
    return {};
}

void print_plugin_table(const std::vector<PluginEntry>& plugins) {
    const bool col = color_enabled();
    std::cout << "=======================\n"
              << "|  Plugins installed  |\n"
              << "=======================\n";
    int i = 1;
    for (const auto& p : plugins) {
        const char* c = col ? (p.is_master ? ANSI_MASTER : ANSI_PLUGIN) : "";
        const char* r = col ? ANSI_RESET : "";
        std::cout << "  " << i << ". " << c << p.stem << r
                  << " - [" << (p.is_master ? "M" : "P") << "]";
        if (p.has_bsa)
            std::cout << (col ? ANSI_OK : "") << "[.bsa]" << (col ? ANSI_RESET : "");
        std::cout << "\n";
        ++i;
    }
    std::cout << "=======================\n";
}

std::string find_matching_bsa(const fs::path& data_files, const std::string& plugin_filename) {
    fs::path stem = fs::path(plugin_filename).stem();
    fs::path bsa = data_files / (stem.string() + ".bsa");
    std::error_code ec;
    if (fs::is_regular_file(bsa, ec))
        return bsa.filename().string();
    return {};
}

bool color_enabled() {
    const char* n = std::getenv("NO_COLOR");
    if (n && n[0] != '\0') return false;
    return true;
}

fs::path resolve_plugin(const std::string& arg) {
    std::string clean_arg = strip_quotes(arg);
    
    std::error_code ec;
    fs::path abs = fs::absolute(clean_arg, ec);
    if (!ec && fs::is_regular_file(abs, ec))
        return abs;
    
    fs::path cwd = fs::current_path();
    fs::path candidate = cwd / clean_arg;
    if (fs::is_regular_file(candidate, ec))
        return candidate;
    
    auto& settings = get_settings();
    settings.load();
    if (!settings.data_files_path.empty()) {
        candidate = fs::path(settings.data_files_path) / clean_arg;
        if (fs::is_regular_file(candidate, ec))
            return candidate;
        if (clean_arg.find('.') == std::string::npos) {
            candidate = fs::path(settings.data_files_path) / (clean_arg + ".esm");
            if (fs::is_regular_file(candidate, ec))
                return candidate;
            candidate = fs::path(settings.data_files_path) / (clean_arg + ".esp");
            if (fs::is_regular_file(candidate, ec))
                return candidate;
        }
    }
    
    return {};
}


std::vector<std::string> resolve_plugin_load_order(const fs::path& plugin_path) {
    auto& settings = get_settings();
    settings.load();
    const fs::path data_root = plugin_path.parent_path().empty()
        ? fs::path(settings.data_files_path)
        : plugin_path.parent_path();

    std::vector<std::string> order;
    std::set<std::string> visiting;
    std::set<std::string> emitted;

    auto canonical_name = [](const std::string& name) {
        fs::path p(name);
        std::string n = p.filename().string();
        for (char& c : n) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return n;
    };

    std::function<void(const fs::path&)> visit = [&](const fs::path& current) {
        keening::ESMReader reader;
        if (!reader.load_header_only(current.string())) return;
        // Preserve the real plugin filename. ESMReader's display name is a
        // stem, which cannot reopen .esm/.esp dependencies from Data Files.
        const std::string current_name = current.filename().string();
        const std::string key = canonical_name(current_name);
        if (emitted.count(key)) return;
        if (!visiting.insert(key).second) return; // malformed cyclic master graph

        for (const auto& master : reader.get_hedr().masters) {
            fs::path master_path = data_root / fs::path(master.name).filename();
            std::error_code ec;
            if (!fs::is_regular_file(master_path, ec)) {
                // Case-insensitive fallback for Android/Linux installations.
                for (const auto& entry : fs::directory_iterator(data_root, ec)) {
                    if (!entry.is_regular_file(ec)) continue;
                    if (canonical_name(entry.path().filename().string()) == canonical_name(master.name)) {
                        master_path = entry.path();
                        break;
                    }
                }
            }
            if (fs::is_regular_file(master_path, ec)) visit(master_path);
        }
        visiting.erase(key);
        if (emitted.insert(key).second) order.push_back(current_name);
    };

    visit(plugin_path);
    return order;
}

fs::path resolve_bsa(const std::string& arg) {
    std::string clean_arg = strip_quotes(arg);
    
    std::error_code ec;
    fs::path abs = fs::absolute(clean_arg, ec);
    if (!ec && fs::is_regular_file(abs, ec))
        return abs;

    fs::path cwd = fs::current_path();
    fs::path candidate = cwd / clean_arg;
    if (fs::is_regular_file(candidate, ec))
        return candidate;
    
    auto& settings = get_settings();
    settings.load();
    if (!settings.data_files_path.empty()) {
        candidate = fs::path(settings.data_files_path) / clean_arg;
        if (fs::is_regular_file(candidate, ec)) return candidate;
        fs::path wanted(clean_arg);
        if (wanted.extension().empty()) wanted += ".bsa";
        const std::string key = wanted.filename().string();
        for (const auto& entry : fs::directory_iterator(settings.data_files_path, ec)) {
            if (ec) break;
            if (!entry.is_regular_file(ec)) continue;
            std::string name = entry.path().filename().string();
            std::string folded = key;
            for (char& c : name) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            for (char& c : folded) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (name == folded) return entry.path();
        }
    }
    
    return {};
}

fs::path default_bsa(const std::string& optional_name) {
    auto& settings = get_settings();
    settings.load();

    if (!optional_name.empty()) {
        fs::path p = resolve_bsa(optional_name);
        if (!p.empty()) return p;
        return {};
    }

    // The active plugin owns the implicit archive. Resolve its own archive,
    // then declared master archives, before the vanilla base-game fallback.
    if (!settings.working_plugin.empty() && !settings.data_files_path.empty()) {
        fs::path plugin = fs::path(settings.data_files_path) / settings.working_plugin;
        std::string matched = get_matching_bsa_path(plugin);
        if (!matched.empty()) return fs::path(matched);
        return {};
    }

    // Fallbacks under data_files_path
    if (!settings.data_files_path.empty()) {
        std::error_code ec;
        for (const char* name : {"Morrowind.bsa", "Tribunal.bsa", "Bloodmoon.bsa"}) {
            std::string wanted = name;
            for (char& c : wanted) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            for (const auto& entry : fs::directory_iterator(settings.data_files_path, ec)) {
                if (ec) break;
                if (!entry.is_regular_file(ec)) continue;
                std::string filename = entry.path().filename().string();
                for (char& c : filename) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                if (filename == wanted) return entry.path();
            }
        }
    }
    return {};
}

fs::path join_path_args(const std::vector<std::string>& args, size_t start,
                        size_t& consumed, bool must_exist) {
    consumed = 0;
    if (start >= args.size()) return {};

    std::string joined;
    fs::path last_hit;
    size_t last_n = 0;
    std::error_code ec;

    for (size_t i = start; i < args.size(); ++i) {
        if (i > start) joined.push_back(' ');
        joined += args[i];
        fs::path candidate = resolve_bsa(joined);
        if (candidate.empty())
            candidate = fs::path(joined);
        if (fs::is_regular_file(candidate, ec)) {
            last_hit = candidate;
            last_n = i - start + 1;
            std::string ext = candidate.extension().string();
            for (char& c : ext)
                c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (ext == ".bsa" || ext == ".esm" || ext == ".esp" || ext == ".nif") {
                consumed = last_n;
                return last_hit;
            }
        }
    }
    if (!last_hit.empty()) {
        consumed = last_n;
        return last_hit;
    }
    if (!must_exist && !joined.empty()) {
        consumed = args.size() - start;
        return fs::path(joined);
    }
    consumed = 0;
    return {};
}

fs::path default_plugin() {
    auto& settings = get_settings();
    settings.load();
    if (settings.data_files_path.empty()) return {};
    if (settings.working_plugin.empty()) {
        const fs::path base = find_morrowind_plugin(settings.data_files_path);
        if (base.empty()) return {};
        settings.working_plugin = base.filename().string();
    }
    return fs::path(settings.data_files_path) / settings.working_plugin;
}

fs::path require_working_plugin(std::string* err) {
    auto& settings = get_settings();
    settings.load();
    fs::path p = default_plugin();
    if (p.empty() || !fs::exists(p)) {
        if (err)
            *err = "No working plugin. Run: vivec use <N|name>   or pass a plugin path.";
        return {};
    }
    return p;
}

fs::path require_working_bsa(std::string* err) {
    fs::path plugin = require_working_plugin(err);
    if (plugin.empty())
        return {};
    std::string bsa = get_matching_bsa_path(plugin);
    if (bsa.empty()) {
        if (err)
            *err = "No matching .bsa for " + plugin.filename().string() + " in Data Files.";
        return {};
    }
    return fs::path(bsa);
}

std::string get_matching_bsa_path(const fs::path& plugin) {
    auto& settings = get_settings();
    settings.load();
    fs::path data_root = plugin.parent_path();
    if (data_root.empty()) data_root = settings.data_files_path;
    fs::path plugin_path = plugin;
    if (plugin_path.parent_path().empty()) plugin_path = data_root / plugin_path;

    auto find_archive = [&](const std::string& requested) -> fs::path {
        if (requested.empty()) return {};
        std::string wanted = requested;
        for (char& c : wanted) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        std::error_code ec;
        for (const auto& entry : fs::directory_iterator(data_root, ec)) {
            if (ec) break;
            if (!entry.is_regular_file(ec)) continue;
            std::string name = entry.path().filename().string();
            for (char& c : name) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (name == wanted) return entry.path();
        }
        return {};
    };

    const std::string own_archive = plugin_path.stem().string() + ".bsa";
    fs::path archive = find_archive(own_archive);
    if (!archive.empty()) return archive.string();

    // TES3 MAST entries identify the plugin's declared dependency archives.
    keening::ESMReader reader;
    if (fs::is_regular_file(plugin_path) && reader.load_header_only(plugin_path.string())) {
        for (const auto& master : reader.get_hedr().masters) {
            fs::path master_archive(master.name);
            master_archive.replace_extension(".bsa");
            archive = find_archive(master_archive.filename().string());
            if (!archive.empty()) return archive.string();
        }
    }
    return "";
}

int open_plugin_header(const fs::path& plugin) {
    if (!fs::exists(plugin)) {
        std::cerr << "Plugin not found: " << plugin << "\n";
        return 1;
    }
    
    auto& settings = get_settings();
    settings.load();
    settings.working_plugin = plugin.filename().string();
    settings.data_files_path = plugin.parent_path().string();
    settings.initialized = true;
    settings.save();
    
    keening::ESMReader reader;
    if (!reader.load_header_only(plugin.string())) {
        std::cerr << "Error: " << reader.last_error() << "\n";
        return 1;
    }
    
    reader.print_info();
    return 0;
}

// ─── Path Helpers ─────────────────────────────────────────────────────────

std::string get_data_files_root(const std::string& game_id) {
    auto& settings = get_settings();
    settings.load();
    std::string base = settings.export_path.empty() ? "./data_files" : settings.export_path;
    return (fs::path(base) / game_id).string();
}

std::string get_plugin_root(const std::string& game_id, const std::string& plugin_filename) {
    std::string filename = plugin_filename;
    std::string lower_name = filename;
    for (char& c : lower_name) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (!lower_name.ends_with(".esm") && !lower_name.ends_with(".esp") &&
        !lower_name.ends_with(".omwaddon")) {
        filename += ".esm";
    }
    return (fs::path(get_data_files_root(game_id)) / filename).string();
}

std::string get_plugin_json_dir(const std::string& game_id, const std::string& plugin_filename) {
    return (fs::path(get_plugin_root(game_id, plugin_filename)) / "json").string();
}

std::string get_plugin_data_dir(const std::string& game_id, const std::string& plugin_filename) {
    return (fs::path(get_plugin_root(game_id, plugin_filename)) / "data").string();
}

std::string get_plugin_terrain_dir(const std::string& game_id, const std::string& plugin_filename) {
    return (fs::path(get_plugin_root(game_id, plugin_filename)) / "terrain").string();
}

std::string get_plugin_assets_dir(const std::string& game_id, const std::string& plugin_filename, const std::string& subdir) {
    fs::path path = fs::path(get_plugin_root(game_id, plugin_filename)) / "assets";
    if (!subdir.empty()) {
        path /= subdir;
    }
    return path.string();
}

std::string get_plugin_manifest_path(const std::string& game_id, const std::string& plugin_filename) {
    return (fs::path(get_plugin_root(game_id, plugin_filename)) / "manifest.json").string();
}

std::string get_plugin_task_path(const std::string& game_id, const std::string& plugin_filename, const std::string& task_type) {
    return (fs::path(get_plugin_root(game_id, plugin_filename)) / ("task-" + task_type + ".json")).string();
}

std::string get_plugin_tracking_dir(const std::string& game_id, const std::string& plugin_filename) {
    return (fs::path(get_plugin_root(game_id, plugin_filename)) / "tracking").string();
}

std::string get_plugin_audit_dir(const std::string& game_id, const std::string& plugin_filename) {
    return (fs::path(get_plugin_root(game_id, plugin_filename)) / "audit").string();
}

std::string get_bsa_root(const std::string& game_id, const std::string& bsa_filename) {
    std::string filename = bsa_filename;
    if (filename.find(".bsa") == std::string::npos) {
        filename += ".bsa";
    }
    return (fs::path(get_data_files_root(game_id)) / filename).string();
}

std::string get_bsa_asset_dir(const std::string& game_id, const std::string& bsa_filename, const std::string& asset_type) {
    return (fs::path(get_bsa_root(game_id, bsa_filename)) / asset_type).string();
}

std::string get_bsa_terrain_tex_dir(const std::string& game_id, const std::string& bsa_filename) {
    return get_bsa_asset_dir(game_id, bsa_filename, "terrain");
}

std::string get_loose_asset_dir(const std::string& game_id, const std::string& bucket) {
    return (fs::path(get_data_files_root(game_id)) / bucket).string();
}

std::string get_bsa_asset_path(const std::string& game_id, const std::string& bsa_filename, const std::string& bsa_internal_path) {
    std::string path = bsa_internal_path;
    std::replace(path.begin(), path.end(), '\\', '/');
    
    fs::path internal = fs::path(path);
    std::string ext = internal.extension().string();
    std::string stem = internal.stem().string();
    
    std::string out_ext = ext;
    if (ext == ".dds" || ext == ".tga" || ext == ".bmp") {
        out_ext = ".png";
    } else if (ext == ".bik") {
        out_ext = ".ogv";
    } else if (ext == ".nif") {
        out_ext = ".gltf";
    }
    
    fs::path out_path = fs::path(get_bsa_root(game_id, bsa_filename)) / internal.parent_path() / (stem + out_ext);
    return out_path.string();
}

std::string get_bsa_manifest_path(const std::string& game_id, const std::string& bsa_filename) {
    return (fs::path(get_bsa_root(game_id, bsa_filename)) / "manifest.json").string();
}

// ─── Legacy Wrappers ──────────────────────────────────────────────────────

std::string get_plugin_name(const fs::path& plugin_path) {
    return plugin_path.stem().string();
}

std::string detect_game_id(const fs::path& plugin_path) {
    // The plugin header is authoritative. Workspace game_id is only a fallback
    // for commands that do not have a plugin to inspect.
    keening::ESMReader reader;
    if (!plugin_path.empty() && reader.load_header_only(plugin_path.string())) {
        const std::string detected = keening::game_id_to_string(reader.game_id());
        if (detected != "unknown") return detected;
    }
    auto& settings = get_settings();
    settings.load();
    return settings.game_id.empty() ? "tes3" : settings.game_id;
}

std::string get_export_path(const std::string& subdir) {
    auto& settings = get_settings();
    settings.load();
    std::string base = settings.export_path.empty() ? "./data_files" : settings.export_path;
    if (!subdir.empty())
        return (fs::path(base) / subdir).string();
    return base;
}

std::string plugin_root(const std::string& game_id, const std::string& plugin_stem) {
    return get_plugin_root(game_id, plugin_stem);
}

std::string plugin_json_dir(const std::string& game_id, const std::string& plugin_stem) {
    return get_plugin_json_dir(game_id, plugin_stem);
}

std::string plugin_data_dir(const std::string& game_id, const std::string& plugin_stem) {
    return get_plugin_data_dir(game_id, plugin_stem);
}

std::string plugin_assets_dir(const std::string& game_id, const std::string& plugin_stem, const std::string& subdir) {
    return get_plugin_assets_dir(game_id, plugin_stem, subdir);
}

std::string plugin_terrain_dir(const std::string& game_id, const std::string& plugin_stem) {
    return get_plugin_terrain_dir(game_id, plugin_stem);
}

std::string get_json_path(const std::string& game_id, const std::string& plugin_name, const std::string& subdir) {
    fs::path path = fs::path(get_plugin_json_dir(game_id, plugin_name));
    if (!subdir.empty()) path /= subdir;
    return path.string();
}

std::string get_data_path(const std::string& game_id, const std::string& plugin_name, const std::string& subdir) {
    fs::path path = fs::path(get_plugin_data_dir(game_id, plugin_name));
    if (!subdir.empty()) path /= subdir;
    return path.string();
}

std::string get_assets_path(const std::string& game_id, const std::string& plugin_or_bucket, const std::string& subdir) {
    if (plugin_or_bucket.find(".esm") != std::string::npos ||
        plugin_or_bucket.find(".esp") != std::string::npos ||
        plugin_or_bucket.find(".omwaddon") != std::string::npos) {
        return get_plugin_assets_dir(game_id, plugin_or_bucket, subdir);
    }
    if (plugin_or_bucket.find(".bsa") != std::string::npos) {
        return get_bsa_asset_dir(game_id, plugin_or_bucket, subdir.empty() ? "textures" : subdir);
    }
    fs::path p = fs::path(get_loose_asset_dir(game_id, plugin_or_bucket));
    if (!subdir.empty()) p /= subdir;
    return p.string();
}

std::string get_terrain_path(const std::string& game_id, const std::string& plugin_name, const std::string& subdir) {
    fs::path path = fs::path(get_plugin_terrain_dir(game_id, plugin_name));
    if (!subdir.empty()) path /= subdir;
    return path.string();
}

bool is_plugin_asset_path(const std::string& path) {
    return path.find("/assets/") != std::string::npos && 
           (path.find(".esm/") != std::string::npos || 
            path.find(".esp/") != std::string::npos);
}

bool is_bsa_asset_path(const std::string& path) {
    return path.find(".bsa/") != std::string::npos;
}

// ─── Feature Toggles ──────────────────────────────────────────────────────

bool is_verbose() {
    auto& settings = get_settings();
    settings.load();
    return settings.verbose;
}

bool is_tracking_enabled() {
    auto& settings = get_settings();
    settings.load();
    return settings.enable_tracking;
}

bool is_manifests_enabled() {
    auto& settings = get_settings();
    settings.load();
    return settings.enable_manifests;
}

bool is_auditing_enabled() {
    auto& settings = get_settings();
    settings.load();
    return settings.enable_auditing;
}

// ─── Toggle Commands ──────────────────────────────────────────────────────

int cmd_tracking_on() {
    auto& settings = get_settings();
    settings.load();
    settings.enable_tracking = true;
    settings.save();
    std::cout << "✓ Tracking ENABLED\n";
    return 0;
}

int cmd_tracking_off() {
    auto& settings = get_settings();
    settings.load();
    settings.enable_tracking = false;
    settings.save();
    std::cout << "✗ Tracking DISABLED\n";
    return 0;
}

int cmd_manifest_on() {
    auto& settings = get_settings();
    settings.load();
    settings.enable_manifests = true;
    settings.save();
    std::cout << "✓ Manifests ENABLED\n";
    return 0;
}

int cmd_manifest_off() {
    auto& settings = get_settings();
    settings.load();
    settings.enable_manifests = false;
    settings.save();
    std::cout << "✗ Manifests DISABLED\n";
    return 0;
}

int cmd_audit_on() {
    auto& settings = get_settings();
    settings.load();
    settings.enable_auditing = true;
    settings.save();
    std::cout << "✓ Auditing ENABLED\n";
    return 0;
}

int cmd_audit_off() {
    auto& settings = get_settings();
    settings.load();
    settings.enable_auditing = false;
    settings.save();
    std::cout << "✗ Auditing DISABLED\n";
    return 0;
}

int cmd_verbose_on() {
    auto& settings = get_settings();
    settings.load();
    settings.verbose = true;
    settings.save();
    std::cout << "✓ Verbose mode ENABLED\n";
    return 0;
}

int cmd_verbose_off() {
    auto& settings = get_settings();
    settings.load();
    settings.verbose = false;
    settings.save();
    std::cout << "✗ Verbose mode DISABLED\n";
    return 0;
}

int cmd_show_settings() {
    auto& settings = get_settings();
    settings.load();
    
    std::cout << "=== Vivec Settings ===\n";
    std::cout << "data_files_path:  " << (settings.data_files_path.empty() ? "(not set)" : settings.data_files_path) << "\n";
    std::cout << "working_plugin:   " << (settings.working_plugin.empty() ? "(not set)" : settings.working_plugin) << "\n";
    std::cout << "output_data_files: " << (settings.export_path.empty() ? "./data_files (default)" : settings.export_path) << "\n";
    std::cout << "game_id:          " << settings.game_id << "\n";
    std::cout << "initialized:      " << (settings.initialized ? "yes" : "no") << "\n";
    std::cout << "\n--- Features ---\n";
    std::cout << "tracking:         " << (settings.enable_tracking ? "ON ✓" : "OFF ✗") << "\n";
    std::cout << "manifests:        " << (settings.enable_manifests ? "ON ✓" : "OFF ✗") << "\n";
    std::cout << "auditing:         " << (settings.enable_auditing ? "ON ✓" : "OFF ✗") << "\n";
    std::cout << "verbose:          " << (settings.verbose ? "ON ✓" : "OFF ✗") << "\n";
    return 0;
}


std::string default_godot_project_path() {
    return fs::absolute(kDefaultGodotProjectDir).string();
}

bool is_forbidden_godot_project_path(const std::string& path) {
    if (path.empty()) return false;
    std::error_code ec;
    fs::path p = fs::weakly_canonical(fs::absolute(path), ec);
    if (ec) p = fs::absolute(path);
    // Restrict only Kagrenac's own source directories. A user's separate
    // Godowind Godot project may legitimately have the same folder name.
#ifdef KAGRENAC_SOURCE_ROOT
    fs::path source_root = fs::weakly_canonical(fs::path(KAGRENAC_SOURCE_ROOT), ec);
#else
    fs::path source_root = fs::weakly_canonical(
        fs::absolute(fs::path(__FILE__)).parent_path().parent_path().parent_path(), ec);
#endif
    if (ec) {
#ifdef KAGRENAC_SOURCE_ROOT
        source_root = fs::path(KAGRENAC_SOURCE_ROOT);
#else
        source_root = fs::absolute(fs::path(__FILE__)).parent_path().parent_path().parent_path();
#endif
    }
    if (p == source_root) return true;
    static const char* banned[] = {
        "kagrenac", "vivec", "keening", "sunder", "wraithguard", "godowind",
        "tests", "third_party", "cmake", "_docs", "include", "src"
    };
    for (const char* b : banned) {
        const fs::path forbidden = source_root / b;
        const fs::path relative = p.lexically_relative(forbidden);
        if (!relative.empty() && *relative.begin() != "..") return true;
    }
    // Also reject a repository root if the installed binary cannot resolve its
    // configured source root (for example, a copied build without its path).
    if (fs::is_directory(p / "kagrenac" / "workshop" / "src", ec) &&
        fs::is_regular_file(p / "CMakeLists.txt", ec))
        return true;
    if (fs::is_regular_file(p / "commands_pipeline.cpp", ec) ||
        fs::is_regular_file(p / "tui.cpp", ec))
        return true;
    return false;
}

std::string resolve_godot_project_path(const std::string& requested) {
    std::string path = requested;
    if (path.empty())
        path = default_godot_project_path();
    else
        path = fs::absolute(path).string();
    if (is_forbidden_godot_project_path(path)) {
        const std::string safe = default_godot_project_path();
        std::cerr << "Refusing Godot project path inside Kagrenac source tree:\n  "
                  << path << "\nUsing instead:\n  " << safe << "\n";
        return safe;
    }
    return path;
}

} // namespace vivec
