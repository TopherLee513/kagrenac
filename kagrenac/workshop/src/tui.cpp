/**
 * @file kagrenac/workshop/src/tui.cpp
 * @brief tui.
 */

#include <vivec/tui.hpp>
#include <vivec/commands.hpp>
#include <vivec/utils.hpp>

#include <iostream>
#include <initializer_list>
#include <string>
#include <vector>

namespace vivec {
namespace {

void clear_screen() { std::cout << "\033[2J\033[H"; }

int invoke(CommandFunction fn, std::initializer_list<std::string> values = {}) {
    // CommandArgs receives tokens only; unlike main(), it does not receive argv[0].
    // Passing a fake "vivec" token here made it the first positional argument
    // (and hid the actual workspace path or plugin selector from commands).
    std::vector<char*> argv;
    argv.reserve(values.size());
    for (const auto& value : values) argv.push_back(const_cast<char*>(value.c_str()));
    CommandArgs args(static_cast<int>(argv.size()), argv.data());
    return fn(args);
}

void pause() {
    std::cout << "\nPress Enter to continue...";
    std::string line;
    std::getline(std::cin, line);
}

bool choose_plugin() {
    auto& settings = get_settings();
    settings.load();
    auto plugins = scan_plugins(settings.data_files_path);
    if (plugins.empty()) { std::cout << "No plugins found.\n"; pause(); return false; }
    clear_screen();
    std::cout << "=== Select Plugin ===\n\n";
    for (size_t i = 0; i < plugins.size(); ++i)
        std::cout << "  " << (i + 1) << ". " << plugins[i].filename
                  << (plugins[i].has_bsa ? " [BSA]" : "") << "\n";
    std::cout << "\nPlugin number (0=cancel): ";
    std::string n; std::getline(std::cin, n);
    if (n == "0" || n.empty()) return false;
    invoke(cmd_workspace_use, {n});
    pause();
    return true;
}

void workspace_menu() {
    for (;;) {
        clear_screen();
        auto& s = get_settings(); s.load();
        std::cout << "=== Workspace ===\n\n"
                  << "Data Files : " << (s.data_files_path.empty() ? "(not set)" : s.data_files_path) << "\n"
                  << "Plugin     : " << (s.working_plugin.empty() ? "(not set)" : s.working_plugin) << "\n"
                  << "Output     : " << (s.export_path.empty() ? "./data_files (default)" : s.export_path) << "\n"
                  << "Godot      : " << (s.godot_project_path.empty() ? "(not set)" : s.godot_project_path) << "\n\n"
                  << "  1. Set Data Files directory\n"
                  << "  2. Select working plugin\n"
                  << "  3. Set output data_files folder\n"
                  << "  4. Set Godot Project folder\n"
                  << "  5. Workspace status\n"
                  << "  0. Back\n> ";
        std::string c; std::getline(std::cin, c);
        if (c == "0") return;
        if (c == "1") { std::cout << "Data Files path: "; std::string p; std::getline(std::cin,p); if(!p.empty()) invoke(cmd_workspace_use,{p}); pause(); }
        else if (c == "2") choose_plugin();
        else if (c == "3") { std::cout << "Output data_files folder: "; std::string p; std::getline(std::cin,p); if(!p.empty()) invoke(cmd_set_export,{p}); pause(); }
        else if (c == "4") { std::cout << "Godot Project path: "; std::string p; std::getline(std::cin,p); if(!p.empty()) invoke(cmd_godot_project_init,{p}); pause(); }
        else if (c == "5") { invoke(cmd_workspace_status); pause(); }
    }
}

void keening_menu() {
    for (;;) {
        clear_screen();
        std::cout << "=== Keening / Plugin Data ===\n\n"
                  << "  1. Plugin info\n"
                  << "  2. Masters / load order\n"
                  << "  3. Validate plugin\n"
                  << "  4. Export plugin JSON\n"
                  << "  5. Export complete plugin (.km/.kp)\n"
                  << "  6. Export ALL ESM/ESP plugins\n"
                  << "  7. Plugin statistics\n"
                  << "  0. Back\n> ";
        std::string c; std::getline(std::cin,c);
        if(c=="0") return;
        if(c=="1") invoke(cmd_info);
        else if(c=="2") { invoke(cmd_masters); invoke(cmd_load_order); }
        else if(c=="3") invoke(cmd_validate);
        else if(c=="4") invoke(cmd_plugin_json);
        else if(c=="5") invoke(cmd_export_plugin);
        else if(c=="6") invoke(cmd_export_all_plugins);
        else if(c=="7") invoke(cmd_stats);
        else continue;
        pause();
    }
}

void asset_menu() {
    for (;;) {
        clear_screen();
        std::cout << "=== Sunder / Assets ===\n\n"
                  << "  1. Index plugin asset dependencies\n"
                  << "  2. Scan loose/BSA assets (counts by folder/type)\n"
                  << "  3. Import entire BSA (convert in-memory; no raw extraction)\n"
                  << "  4. Import models (NIF + KF)\n"
                  << "  5. Import meshes (NIF → glTF)\n"
                  << "  6. Import animations (KF → anim.gltf)\n"
                  << "  7. Import images (textures/icons/bookart → PNG)\n"
                  << "  8. Get BSA Sound (no raw extraction)\n"
                  << "  9. Copy loose Music + Sound\n"
                  << " 10. Extract raw BSA (explicit)\n"
                  << " 11. List BSA\n"
                  << " 12. Clean raw extraction\n"
                  << "  0. Back\n> ";
        std::string c; std::getline(std::cin,c);
        if(c=="0") return;
        if(c=="1") invoke(cmd_index_assets);
        else if(c=="2") invoke(cmd_scan_assets);
        else if(c=="3") invoke(cmd_get_bsa);
        else if(c=="4") invoke(cmd_get_models);
        else if(c=="5") invoke(cmd_get_meshes);
        else if(c=="6") invoke(cmd_get_animations);
        else if(c=="7") invoke(cmd_get_images);
        else if(c=="8") invoke(cmd_get_sound);
        else if(c=="9") invoke(cmd_get_audio);
        else if(c=="10") invoke(cmd_extract_all);
        else if(c=="11") invoke(cmd_list_bsa);
        else if(c=="12") invoke(cmd_clean_raw);
        else continue;
        pause();
    }
}

void media_menu() {
    for (;;) {
        clear_screen();
        std::cout << "=== Media ===\n\n"
                  << "  1. Convert splash images\n"
                  << "  2. Convert BIK/video → OGV\n"
                  << "  3. Copy music\n"
                  << "  4. Get BSA Sound (no raw extraction)\n"
                  << "  5. Copy loose Music + Sound\n"
                  << "  0. Back\n> ";
        std::string c; std::getline(std::cin,c);
        if(c=="0") return;
        if(c=="1") invoke(cmd_convert_splash);
        else if(c=="2") invoke(cmd_convert_videos);
        else if(c=="3") invoke(cmd_copy_music);
        else if(c=="4") invoke(cmd_get_sound);
        else if(c=="5") invoke(cmd_get_audio);
        else continue;
        pause();
    }
}

void godot_menu() {
#if VIVEC_HAS_WRAITHGUARD
    for (;;) {
        clear_screen();
        auto& s = get_settings(); s.load();
        std::cout << "=== Godot Project Mode ===\n\n"
                  << "Project: " << (s.godot_project_path.empty() ? "(not set; default ./_godot)" : s.godot_project_path) << "\n"
                  << "\n  1. Build complete Godot project (baked)\n"
                  << "  2. Build streamed Godot project\n"
                  << "  3. Build hybrid Godot project\n"
                  << "  4. Export full world (assets + terrain + cells)\n"
                  << "  5. Build cell scenes\n"
                  << "  6. Export terrain\n"
                  << "  7. Export .tres resources\n"
                  << "  8. Verify generated project\n"
                  << "  9. Initialize / set project folder\n"
                  << " 10. Build engine-neutral data\n"
                  << " 11. Build Morrowind GOTY project\n"
                  << "  0. Back\n> ";
        std::string c; std::getline(std::cin,c);
        if(c=="0") return;
        if(c=="1") invoke(cmd_build_all, {"--godot"});
        else if(c=="2") invoke(cmd_build_all, {"--stream"});  // make_context defaults ./_godot
        else if(c=="3") invoke(cmd_build_all, {"--hybrid"});
        else if(c=="4") invoke(cmd_export_world, {"--godot"});
        else if(c=="5") invoke(cmd_export_scene, {"--godot"});
        else if(c=="6") invoke(cmd_export_terrain, {"--godot"});
        else if(c=="7") invoke(cmd_export_tres, {"--godot"});
        else if(c=="8") invoke(cmd_verify, {"--godot"});
        else if(c=="9") { std::cout << "Godot Project path: "; std::string p; std::getline(std::cin,p); if(!p.empty()) invoke(cmd_godot_project_init,{p}); }
        else if(c=="10") invoke(cmd_build_all, {"--engine-data"});
        else if(c=="11") invoke(cmd_build_all, {"--godot", "--goty"});
        else continue;
        pause();
    }
#else
    std::cout << "Wraithguard is not installed in this Vivec build.\n"
              << "Reconfigure with -DENABLE_GODOT=ON to enable Godot Project Mode.\n";
    pause();
#endif
}

} // namespace

int run_tui() {
    for (;;) {
        clear_screen();
        auto& settings = get_settings(); settings.load();
        std::cout << "╔══════════════════════════════════════════════╗\n"
                  << "║              KAGRENAC / VIVEC TUI          ║\n"
                  << "╚══════════════════════════════════════════════╝\n\n"
                  << "Data Files : " << (settings.data_files_path.empty() ? "(not set)" : settings.data_files_path) << "\n"
                  << "Plugin     : " << (settings.working_plugin.empty() ? "(not set)" : settings.working_plugin) << "\n"
                  << "Output     : " << (settings.export_path.empty() ? "./data_files (default)" : settings.export_path) << "\n"
                  << "Wraithguard: " << (VIVEC_HAS_WRAITHGUARD ? "installed" : "not installed") << "\n\n"
                  << "  1. Workspace settings\n"
                  << "  2. Keening / Plugin Data\n"
                  << "  3. Sunder / Assets\n"
                  << "  4. Media\n"
                  << "  5. Wraithguard / Godowind\n"
                  << "  6. Workspace status\n"
                  << "  0. Exit\n\n> ";
        std::string c; if(!std::getline(std::cin,c)) return 0;
        if(c=="0" || c=="q" || c=="Q") return 0;
        if(c=="1") workspace_menu();
        else if(c=="2") keening_menu();
        else if(c=="3") asset_menu();
        else if(c=="4") media_menu();
        else if(c=="5") godot_menu();
        else if(c=="6") { invoke(cmd_workspace_status); pause(); }
    }
}

int cmd_tui(const CommandArgs&) { return run_tui(); }

} // namespace vivec
