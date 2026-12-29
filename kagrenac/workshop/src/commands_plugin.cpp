/**
 * @file commands_plugin.cpp
 * @brief Vivec CLI commands for ESM/ESP inspection and export (Keening-backed).
 *
 * Workspace-aware: when `vivec use <plugin>` has set working_plugin, commands
 * that take an optional plugin argument default to that plugin. Export paths
 * default under the selected data_files output folder.
 *
 * High-level exports:
 *   - plugin-json  → typed JSON lists; spatial LAND data stays in compact binary files
 *   - plugin-godot → Godot .tres sketches (one file per record group)
 *
 * @note Exports start from lossless ESMRecord streams so no record type is
 *       dropped at the dump/export layer.
 */

#include <vivec/commands.hpp>
#include <vivec/utils.hpp>

#include <keening/esm_reader.hpp>
#include <keening/game_reader.hpp>
#include <keening/manipulator.hpp>
#include <keening/plugin.hpp>
#include <keening/record_serializer.hpp>
#include <keening/tes3/record_parser.hpp>
#include <keening/tes3/world_data.hpp>
#include <keening/tes4/record_parser.hpp>
#include <keening/tes4/records.hpp>
#include <keening/text_exporter.hpp>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <set>
#include <vector>
#include <iomanip>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using json = nlohmann::json;

namespace vivec {
namespace {

std::string type_filename(std::string t) {
    for (char& c : t) {
        if (c == '/' || c == '\\' || c == ' ') c = '_';
        else c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    }
    return t.empty() ? "UNKNOWN" : t;
}

std::string upper_copy(std::string s) {
    for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return s;
}

bool tes4_typed_count(const std::string& type, const keening::tes4::WorldData& world,
                      size_t& count) {
#define KAGRENAC_TES4_TYPED_COUNT(code, member) \
    if (type == code) { count = world.member.size(); return true; }
    KAGRENAC_TES4_TYPED_COUNT("WRLD", worldspaces)
    KAGRENAC_TES4_TYPED_COUNT("CELL", cells)
    KAGRENAC_TES4_TYPED_COUNT("LAND", lands)
    KAGRENAC_TES4_TYPED_COUNT("REGN", regions)
    KAGRENAC_TES4_TYPED_COUNT("WTHR", weathers)
    KAGRENAC_TES4_TYPED_COUNT("CLMT", climates)
    KAGRENAC_TES4_TYPED_COUNT("WATR", waters)
    KAGRENAC_TES4_TYPED_COUNT("GRAS", grasses)
    KAGRENAC_TES4_TYPED_COUNT("TREE", trees)
    KAGRENAC_TES4_TYPED_COUNT("LTEX", ltex)
    KAGRENAC_TES4_TYPED_COUNT("STAT", statics)
    KAGRENAC_TES4_TYPED_COUNT("SCOL", static_collections)
    KAGRENAC_TES4_TYPED_COUNT("MSTT", movable_statics)
    KAGRENAC_TES4_TYPED_COUNT("FURN", furniture)
    KAGRENAC_TES4_TYPED_COUNT("CONT", containers)
    KAGRENAC_TES4_TYPED_COUNT("DOOR", doors)
    KAGRENAC_TES4_TYPED_COUNT("ACTI", activators)
    KAGRENAC_TES4_TYPED_COUNT("LIGH", lights)
    KAGRENAC_TES4_TYPED_COUNT("WEAP", weapons)
    KAGRENAC_TES4_TYPED_COUNT("AMMO", ammunition)
    KAGRENAC_TES4_TYPED_COUNT("CLOT", clothings)
    KAGRENAC_TES4_TYPED_COUNT("BOOK", books)
    KAGRENAC_TES4_TYPED_COUNT("ALCH", alchemies)
    KAGRENAC_TES4_TYPED_COUNT("INGR", ingredients)
    KAGRENAC_TES4_TYPED_COUNT("MISC", misc_items)
    KAGRENAC_TES4_TYPED_COUNT("LVLI", leveled_lists)
    KAGRENAC_TES4_TYPED_COUNT("FLST", form_lists)
    KAGRENAC_TES4_TYPED_COUNT("KEYM", key_items)
    KAGRENAC_TES4_TYPED_COUNT("NPC_", npcs)
    KAGRENAC_TES4_TYPED_COUNT("CREA", creatures)
    KAGRENAC_TES4_TYPED_COUNT("RACE", races)
    KAGRENAC_TES4_TYPED_COUNT("ARMO", armors)
    KAGRENAC_TES4_TYPED_COUNT("ARMA", armor_addons)
    KAGRENAC_TES4_TYPED_COUNT("BPTD", body_part_data)
    KAGRENAC_TES4_TYPED_COUNT("IPDS", impact_datasets)
    KAGRENAC_TES4_TYPED_COUNT("IPCT", impacts)
#undef KAGRENAC_TES4_TYPED_COUNT
    return false;
}

bool tes4_model_path_count(const std::string& type, const keening::tes4::WorldData& world,
                           size_t& with_path, size_t& total) {
    const auto count_paths = [](const auto& records, auto member) {
        return static_cast<size_t>(std::count_if(records.begin(), records.end(),
            [member](const auto& record) { return !(record.*member).empty(); }));
    };
#define KAGRENAC_TES4_MODEL_PATH_COUNT(code, collection, record_type) \
    if (type == code) { total = world.collection.size(); \
        with_path = count_paths(world.collection, &keening::tes4::record_type::model_path); return true; }
    KAGRENAC_TES4_MODEL_PATH_COUNT("STAT", statics, StaticRecord)
    KAGRENAC_TES4_MODEL_PATH_COUNT("SCOL", static_collections, StaticCollectionRecord)
    KAGRENAC_TES4_MODEL_PATH_COUNT("MSTT", movable_statics, MovableStaticRecord)
    KAGRENAC_TES4_MODEL_PATH_COUNT("FURN", furniture, FurnitureRecord)
    KAGRENAC_TES4_MODEL_PATH_COUNT("CONT", containers, ContainerRecord)
    KAGRENAC_TES4_MODEL_PATH_COUNT("DOOR", doors, DoorRecord)
    KAGRENAC_TES4_MODEL_PATH_COUNT("ACTI", activators, ActivatorRecord)
    KAGRENAC_TES4_MODEL_PATH_COUNT("LIGH", lights, LightRecord)
    KAGRENAC_TES4_MODEL_PATH_COUNT("WEAP", weapons, WeaponRecord)
    KAGRENAC_TES4_MODEL_PATH_COUNT("ARMO", armors, ArmorRecord)
    KAGRENAC_TES4_MODEL_PATH_COUNT("CLOT", clothings, ClothingRecord)
    KAGRENAC_TES4_MODEL_PATH_COUNT("BOOK", books, BookRecord)
    KAGRENAC_TES4_MODEL_PATH_COUNT("ALCH", alchemies, AlchemyRecord)
    KAGRENAC_TES4_MODEL_PATH_COUNT("INGR", ingredients, IngredientRecord)
    KAGRENAC_TES4_MODEL_PATH_COUNT("MISC", misc_items, MiscRecord)
    KAGRENAC_TES4_MODEL_PATH_COUNT("AMMO", ammunition, AmmunitionRecord)
    KAGRENAC_TES4_MODEL_PATH_COUNT("CREA", creatures, CreatureRecord)
#undef KAGRENAC_TES4_MODEL_PATH_COUNT
    return false;
}

fs::path plugin_from_args(const CommandArgs& args, size_t index, std::string* err) {
    auto& settings = get_settings();
    settings.load();

    std::string name;
    if (args.size() > index && !args[index].empty() && args[index][0] != '-') {
        name = args[index];
    } else if (!settings.working_plugin.empty()) {
        name = settings.working_plugin;
    }

    if (name.empty()) {
        if (err) {
            *err = "No plugin specified. Run: vivec use <Plugin.esm>  or pass <plugin>.";
        }
        return {};
    }

    fs::path p = resolve_plugin(name);
    if (p.empty() || !fs::is_regular_file(p)) {
        if (err) *err = "Plugin not found: " + name;
        return {};
    }
    return p;
}

fs::path plugin_export_dir(const fs::path& plugin_path) {
    auto& settings = get_settings();
    settings.load();
    // export_path is the selected output data_files directory.
    const std::string game = settings.game_id.empty() ? "tes3" : settings.game_id;
    // Prefer layout helpers when available
    std::string root = get_plugin_root(game, plugin_path.filename().string());
    if (!root.empty())
        return fs::path(root);
    fs::path base = settings.export_path.empty() ? fs::path("./data_files")
                                                 : fs::path(settings.export_path);
    return base / game / plugin_path.filename().string();
}


/** Morrowind plugin strings are often Windows-1252 / Latin-1, not UTF-8.
 *  nlohmann::json requires UTF-8 in string values or dump() throws type_error.316.
 *  Map each byte to Unicode code point (Latin-1) and emit UTF-8.
 */
std::string bytes_to_utf8_lossy(const std::string& in) {
    std::string out;
    out.reserve(in.size() * 2);
    for (unsigned char c : in) {
        if (c < 0x80) {
            // Strip most C0 controls except tab/lf/cr
            if (c < 0x20 && c != '\t' && c != '\n' && c != '\r')
                out.push_back('?');
            else
                out.push_back(static_cast<char>(c));
        } else {
            // U+0080..U+00FF as 2-byte UTF-8
            out.push_back(static_cast<char>(0xC0 | (c >> 6)));
            out.push_back(static_cast<char>(0x80 | (c & 0x3F)));
        }
    }
    return out;
}

bool looks_mostly_text(const std::string& as) {
    if (as.empty()) return false;
    size_t bad = 0;
    for (unsigned char c : as) {
        if (c == 0) return false;
        if (c < 9 || (c > 13 && c < 32)) ++bad;
    }
    return bad * 4 < as.size(); // allow a few odd bytes
}

json record_to_json(const keening::ESMRecord& rec) {
    json j;
    j["type"] = rec.type;
    j["flags"] = rec.flags;
    j["form_id"] = rec.form_id;
    json subs = json::array();
    for (const auto& sub : rec.subrecords) {
        json s;
        s["type"] = sub.type;
        s["size"] = sub.data.size();
        std::string as = sub.as_string();
        if (looks_mostly_text(as) && as.size() <= 8192) {
            // Always store UTF-8 so dump() never throws type_error.316
            s["string"] = bytes_to_utf8_lossy(as);
            s["encoding"] = "latin1-as-utf8";
        } else if (!sub.data.empty()) {
            std::ostringstream hex;
            const size_t n = std::min<size_t>(sub.data.size(), 64);
            for (size_t i = 0; i < n; ++i)
                hex << std::hex << std::setw(2) << std::setfill('0')
                    << static_cast<int>(sub.data[i]);
            if (sub.data.size() > 64) hex << "...";
            s["hex_prefix"] = hex.str();
        }
        subs.push_back(std::move(s));
    }
    j["subrecords"] = std::move(subs);
    return j;
}

fs::path resolve_working_or_arg(const CommandArgs& args, std::string* type_filter, std::string* err) {
    auto& settings = get_settings();
    settings.load();
    if (type_filter) type_filter->clear();

    if (args.size() >= 1 && !args[0].empty() && args[0][0] != '-') {
        std::string a = args[0];
        // TYPE-only when working_plugin is set and token has no extension
        if (a.find('.') == std::string::npos && a.size() <= 8 && !settings.working_plugin.empty()) {
            if (type_filter) *type_filter = upper_copy(a);
            fs::path p = resolve_plugin(settings.working_plugin);
            if (p.empty()) {
                if (err) *err = "working_plugin not found: " + settings.working_plugin;
                return {};
            }
            if (args.size() >= 2 && args[1][0] != '-' && args[1].find('.') != std::string::npos) {
                // rare: TYPE then path — ignore
            }
            return p;
        }
        fs::path p = resolve_plugin(a);
        if (p.empty() || !fs::is_regular_file(p)) {
            if (err) *err = "Plugin not found: " + a;
            return {};
        }
        if (args.size() >= 2 && args[1][0] != '-' && args[1].find('.') == std::string::npos)
            if (type_filter) *type_filter = upper_copy(args[1]);
        return p;
    }
    return plugin_from_args(args, 0, err);
}

} // namespace

int cmd_dump(const CommandArgs& args) {
    std::string err, type_filter;
    fs::path plugin = resolve_working_or_arg(args, &type_filter, &err);
    if (plugin.empty()) {
        std::cerr << (err.empty() ? "Usage: dump [plugin] [TYPE] [--json]\n" : err + "\n");
        return 1;
    }

    // If first arg was plugin and second is type
    if (type_filter.empty() && args.size() >= 2 && args[0].find('.') != std::string::npos &&
        args[1][0] != '-')
        type_filter = upper_copy(args[1]);

    bool json_output = args.has_flag("--json");

    keening::ESMReader reader;
    if (!reader.load(plugin.string())) {
        std::cerr << "Error: " << reader.last_error() << "\n";
        return 1;
    }

    if (type_filter.empty()) {
        const auto& counts = reader.get_type_counts();
        if (json_output) {
            json j = json::object();
            for (const auto& [t, c] : counts) j[t] = c;
            std::cout << j.dump(2) << "\n";
        } else {
            std::cout << "=== Record types in " << plugin.filename().string() << " ===\n";
            for (const auto& [t, c] : counts) std::cout << "  " << t << ": " << c << "\n";
        }
        return 0;
    }

    auto records = reader.records_of_type(type_filter);
    if (records.empty()) {
        // try case as stored
        records = reader.records_of_type(type_filter);
        std::cerr << "No records of type: " << type_filter << "\n";
        return 1;
    }

    if (json_output) {
        json arr = json::array();
        for (const auto* r : records) arr.push_back(record_to_json(*r));
        std::cout << arr.dump(2) << "\n";
    } else {
        for (size_t i = 0; i < records.size(); ++i) {
            const auto& rec = *records[i];
            std::cout << "[" << i << "] " << rec.type << " form_id=" << rec.form_id
                      << " flags=0x" << std::hex << rec.flags << std::dec << "\n";
            for (const auto& sub : rec.subrecords) {
                if (sub.data.size() < 64) {
                    std::string str = sub.as_string();
                    if (!str.empty() && str.find('\0') == std::string::npos)
                        std::cout << "    " << sub.type << ": " << str << "\n";
                    else
                        std::cout << "    " << sub.type << ": <" << sub.data.size() << " bytes>\n";
                } else {
                    std::cout << "    " << sub.type << ": <" << sub.data.size() << " bytes>\n";
                }
            }
        }
    }
    return 0;
}

int cmd_info(const CommandArgs& args) {
    std::string err;
    fs::path plugin = plugin_from_args(args, 0, &err);
    if (plugin.empty()) {
        std::cerr << err << "\nUsage: info [plugin]\n";
        return 1;
    }

    keening::ESMReader reader;
    if (!reader.load_header_only(plugin.string())) {
        std::cerr << "Error: " << reader.last_error() << "\n";
        return 1;
    }

    std::cout << "Plugin:  " << plugin.filename().string() << "\n";
    std::cout << "Path:    " << plugin.string() << "\n";
    std::cout << "Game:    " << keening::game_id_to_string(reader.game_id()) << "\n";
    std::cout << "Format:  " << keening::esm_format_string(reader.format()) << "\n";
    std::cout << "Name:    " << reader.get_plugin_name() << "\n";
    std::cout << "Masters:\n";
    for (const auto& m : reader.get_hedr().masters)
        std::cout << "  - " << m.name << " (" << m.size << " bytes)\n";
    return 0;
}

int cmd_convert(const CommandArgs& args) {
    auto& settings = get_settings();
    settings.load();

    std::string err;
    fs::path input;
    if (args.size() >= 1 && args[0][0] != '-') {
        input = resolve_plugin(args[0]);
        if (input.empty()) input = fs::path(args[0]);
    } else {
        input = plugin_from_args(args, 0, &err);
    }

    if (input.empty() || !fs::is_regular_file(input)) {
        std::cerr << (err.empty() ? "Usage: convert [input] [output]\n" : err + "\n");
        std::cerr << "  Defaults: working_plugin → <export>/…/<plugin>\n";
        return 1;
    }

    fs::path output;
    if (args.size() >= 2 && args[1][0] != '-')
        output = args[1];
    else
        output = plugin_export_dir(input) / input.filename();

    std::error_code ec;
    fs::create_directories(output.parent_path(), ec);
    fs::copy_file(input, output, fs::copy_options::overwrite_existing, ec);
    if (ec) {
        std::cerr << "Failed to write " << output << ": " << ec.message() << "\n";
        return 1;
    }
    std::cout << "Wrote " << output << "\n";
    return 0;
}

int cmd_plugin_json(const CommandArgs& args) {
    /**
     * Default: semantic decode via Keening RecordParser + RecordSerializer
     *          (typed fields, one file per record group).
     * --raw:    lossless ESMRecord dump (subrecord view; for debugging only).
     *
     * @usage plugin-json [plugin] [TYPE] [--raw] [--out DIR]
     */
    std::string err, type_filter;
    fs::path plugin = resolve_working_or_arg(args, &type_filter, &err);
    if (plugin.empty()) {
        std::cerr << (err.empty()
            ? "Usage: plugin-json [plugin] [TYPE] [--raw] [--out DIR]\n"
            : err + "\n");
        return 1;
    }

    const bool raw_mode = args.has_flag("--raw");
    fs::path out_dir = plugin_export_dir(plugin) / (raw_mode ? "json_raw" : "json");
    for (size_t k = 0; k + 1 < args.size(); ++k) {
        if (args[k] == "--out") out_dir = args[k + 1];
    }

    if (raw_mode) {
        // ── Lossless path (debug) ─────────────────────────────────────
        keening::ESMReader reader;
        if (!reader.load(plugin.string())) {
            std::cerr << "Error loading plugin: " << reader.last_error() << "\n";
            return 1;
        }
        std::error_code ec;
        fs::create_directories(out_dir, ec);
        std::map<std::string, json> by_type;
        size_t total = 0;
        for (const auto& rec : reader.get_records()) {
            if (!type_filter.empty() && upper_copy(rec.type) != type_filter) continue;
            // LAND contains dense height/normal/color grids. Keep it in the
            // semantic binary export instead of producing enormous JSON arrays.
            if (rec.type == "LAND") continue;
            by_type[rec.type].push_back(record_to_json(rec));
            ++total;
        }
        if (by_type.empty()) {
            std::cerr << "No records matched.\n";
            return 1;
        }
        json index;
        index["plugin"] = plugin.filename().string();
        index["mode"] = "raw";
        index["record_total"] = total;
        index["types"] = json::object();
        for (auto& [ty, arr] : by_type) {
            fs::path file = out_dir / (type_filename(ty) + ".json");
            json root{{"type", ty}, {"count", arr.size()}, {"semantic", false}, {"records", arr}};
            std::ofstream ofs(file);
            ofs << root.dump(2, ' ', true, json::error_handler_t::replace);
            index["types"][ty] = {{"count", arr.size()}, {"file", file.filename().string()}};
            std::cout << "  " << ty << " -> " << file << " (" << arr.size() << ")\n";
        }
        std::ofstream idx(out_dir / "_index.json");
        idx << index.dump(2);
        std::cout << "Index: " << (out_dir / "_index.json") << " (raw mode)\n";
        std::cout << "Records exported: " << total << "  types: " << by_type.size() << "\n";
        return 0;
    }

    // ── Semantic path (default) ───────────────────────────────────────
    keening::ESMReader reader;
    if (!reader.load(plugin.string())) {
        std::cerr << "Error loading plugin: " << reader.last_error() << "\n";
        return 1;
    }

    keening::tes3::WorldData world;
    keening::tes3::RecordParser parser;
    if (!parser.parse_all(reader, world)) {
        std::cerr << "Semantic parse failed (RecordParser::parse_all).\n";
        return 1;
    }

    std::error_code ec;
    fs::create_directories(out_dir, ec);

    std::string filter = type_filter; // e.g. CELL, STAT
    size_t total = keening::RecordSerializer::export_world_semantic_dir(
        world, out_dir.string(), filter);

    if (total == 0) {
        std::cerr << "No semantic records exported";
        if (!filter.empty()) std::cerr << " for type " << filter;
        std::cerr << ".\n"
                  << "Tip: some groups still need serializer specializations; "
                  << "use plugin-json --raw for a full lossless dump.\n";
        return 1;
    }

    json index;
    index["plugin"] = plugin.filename().string();
    index["path"] = plugin.string();
    index["mode"] = "semantic";
    index["record_total"] = total;
    std::ofstream idx(out_dir / "_index.json");
    idx << index.dump(2, ' ', true, json::error_handler_t::replace);
    std::cout << "Index: " << (out_dir / "_index.json") << " (semantic)\n";
    std::cout << "Records exported: " << total << "\n";
    return 0;
}

int cmd_plugin_text(const CommandArgs& args) {
    std::string error;
    const fs::path plugin = plugin_from_args(args, 0, &error);
    if (plugin.empty()) {
        std::cerr << (error.empty()
            ? "Usage: plugin-text [plugin] [--out DIR]\n"
            : error + "\n");
        return 1;
    }

    fs::path output_directory = plugin_export_dir(plugin) / "text";
    for (size_t i = 0; i + 1 < args.size(); ++i) {
        if (args[i] == "--out") output_directory = args[i + 1];
    }

    keening::ESMReader reader;
    if (!reader.load(plugin.string())) {
        std::cerr << "Error loading plugin: " << reader.last_error() << "\n";
        return 1;
    }
    const auto result = keening::TextExporter::export_books_and_scripts(
        reader, output_directory.string());
    for (const auto& item_error : result.errors)
        std::cerr << "Export error: " << item_error << "\n";
    std::cout << "Exported " << result.books_written << " BOOK and "
              << result.scripts_written << " SCPT text files to "
              << output_directory << "\n";
    return result.errors.empty() ? 0 : 1;
}

int cmd_plugin_godot(const CommandArgs& args) {
    /**
     * @brief Bake plugin → Godot text resources + compact binary siblings.
     *
     * Layout:
     *   godot/
     *     LAYOUT.txt, plugin.tres
     *     indexes/exterior.tres, indexes/interior.tres
     *     defs/STAT.tres, DOOR.tres, …
     *     exterior/<x>_<y>/cell.tres, refs.bin, land.bin
     *     interior/<sanitized_id>/cell.tres, refs.bin
     *
     * Binary formats (little-endian):
     *   KLND/1 — land heights (one file per exterior tile)
     *   KREF/1 — cell refs: id + pos + rot + scale + refr_index + flags
     *
     * No JSON sidecars. No parallel Packed*Arrays for references.
     *
     * @usage plugin-godot [plugin] [TYPE] [--out DIR]
     */
    std::string err, type_filter;
    fs::path plugin = resolve_working_or_arg(args, &type_filter, &err);
    if (plugin.empty()) {
        std::cerr << (err.empty() ? "Usage: plugin-godot [plugin] [TYPE] [--out DIR]\n" : err + "\n");
        return 1;
    }

    fs::path out_dir = plugin_export_dir(plugin) / "godot";
    for (size_t k = 0; k + 1 < args.size(); ++k) {
        if (args[k] == "--out")
            out_dir = args[k + 1];
    }

    keening::ESMReader reader;
    if (!reader.load(plugin.string())) {
        std::cerr << "Error: " << reader.last_error() << "\n";
        return 1;
    }

    keening::tes3::WorldData world;
    keening::tes3::RecordParser parser;
    if (!parser.parse_all(reader, world)) {
        std::cerr << "Semantic parse failed.\n";
        return 1;
    }

    const auto want = [&](const char* name) -> bool {
        return type_filter.empty() || type_filter == name;
    };

    const auto sanitize = [](std::string s) -> std::string {
        for (char& c : s) {
            if (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' ||
                c == '"' || c == '<' || c == '>' || c == '|')
                c = '_';
        }
        while (!s.empty() && (s.back() == ' ' || s.back() == '.'))
            s.pop_back();
        if (s.empty())
            s = "_unnamed";
        if (s.size() > 120)
            s.resize(120);
        return s;
    };

    const auto esc = [](std::string s) -> std::string {
        std::string o;
        o.reserve(s.size() + 8);
        for (unsigned char c : s) {
            if (c < 32)
                continue;
            if (c == '\\' || c == '"')
                o.push_back('\\');
            o.push_back(static_cast<char>(c));
        }
        return o;
    };

    const auto write_packed_strings = [&](std::ostream& os, const char* prop,
                                          const std::vector<std::string>& vals) {
        os << prop << " = PackedStringArray(";
        for (size_t i = 0; i < vals.size(); ++i) {
            if (i)
                os << ", ";
            os << "\"" << esc(vals[i]) << "\"";
        }
        os << ")\n";
    };

    // ── Binary writers ────────────────────────────────────────────────────
    const auto write_land_bin = [](const fs::path& path,
                                   const keening::tes3::LandRecord& land) -> bool {
        std::ofstream ofs(path, std::ios::binary);
        if (!ofs)
            return false;
        const auto put_u32 = [&](uint32_t v) {
            ofs.write(reinterpret_cast<const char*>(&v), 4);
        };
        const auto put_i32 = [&](int32_t v) {
            ofs.write(reinterpret_cast<const char*>(&v), 4);
        };
        const auto put_f32 = [&](float v) {
            ofs.write(reinterpret_cast<const char*>(&v), 4);
        };
        ofs.write("KLND", 4);
        put_u32(1);
        put_i32(land.grid_x);
        put_i32(land.grid_y);
        put_u32(land.flags);
        put_f32(land.height_offset);
        put_u32(static_cast<uint32_t>(land.heightmap.size()));
        put_u32(static_cast<uint32_t>(land.heights.size()));
        put_u32(static_cast<uint32_t>(land.normals.size()));
        put_u32(static_cast<uint32_t>(land.colors.size()));
        put_u32(static_cast<uint32_t>(land.texture_indices.size()));
        put_u32(static_cast<uint32_t>(land.world_map.size()));
        if (!land.heightmap.empty())
            ofs.write(reinterpret_cast<const char*>(land.heightmap.data()),
                      static_cast<std::streamsize>(land.heightmap.size() * sizeof(float)));
        if (!land.heights.empty())
            ofs.write(reinterpret_cast<const char*>(land.heights.data()),
                      static_cast<std::streamsize>(land.heights.size()));
        if (!land.normals.empty())
            ofs.write(reinterpret_cast<const char*>(land.normals.data()),
                      static_cast<std::streamsize>(land.normals.size()));
        if (!land.colors.empty())
            ofs.write(reinterpret_cast<const char*>(land.colors.data()),
                      static_cast<std::streamsize>(land.colors.size()));
        if (!land.texture_indices.empty())
            ofs.write(reinterpret_cast<const char*>(land.texture_indices.data()),
                      static_cast<std::streamsize>(land.texture_indices.size() * sizeof(uint16_t)));
        if (!land.world_map.empty())
            ofs.write(reinterpret_cast<const char*>(land.world_map.data()),
                      static_cast<std::streamsize>(land.world_map.size()));
        return static_cast<bool>(ofs);
    };

    const auto write_refs_bin = [](const fs::path& path,
                                   const keening::tes3::CellRecord& cell) -> bool {
        std::ofstream ofs(path, std::ios::binary);
        if (!ofs)
            return false;
        const auto put_u32 = [&](uint32_t v) {
            ofs.write(reinterpret_cast<const char*>(&v), 4);
        };
        const auto put_u16 = [&](uint16_t v) {
            ofs.write(reinterpret_cast<const char*>(&v), 2);
        };
        const auto put_f32 = [&](float v) {
            ofs.write(reinterpret_cast<const char*>(&v), 4);
        };
        ofs.write("KREF", 4);
        put_u32(1);
        put_u32(static_cast<uint32_t>(cell.references.size()));
        for (const auto& ref : cell.references) {
            const std::string& id = ref.object_id;
            const uint16_t n = static_cast<uint16_t>(std::min(id.size(), size_t{65535}));
            put_u16(n);
            if (n)
                ofs.write(id.data(), static_cast<std::streamsize>(n));
            put_f32(ref.position.x);
            put_f32(ref.position.y);
            put_f32(ref.position.z);
            put_f32(ref.rotation.x);
            put_f32(ref.rotation.y);
            put_f32(ref.rotation.z);
            put_f32(ref.has_scale ? ref.scale : 1.0f);
            put_u32(ref.refr_index);
            put_u32(ref.flags);
        }
        return static_cast<bool>(ofs);
    };

    size_t files = 0;

    const auto write_cell_bundle = [&](const fs::path& dir,
                                       const keening::tes3::CellRecord& cell,
                                       const std::string& land_rel) {
        std::error_code lec;
        fs::create_directories(dir, lec);
        if (!cell.references.empty()) {
            if (write_refs_bin(dir / "refs.bin", cell))
                ++files;
        }
        std::ofstream os(dir / "cell.tres");
        if (!os)
            return;
        os << "[gd_resource type=\"Resource\" format=3]\n\n[resource]\n";
        os << "metadata/kagrenac_plugin = \"" << esc(plugin.filename().string()) << "\"\n";
        os << "metadata/record_type = \"CELL\"\n";
        os << "editor_id = \"" << esc(cell.editor_id) << "\"\n";
        os << "is_interior = " << (cell.is_interior ? "true" : "false") << "\n";
        os << "has_water = " << (cell.has_water ? "true" : "false") << "\n";
        os << "grid_x = " << cell.grid_x << "\n";
        os << "grid_y = " << cell.grid_y << "\n";
        os << "region = \"" << esc(cell.region) << "\"\n";
        os << "water_height = " << cell.water_height << "\n";
        os << "flags = " << cell.flags << "\n";
        if (!land_rel.empty())
            os << "land_bin = \"" << esc(land_rel) << "\"\n";
        os << "ref_count = " << cell.references.size() << "\n";
        if (!cell.references.empty()) {
            os << "refs_bin = \"refs.bin\"\n";
            os << "refs_format = \"KREF/1\"\n";
        }
        ++files;
    };

    // ── Directory skeleton ────────────────────────────────────────────────
    std::error_code ec;
    fs::create_directories(out_dir / "defs", ec);
    fs::create_directories(out_dir / "exterior", ec);
    fs::create_directories(out_dir / "interior", ec);
    fs::create_directories(out_dir / "indexes", ec);

    // ── defs (one .tres per group) ────────────────────────────────────────
    const auto write_modl_group = [&](const char* type,
                                      const std::vector<std::string>& ids,
                                      const std::vector<std::string>& models,
                                      const std::vector<std::string>* names = nullptr) {
        if (!want(type) || ids.empty())
            return;
        std::ofstream os(out_dir / "defs" / (std::string(type) + ".tres"));
        if (!os)
            return;
        os << "[gd_resource type=\"Resource\" format=3]\n\n[resource]\n";
        os << "metadata/kagrenac_plugin = \"" << esc(plugin.filename().string()) << "\"\n";
        os << "metadata/record_type = \"" << type << "\"\n";
        os << "count = " << ids.size() << "\n";
        write_packed_strings(os, "editor_ids", ids);
        write_packed_strings(os, "model_paths", models);
        if (names)
            write_packed_strings(os, "display_names", *names);
        ++files;
        std::cout << "  defs/" << type << ".tres (" << ids.size() << ")\n";
    };

    if (want("STAT") && !world.statics.empty()) {
        std::vector<std::string> ids, models, names;
        ids.reserve(world.statics.size());
        for (const auto& r : world.statics) {
            ids.push_back(r.editor_id);
            models.push_back(r.model_path);
            names.push_back(r.display_name);
        }
        write_modl_group("STAT", ids, models, &names);
    }
    {
        std::vector<std::string> ids, models;
        for (const auto& r : world.doors) {
            ids.push_back(r.editor_id);
            models.push_back(r.model_path);
        }
        write_modl_group("DOOR", ids, models);
    }
    {
        std::vector<std::string> ids, models;
        for (const auto& r : world.activators) {
            ids.push_back(r.editor_id);
            models.push_back(r.model_path);
        }
        write_modl_group("ACTI", ids, models);
    }
    {
        std::vector<std::string> ids, models;
        for (const auto& r : world.containers) {
            ids.push_back(r.editor_id);
            models.push_back(r.model_path);
        }
        write_modl_group("CONT", ids, models);
    }
    {
        std::vector<std::string> ids, models;
        for (const auto& r : world.lights) {
            ids.push_back(r.editor_id);
            models.push_back(r.model_path);
        }
        write_modl_group("LIGH", ids, models);
    }
    if (want("NPC_") && !world.npcs.empty()) {
        std::vector<std::string> ids;
        for (const auto& r : world.npcs)
            ids.push_back(r.editor_id);
        std::ofstream os(out_dir / "defs" / "NPC_.tres");
        if (os) {
            os << "[gd_resource type=\"Resource\" format=3]\n\n[resource]\n";
            os << "metadata/record_type = \"NPC_\"\n";
            os << "count = " << ids.size() << "\n";
            write_packed_strings(os, "editor_ids", ids);
            ++files;
            std::cout << "  defs/NPC_.tres (" << ids.size() << ")\n";
        }
    }

    // ── Spatial cells ─────────────────────────────────────────────────────
    // Morrowind: DATA flag bit 0 = interior.
    const auto is_exterior_cell = [](const keening::tes3::CellRecord& cell) -> bool {
        if (cell.flags != 0)
            return (cell.flags & 0x01u) == 0;
        return !cell.is_interior;
    };

    std::map<std::string, const keening::tes3::LandRecord*> land_by_key;
    for (const auto& land : world.lands)
        land_by_key[land.grid_key()] = &land;

    std::vector<std::string> exterior_keys;
    std::vector<std::string> interior_ids;
    exterior_keys.reserve(world.lands.size());
    interior_ids.reserve(world.cells.size());
    size_t land_bins = 0;

    if (want("CELL") || want("LAND") || type_filter.empty()) {
                // Primary LAND pass: every LAND record → exterior/x_y/land.bin (independent of CELL)
        if (want("LAND") || type_filter.empty()) {
            for (const auto& land : world.lands) {
                const std::string key = land.grid_key();
                const fs::path tile = out_dir / "exterior" / key;
                fs::create_directories(tile, ec);
                const fs::path bin = tile / "land.bin";
                if (write_land_bin(bin, land)) {
                    ++land_bins;
                    ++files;
                } else {
                    std::cerr << "  WARN: land.bin write failed: " << bin << "\n";
                }
            }
            // land_by_key still used to attach land_bin path on cell.tres; do not erase yet
        }

// Exteriors first — mkdir BEFORE any land.bin write (ofstream fails if dir missing)
        for (const auto& cell : world.cells) {
            if (!is_exterior_cell(cell))
                continue;
            const std::string key = cell.grid_key();
            const fs::path tile = out_dir / "exterior" / key;
            fs::create_directories(tile, ec);
            std::string land_rel;
                        auto it = land_by_key.find(key);
            if (it != land_by_key.end()) {
                land_rel = "land.bin";  // written in primary LAND pass (or write now if filter was CELL-only)
                if (!fs::exists(tile / "land.bin") && (want("LAND") || type_filter.empty())) {
                    if (write_land_bin(tile / "land.bin", *it->second)) {
                        ++land_bins;
                        ++files;
                    }
                }
                land_by_key.erase(it);
            } else if (fs::exists(tile / "land.bin")) {
                land_rel = "land.bin";
            }

            if (want("CELL") || type_filter.empty()) {
                write_cell_bundle(tile, cell, land_rel);
                exterior_keys.push_back(key);
            }
        }

        // Interiors
        for (const auto& cell : world.cells) {
            if (is_exterior_cell(cell))
                continue;
            if (!want("CELL") && !type_filter.empty())
                continue;
            const std::string id =
                sanitize(cell.editor_id.empty() ? ("int_" + cell.grid_key()) : cell.editor_id);
            write_cell_bundle(out_dir / "interior" / id, cell, "");
            interior_ids.push_back(id);
        }

        // Orphan LAND tiles (no CELL)
        if (want("LAND") || type_filter.empty()) {
            for (const auto& [key, pland] : land_by_key) {
                const fs::path tile = out_dir / "exterior" / key;
                fs::create_directories(tile, ec);
                if (write_land_bin(tile / "land.bin", *pland)) {
                    ++land_bins;
                    ++files;
                }
                std::ofstream os(tile / "cell.tres");
                if (os) {
                    os << "[gd_resource type=\"Resource\" format=3]\n\n[resource]\n";
                    os << "metadata/record_type = \"CELL\"\n";
                    os << "editor_id = \"" << key << "\"\n";
                    os << "is_interior = false\n";
                    os << "grid_x = " << pland->grid_x << "\n";
                    os << "grid_y = " << pland->grid_y << "\n";
                    os << "land_bin = \"land.bin\"\n";
                    os << "ref_count = 0\n";
                    os << "orphan_land = true\n";
                    ++files;
                }
                exterior_keys.push_back(key);
            }
        }
    }

    // ── Indexes + root ────────────────────────────────────────────────────
    {
        std::ofstream os(out_dir / "indexes" / "exterior.tres");
        os << "[gd_resource type=\"Resource\" format=3]\n\n[resource]\n";
        os << "count = " << exterior_keys.size() << "\n";
        write_packed_strings(os, "tile_keys", exterior_keys);
        ++files;
    }
    {
        std::ofstream os(out_dir / "indexes" / "interior.tres");
        os << "[gd_resource type=\"Resource\" format=3]\n\n[resource]\n";
        os << "count = " << interior_ids.size() << "\n";
        write_packed_strings(os, "cell_ids", interior_ids);
        ++files;
    }
    {
        std::ofstream os(out_dir / "plugin.tres");
        os << "[gd_resource type=\"Resource\" format=3]\n\n[resource]\n";
        os << "metadata/kagrenac_plugin = \"" << esc(plugin.filename().string()) << "\"\n";
        os << "layout = \"defs + exterior/x_y + interior/id\"\n";
        os << "land_format = \"KLND/1 per exterior tile\"\n";
        os << "refs_format = \"KREF/1 per cell\"\n";
        os << "exterior_tiles = " << exterior_keys.size() << "\n";
        os << "interior_cells = " << interior_ids.size() << "\n";
        os << "land_bins = " << land_bins << "\n";
        os << "files_written = " << files << "\n";
        ++files;
    }
    {
        std::ofstream os(out_dir / "LAYOUT.txt");
        os << "plugin-godot layout\n"
           << "  defs/           record group .tres\n"
           << "  exterior/x_y/   cell.tres + refs.bin + land.bin\n"
           << "  interior/<id>/  cell.tres + refs.bin\n"
           << "  indexes/        exterior.tres interior.tres\n"
           << "exterior_tiles=" << exterior_keys.size() << "\n"
           << "interior_cells=" << interior_ids.size() << "\n"
           << "land_bins=" << land_bins << "\n"
           << "world.cells=" << world.cells.size() << "\n"
           << "world.lands=" << world.lands.size() << "\n";
    }

    std::cout << "plugin-godot: " << files << " files under " << out_dir << "\n"
              << "  exterior tiles: " << exterior_keys.size()
              << "  interior cells: " << interior_ids.size()
              << "  land.bin: " << land_bins << "\n";
    return files > 0 ? 0 : 1;
}


int cmd_load_order(const CommandArgs& args) {
    /** Show the dependency-first load order for the selected plugin. */
    std::string err;
    fs::path plugin = plugin_from_args(args, 0, &err);
    if (plugin.empty()) {
        std::cerr << err << "\n";
        return 1;
    }
    const auto order = resolve_plugin_load_order(plugin);
    if (order.empty()) {
        std::cerr << "Could not resolve plugin load order for " << plugin << "\n";
        return 1;
    }
    std::cout << "Dependency/load order for " << plugin.filename().string() << ":\n";
    for (size_t i = 0; i < order.size(); ++i)
        std::cout << "  " << (i + 1) << ". " << order[i] << "\n";
    return 0;
}

int cmd_masters(const CommandArgs& args) {
    std::string err;
    fs::path plugin = plugin_from_args(args, 0, &err);
    if (plugin.empty()) {
        std::cerr << err << "\n";
        return 1;
    }
    keening::ESMReader reader;
    if (!reader.load_header_only(plugin.string())) {
        std::cerr << reader.last_error() << "\n";
        return 1;
    }
    for (const auto& m : reader.get_hedr().masters) std::cout << m.name << "\n";
    return 0;
}

int cmd_stats(const CommandArgs& args) { return cmd_dump(args); }

int cmd_audit(const CommandArgs& args) {
    std::string err;
    fs::path plugin = plugin_from_args(args, 0, &err);
    if (plugin.empty()) { std::cerr << err << "\n"; return 1; }

    const std::string record_type = upper_copy(args.get_value("--type", ""));
    const std::string game_name = args.get_value("--game", "");
    const keening::GameId game_hint = game_name.empty()
        ? keening::GameId::Unknown : keening::game_id_from_string(game_name);
    if (!game_name.empty() && game_hint == keening::GameId::Unknown) {
        std::cerr << "Invalid game id: " << game_name << " (expected tes3, tes4, fo3, or fnv)\n";
        return 1;
    }
    keening::ESMReader reader;
    const bool loaded = record_type.empty()
        ? reader.load(plugin.string(), game_hint)
        : reader.load_types(plugin.string(), std::set<std::string>{record_type}, game_hint);
    if (!loaded) {
        std::cerr << "INVALID: " << reader.last_error() << "\n";
        return 1;
    }

    std::cout << "Plugin: " << plugin.filename().string() << "\n"
              << "Game: " << keening::game_id_to_string(reader.game_id()) << "\n"
              << "Format: " << keening::esm_format_string(reader.format()) << "\n"
              << (record_type.empty() ? "Records: " : "Filtered records (" + record_type + "): ")
              << reader.get_records().size() << "\n";

    if (reader.format() == keening::EsmFormat::TES4) {
        keening::tes4::WorldData world;
        keening::tes4::RecordParser parser;
        if (!parser.parse_all(reader, world)) {
            std::cerr << "TES4 semantic parse failed\n";
            return 1;
        }
        if (!record_type.empty()) {
            size_t typed_count = 0;
            if (tes4_typed_count(record_type, world, typed_count)) {
                const size_t raw_count = reader.count_of(record_type);
                std::cout << "Typed records (" << record_type << "): " << typed_count << "\n";
                if (typed_count != raw_count) {
                    std::cerr << "INVALID: " << record_type << " raw/typed count mismatch ("
                              << raw_count << " raw, " << typed_count << " typed)\n";
                    return 1;
                }
            }
            size_t model_paths = 0;
            size_t model_records = 0;
            if (tes4_model_path_count(record_type, world, model_paths, model_records))
                std::cout << "Model paths (" << record_type << "): " << model_paths
                          << '/' << model_records << "\n";
        } else {
            const std::vector<std::string> world_building_types{
                "WRLD", "CELL", "LAND", "REGN", "WTHR", "CLMT", "WATR", "GRAS", "TREE", "LTEX",
                "STAT", "SCOL", "MSTT", "FURN", "CONT", "DOOR", "ACTI", "LIGH", "NPC_", "CREA",
                "RACE", "ARMO", "ARMA", "WEAP", "AMMO", "CLOT", "BOOK", "ALCH", "INGR", "MISC",
                "LVLI", "FLST", "KEYM"};
            bool counts_match = true;
            for (const auto& type : world_building_types) {
                const size_t raw_count = reader.count_of(type);
                size_t typed_count = 0;
                if (raw_count == 0 || !tes4_typed_count(type, world, typed_count)) continue;
                std::cout << "Typed records (" << type << "): " << typed_count << '/' << raw_count << "\n";
                counts_match = counts_match && typed_count == raw_count;
            }
            if (!counts_match) {
                std::cerr << "INVALID: one or more world-building record families have raw/typed count mismatches\n";
                return 1;
            }
        }
        std::cout << "TES4 semantic records: objects=" << world.total_objects
                  << " items=" << world.total_items
                  << " characters=" << world.total_characters
                  << " navmeshes=" << world.navmeshes.size()
                  << " idle_animations=" << world.idle_animations.size()
                  << " notes=" << world.notes.size()
                  << " terminals=" << world.terminals.size()
                  << " idle_markers=" << world.idle_markers.size()
                  << " actor_value_info=" << world.actor_value_info.size()
                  << " voice_types=" << world.voice_types.size()
                  << " animated_objects=" << world.animated_objects.size() << "\n";
        size_t race_model_parts = 0;
        size_t race_model_paths = 0;
        for (const auto& race : world.races) {
            const std::vector<const std::vector<keening::tes4::RaceRecord::ModelPart>*> groups = {
                &race.male_head_parts, &race.female_head_parts,
                &race.male_body_parts, &race.female_body_parts,
            };
            for (const auto* group : groups) {
                race_model_parts += group->size();
                race_model_paths += static_cast<size_t>(std::count_if(group->begin(), group->end(),
                    [](const auto& part) { return !part.model_path.empty(); }));
            }
        }
        std::cout << "TES4 actor appearance: races=" << world.races.size()
                  << " race_model_parts=" << race_model_parts
                  << " race_model_paths=" << race_model_paths
                  << " armor_addons=" << world.armor_addons.size()
                  << " head_parts=" << world.head_parts.size() << "\n";
        if (!record_type.empty()) {
            const auto unhandled = world.unhandled_type_counts.find(record_type);
            if (unhandled != world.unhandled_type_counts.end())
                std::cout << "Filtered type remains raw: " << record_type << ": " << unhandled->second << "\n";
        } else if (world.unhandled_type_counts.empty()) {
            std::cout << "Unhandled record types: none\n";
        } else {
            std::cout << "Unhandled record types (raw records retained):\n";
            for (const auto& [type, count] : world.unhandled_type_counts)
                std::cout << "  " << type << ": " << count << "\n";
        }
    } else {
        std::cout << "TES4 audit skipped: plugin is not TES4.\n";
    }
    return 0;
}

int cmd_find(const CommandArgs& args) {
    if (args.size() < 1) {
        std::cerr << "Usage: find [plugin] <TYPE> | find <TYPE>  (uses working_plugin)\n";
        return 1;
    }
    return cmd_dump(args);
}

int cmd_clean(const CommandArgs&) {
    std::cerr << "clean: not implemented for plugins (see clean-raw for assets).\n";
    return 1;
}

int cmd_patch(const CommandArgs&) {
    std::cerr << "patch: not implemented.\n";
    return 1;
}

int cmd_validate(const CommandArgs& args) {
    std::string err;
    fs::path plugin = plugin_from_args(args, 0, &err);
    if (plugin.empty()) {
        std::cerr << err << "\n";
        return 1;
    }
    keening::ESMReader reader;
    if (!reader.load(plugin.string())) {
        std::cerr << "INVALID: " << reader.last_error() << "\n";
        return 1;
    }
    std::cout << "OK: " << plugin.filename().string()
              << " records=" << reader.get_records().size() << "\n";
    return 0;
}

int cmd_manifest(const CommandArgs& args) { return cmd_plugin_json(args); }

} // namespace vivec
