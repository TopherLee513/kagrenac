/**
 * @file commands_pipeline.cpp
 * @brief Vivec pipeline commands: export-bin, build-all, export-tres/scene/terrain.
 *
 * GodotStream builds a runtime shell only (no asset conversion).
 * GodotProject/Hybrid default to Morrowind.esm; --goty adds Tribunal/Bloodmoon.
 */

#include <vivec/commands.hpp>
#include "vivec/utils.hpp"
#include <keening/esm_reader.hpp>
#include <keening/tes3/record_parser.hpp>
#include <keening/tes3/world_serializer.hpp>
#include <keening/plugin_binary.hpp>
#include <keening/plugin.hpp>

#include <iostream>
#include <filesystem>
#include <sstream>
#include <cctype>
#include <set>
#include <functional>
#include <algorithm>

#if VIVEC_HAS_WRAITHGUARD
#include <wraithguard/pipeline.hpp>
#include <wraithguard/conversion_context.hpp>
#endif

namespace fs = std::filesystem;

namespace vivec {

int cmd_export_bin(const CommandArgs& args) {
    /** Export one plugin (.km/.kp), or a layered load-order world as Kagrenac.km. */
    auto& settings = get_settings();
    settings.load();
    std::string err;
    fs::path plugin = args.size() > 0 ? resolve_plugin(args[0]) : default_plugin();
    if (plugin.empty()) {
        std::cerr << (err.empty() ? "No plugin. Usage: export-bin [plugin] [--merged] [--output file]" : err) << "\n";
        return 1;
    }

    if (args.has_flag("--merged")) {
        const std::vector<std::string> load_order = resolve_plugin_load_order(plugin);
        if (load_order.empty()) {
            std::cerr << "Could not resolve a TES3 load order from " << plugin << "\n";
            return 1;
        }
        std::vector<std::string> paths;
        paths.reserve(load_order.size());
        const fs::path root = plugin.parent_path();
        auto canonical_name = [](std::string value) {
            value = fs::path(value).filename().string();
            for (char& c : value)
                c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            return value;
        };
        for (const auto& name : load_order) {
            fs::path path = fs::path(name);
            if (path.is_relative()) path = root / path;
            if (!fs::is_regular_file(path)) {
                std::error_code ec;
                const std::string wanted = canonical_name(name);
                for (const auto& entry : fs::directory_iterator(root, ec)) {
                    if (!entry.is_regular_file(ec)) continue;
                    if (canonical_name(entry.path().filename().string()) == wanted) {
                        path = entry.path();
                        break;
                    }
                }
                if (!fs::is_regular_file(path)) {
                    std::cerr << "Load-order plugin is missing: " << name << "\n";
                    return 1;
                }
            }
            paths.push_back(path.string());
        }

        keening::tes3::WorldData world;
        keening::tes3::RecordParser parser;
        if (!parser.parse_load_order(paths, world, &err)) {
            std::cerr << "Failed to parse load order: " << err << "\n";
            return 1;
        }
        fs::path out = args.get_value("--output", "");
        if (out.empty()) out = fs::path(get_data_files_root(detect_game_id(plugin))) / "Kagrenac.km";
        keening::tes3::WorldSerializer serializer;
        if (!serializer.serialize_binary(world, out.string())) {
            std::cerr << "Failed to write merged Kagrenac Master: " << out << "\n";
            return 1;
        }
        std::cout << "Wrote merged Kagrenac Master (" << world.plugin_layers.size()
                  << " source layers): " << out << "\n";
        return 0;
    }

    const std::string game = detect_game_id(plugin);
    fs::path out = args.get_value("--output", "");
    if (out.empty()) {
        const fs::path plugin_dir = fs::path(get_plugin_root(game, plugin.filename().string()));
        std::string plugin_ext = plugin.extension().string();
        for (char& c : plugin_ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        const char* ext = keening::PluginBinarySerializer::extension(plugin_ext == ".esm");
        out = plugin_dir / (plugin.stem().string() + ext);
    }

    keening::PluginBinarySerializer serializer;
    if (!serializer.write_plugin(plugin.string(), out.string())) {
        std::cerr << "Failed to export complete plugin: " << plugin << " -> " << out << "\n";
        return 1;
    }
    std::cout << "Wrote complete plugin binary: " << out << "\n";
    return 0;
}

int cmd_export_plugin(const CommandArgs& args) {
    /** Export one complete ESM/ESP using the canonical .km/.kp extension. */
    return cmd_export_bin(args);
}

int cmd_export_all_plugins(const CommandArgs&) {
    /** Export every ESM/ESP in the active Data Files directory. */
    auto& settings = get_settings();
    settings.load();
    if (settings.data_files_path.empty()) {
        std::cerr << "No Data Files directory. Run: vivec use <Data Files path>\n";
        return 1;
    }
    const auto plugins = scan_plugins(settings.data_files_path);
    if (plugins.empty()) {
        std::cerr << "No ESM/ESP files found in " << settings.data_files_path << "\n";
        return 1;
    }
    int failures = 0;
    for (const auto& entry : plugins) {
        CommandArgs one(0, nullptr);
        one.args.push_back(entry.filename);
        if (cmd_export_bin(one) != 0) ++failures;
    }
    return failures == 0 ? 0 : 1;
}

#if VIVEC_HAS_WRAITHGUARD

static std::string lower_ascii(std::string s) {
    for (char& c : s)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

/**
 * @brief Morrowind GOTY master order: Morrowind, Tribunal, and Bloodmoon.
 * Masters are resolved topologically; add-on ESPs remain an explicit choice.
 */
static std::vector<std::string> goty_load_order(const std::string& data_files) {
    std::vector<std::string> configured;
    if (data_files.empty()) return configured;
    std::error_code ec;
    for (auto it = fs::directory_iterator(data_files, ec); it != fs::directory_iterator(); ++it) {
        if (!it->is_regular_file(ec)) continue;
        const std::string name = it->path().filename().string();
        const std::string low = lower_ascii(name);
        if (low == "morrowind.esm" || low == "tribunal.esm" || low == "bloodmoon.esm")
            configured.push_back(name);
    }
    auto rank = [](const std::string& n) -> int {
        const std::string l = lower_ascii(n);
        if (l == "morrowind.esm") return 0;
        if (l == "tribunal.esm") return 1;
        if (l == "bloodmoon.esm") return 2;
        if (l.ends_with(".esm")) return 10;
        if (l.ends_with(".esp")) return 20;
        return 30;
    };
    std::sort(configured.begin(), configured.end(), [&](const std::string& a, const std::string& b) {
        const int ra = rank(a), rb = rank(b);
        if (ra != rb) return ra < rb;
        return lower_ascii(a) < lower_ascii(b);
    });

    std::vector<std::string> ordered;
    std::set<std::string> emitted, visiting;
    std::function<void(const std::string&)> append_with_masters = [&](const std::string& name) {
        const std::string key = lower_ascii(name);
        if (emitted.count(key) || visiting.count(key)) return;
        visiting.insert(key);
        keening::PluginDocument doc;
        const fs::path path = fs::path(data_files) / name;
        if (doc.load(path.string())) {
            for (const auto& master : doc.header().masters) {
                const std::string master_name = fs::path(master.name).filename().string();
                for (const auto& available : configured) {
                    if (lower_ascii(available) == lower_ascii(master_name)) {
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
    return ordered;
}

static wraithguard::ConversionContext make_context(
    const CommandArgs& args,
    const std::function<void(wraithguard::BuildMode)>& on_mode_selected = {}) {
    auto& settings = get_settings();
    settings.load();

    wraithguard::ConversionContext ctx;
    ctx.data_files_root = args.get_value("--data-files", settings.data_files_path);
    ctx.export_root = args.get_value("--export", settings.export_path);

    // Mode selection (stream/hybrid/engine before generic --godot).
    // has_flag now also scans args[] so TUI --stream is visible.
    if (args.has_flag("--engine-data") || args.has_flag("engine-data"))
        ctx.build_mode = wraithguard::BuildMode::EngineData;
    else if (args.has_flag("--stream") || args.has_flag("stream"))
        ctx.build_mode = wraithguard::BuildMode::GodotStream;
    else if (args.has_flag("--hybrid") || args.has_flag("hybrid"))
        ctx.build_mode = wraithguard::BuildMode::GodotHybrid;
    else if (args.has_flag("--godot") || args.has_flag("godot") ||
             !settings.godot_project_path.empty() ||
             !args.get_value("--godot-project").empty())
        ctx.build_mode = wraithguard::BuildMode::GodotProject;

    // Report the selected mode before resolving load order or preparing output.
    if (on_mode_selected) on_mode_selected(ctx.build_mode);

    // Godot project root: explicit flag > settings > ./_godot
    // Never allow writing into vivec/ or other source dirs.
    if (wraithguard::is_godot_project_mode(ctx.build_mode)) {
        std::string requested = args.get_value("--godot-project");
        if (requested.empty())
            requested = settings.godot_project_path;
        ctx.godot_project_root = resolve_godot_project_path(requested);
        // Persist the safe path so the next TUI session does not keep a bad setting.
        if (settings.godot_project_path != ctx.godot_project_root) {
            settings.godot_project_path = ctx.godot_project_root;
            settings.save();
        }
    }

    std::string plugin;
    bool explicit_plugin = false;
    for (const auto& value : args.args) {
        if (!value.empty() && value.rfind("--", 0) != 0) {
            plugin = value;
            explicit_plugin = true;
            break;
        }
    }
    if (plugin.empty()) plugin = settings.working_plugin;

    // Stream: shell only — no plugin/BSA binding for conversion.
    if (ctx.build_mode == wraithguard::BuildMode::GodotStream) {
        ctx.identity.game_id = args.get_value("--game", settings.game_id.empty() ? "tes3" : settings.game_id);
        ctx.identity.plugin_name = "stream";
        ctx.identity.plugin_path.clear();
        ctx.plugin_load_order.clear();
        ctx.bsa_path.clear();
        ctx.on_progress = [](float progress, const std::string& stage) {
            std::cout << "\r[" << static_cast<int>(progress * 100) << "%] " << stage << std::flush;
            if (progress >= 1.0f) std::cout << std::endl;
        };
        return ctx;
    }

    // Baked / hybrid / export defaults to Morrowind.esm (+ declared masters).
    // GOTY's two expansions are explicit, keeping base-game builds small.
    if (plugin.empty()) plugin = "Morrowind.esm";
    if (!explicit_plugin && !ctx.data_files_root.empty() && !args.has_flag("--plugin-only")) {
        if (args.has_flag("--goty")) {
            ctx.plugin_load_order = goty_load_order(ctx.data_files_root);
        } else {
            const fs::path selected = fs::path(ctx.data_files_root) / plugin;
            if (fs::is_regular_file(selected))
                ctx.plugin_load_order = resolve_plugin_load_order(selected);
        }
    }

    fs::path resolved;
    if (!plugin.empty()) {
        fs::path candidate(plugin);
        std::error_code ec;
        if (candidate.is_absolute() && fs::is_regular_file(candidate, ec)) {
            resolved = candidate;
        } else if (!ctx.data_files_root.empty()) {
            candidate = fs::path(ctx.data_files_root) / plugin;
            if (fs::is_regular_file(candidate, ec)) {
                resolved = candidate;
            } else if (plugin.find('.') == std::string::npos) {
                for (const char* ext : {".esm", ".esp", ".omwaddon"}) {
                    candidate = fs::path(ctx.data_files_root) / (plugin + ext);
                    if (fs::is_regular_file(candidate, ec)) {
                        resolved = candidate;
                        break;
                    }
                }
            }
        }
        if (resolved.empty()) resolved = resolve_plugin(plugin);
    }
    ctx.identity.plugin_path = resolved.empty() ? plugin : resolved.string();
    ctx.identity.plugin_name = fs::path(ctx.identity.plugin_path).filename().string();
    ctx.identity.game_id = args.get_value("--game", settings.game_id.empty() ? "tes3" : settings.game_id);

    if (ctx.plugin_load_order.empty() && !ctx.identity.plugin_name.empty())
        ctx.plugin_load_order.push_back(ctx.identity.plugin_name);

    if (ctx.identity.game_id == "tes3" && !ctx.data_files_root.empty()) {
        fs::path plugin_path(ctx.identity.plugin_path);
        if (plugin_path.is_relative() && plugin_path.parent_path().empty())
            plugin_path = fs::path(ctx.data_files_root) / plugin_path;
        ctx.bsa_path = get_matching_bsa_path(plugin_path);
    }

    if (args.has_flag("--types")) {
        std::string types = args.get_value("--types");
        std::stringstream ss(types);
        std::string item;
        while (std::getline(ss, item, ',')) {
            if (!item.empty()) ctx.filter.record_types.push_back(item);
        }
    }
    if (args.has_flag("--cells")) {
        std::string cells = args.get_value("--cells");
        std::stringstream ss(cells);
        std::string item;
        while (std::getline(ss, item, ',')) {
            if (!item.empty()) ctx.filter.cell_names.push_back(item);
        }
    }

    ctx.filter.interiors_only = args.has_flag("--interiors");
    ctx.filter.exteriors_only = args.has_flag("--exteriors");
    ctx.filter.skip_terrain = args.has_flag("--skip-terrain");
    ctx.filter.skip_videos = args.has_flag("--skip-videos");
    ctx.filter.skip_nif = args.has_flag("--skip-nif");
    ctx.filter.skip_textures = args.has_flag("--skip-textures");
    ctx.filter.continue_on_error = !args.has_flag("--strict");

    ctx.on_progress = [](float progress, const std::string& stage) {
        std::cout << "\r[" << static_cast<int>(progress * 100) << "%] " << stage << std::flush;
        if (progress >= 1.0f) std::cout << std::endl;
    };

    return ctx;
}

int cmd_build_all(const CommandArgs& args) {
    auto ctx = make_context(args, [](wraithguard::BuildMode mode) {
        std::cout << "Build mode: " << wraithguard::build_mode_name(mode) << "\n";
    });
    if (ctx.export_root.empty() && ctx.godot_project_root.empty()) {
        std::cerr << "Output data_files folder not set. Run: vivec set-data-files-output <path> or set --godot-project <path>.\n";
        return 1;
    }

    const bool streamed = ctx.build_mode == wraithguard::BuildMode::GodotStream;
    const fs::path streamed_project_root = ctx.godot_project_root;
    if (streamed) {
        std::cout << "GodotStream: generating runtime shell only (no asset conversion, no ESM bake).\n"
                  << "  Project: " << ctx.godot_project_root << "\n"
                  << "  Data Files (runtime): "
                  << (ctx.data_files_root.empty() ? "(set in Godot UI)" : ctx.data_files_root) << "\n";
    } else if (!ctx.plugin_load_order.empty()) {
        std::cout << "Load order (" << ctx.plugin_load_order.size() << " plugins):";
        for (const auto& p : ctx.plugin_load_order) std::cout << " " << p;
        std::cout << "\n";
    }
    if (!streamed && !ctx.bsa_path.empty())
        std::cout << "Resolved BSA: " << ctx.bsa_path << "\n";

    wraithguard::Pipeline pipe;
    pipe.set_context(std::move(ctx));
    bool ok = pipe.run();
    const auto& report = pipe.report();

    if (!ok) {
        std::cerr << "Pipeline failed: " << pipe.error() << "\n";
        return 1;
    }

    if (streamed) {
        std::cout << "Streamed project ready.\n"
                  << "  Project: " << streamed_project_root << "\n"
                  << "  Open it in Godot, confirm Data Files, and press Start.\n"
                  << "No records/meshes/textures were converted at build time.\n";
        const fs::path bin = streamed_project_root / "addons/godowind/bin";
        std::error_code ec;
        if (fs::is_directory(bin, ec)) {
            for (const auto& entry : fs::directory_iterator(bin, ec)) {
                if (ec) break;
                if (!entry.is_regular_file(ec)) continue;
                const std::string name = entry.path().filename().string();
                if (name.rfind("libgodowind", 0) == 0 && entry.path().extension() == ".so")
                    std::cout << "  Installed Godowind GDExtension: " << entry.path() << "\n";
            }
        }
    } else {
        std::cout << "Plugins: " << report.plugins_parsed
                  << "  Records: " << report.records_written
                  << "  Meshes: " << report.meshes_converted
                  << "  Textures: " << report.textures_converted << "\n";
    }
    return 0;
}

int cmd_export_tres(const CommandArgs& args) {
    auto ctx = make_context(args);
    if (ctx.build_mode == wraithguard::BuildMode::GodotStream) {
        std::cerr << "export-tres is not valid for GodotStream (no conversion at build time). "
                     "Use build-all --stream for the runtime shell.\n";
        return 1;
    }
    if (ctx.export_root.empty() && ctx.godot_project_root.empty()) {
        std::cerr << "Output data_files folder not set. Run: vivec set-data-files-output <path> or set --godot-project <path>.\n";
        return 1;
    }

    wraithguard::Pipeline pipe;
    pipe.set_context(std::move(ctx));
    bool ok = pipe.run({wraithguard::Stage::Parse, wraithguard::Stage::Tres});
    if (!ok) {
        std::cerr << "Tres export failed: " << pipe.error() << "\n";
        return 1;
    }
    return 0;
}

int cmd_export_json(const CommandArgs& args) {
    auto ctx = make_context(args);
    if (ctx.build_mode == wraithguard::BuildMode::GodotStream) {
        std::cerr << "export-json is not valid for GodotStream (no conversion at build time). "
                     "Use build-all --stream for the runtime shell.\n";
        return 1;
    }
    if (ctx.export_root.empty() && ctx.godot_project_root.empty()) {
        std::cerr << "Output data_files folder not set. Run: vivec set-data-files-output <path> or set --godot-project <path>.\n";
        return 1;
    }

    wraithguard::Pipeline pipe;
    pipe.set_context(std::move(ctx));
    bool ok = pipe.run({wraithguard::Stage::Parse, wraithguard::Stage::Json});
    if (!ok) {
        std::cerr << "JSON export failed: " << pipe.error() << "\n";
        return 1;
    }
    return 0;
}

int cmd_export_scene(const CommandArgs& args) {
    auto ctx = make_context(args);
    if (ctx.build_mode == wraithguard::BuildMode::GodotStream) {
        std::cerr << "export-scene is not valid for GodotStream (no conversion at build time). "
                     "Use build-all --stream for the runtime shell.\n";
        return 1;
    }
    if (ctx.export_root.empty() && ctx.godot_project_root.empty()) {
        std::cerr << "Output data_files folder not set. Run: vivec set-data-files-output <path> or set --godot-project <path>.\n";
        return 1;
    }

    wraithguard::Pipeline pipe;
    pipe.set_context(std::move(ctx));
    bool ok = pipe.run({wraithguard::Stage::Parse, wraithguard::Stage::Scenes});
    if (!ok) {
        std::cerr << "Scene export failed: " << pipe.error() << "\n";
        return 1;
    }
    return 0;
}

int cmd_export_terrain(const CommandArgs& args) {
    auto ctx = make_context(args);
    if (ctx.build_mode == wraithguard::BuildMode::GodotStream) {
        std::cerr << "export-terrain is not valid for GodotStream (no conversion at build time). "
                     "Use build-all --stream for the runtime shell.\n";
        return 1;
    }
    if (ctx.export_root.empty() && ctx.godot_project_root.empty()) {
        std::cerr << "Output data_files folder not set. Run: vivec set-data-files-output <path> or set --godot-project <path>.\n";
        return 1;
    }

    wraithguard::Pipeline pipe;
    pipe.set_context(std::move(ctx));
    bool ok = pipe.run({wraithguard::Stage::Parse, wraithguard::Stage::Terrain});
    if (!ok) {
        std::cerr << "Terrain export failed: " << pipe.error() << "\n";
        return 1;
    }
    return 0;
}

int cmd_export_world(const CommandArgs& args) {
    auto ctx = make_context(args);
    if (ctx.build_mode == wraithguard::BuildMode::GodotStream) {
        std::cerr << "export-world is not valid for GodotStream; use the runtime world loader.\n";
        return 1;
    }
    if (ctx.export_root.empty() && ctx.godot_project_root.empty()) {
        std::cerr << "Output data_files folder not set. Run: vivec set-data-files-output <path> or set --godot-project <path>.\n";
        return 1;
    }

    wraithguard::Pipeline pipe;
    pipe.set_context(std::move(ctx));
    const bool ok = pipe.run({wraithguard::Stage::Parse,
                              wraithguard::Stage::ConvertTextures,
                              wraithguard::Stage::ConvertNif,
                              wraithguard::Stage::Terrain,
                              wraithguard::Stage::Scenes});
    if (!ok) {
        std::cerr << "World export failed: " << pipe.error() << "\n";
        return 1;
    }
    return 0;
}

#else // !VIVEC_HAS_WRAITHGUARD

static int need_wg(const char* cmd) {
    std::cerr << cmd << " requires Wraithguard (cmake -DENABLE_GODOT=ON)\n";
    return 1;
}

int cmd_build_all(const CommandArgs&) { return need_wg("build-all"); }
int cmd_export_tres(const CommandArgs&) { return need_wg("export-tres"); }
int cmd_export_json(const CommandArgs&) { return need_wg("export-json"); }
int cmd_export_scene(const CommandArgs&) { return need_wg("export-scene"); }
int cmd_export_terrain(const CommandArgs&) { return need_wg("export-terrain"); }
int cmd_export_world(const CommandArgs&) { return need_wg("export-world"); }

#endif // VIVEC_HAS_WRAITHGUARD

int cmd_build_world(const CommandArgs& args) { return cmd_build_all(args); }

} // namespace vivec
