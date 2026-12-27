/**
 * @file kagrenac/workshop/src/gui.cpp
 * @brief Raylib desktop interface for the shared Vivec command handlers.
 */
#include <raylib.h>
#include <vivec/commands.hpp>
#include <vivec/utils.hpp>

#include <algorithm>
#include <cstdio>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace {
using namespace vivec;

enum class Page { Workspace, Plugin, Assets, Media, Godot };
struct Action { const char* label; CommandFunction command; std::vector<std::string> args = {}; };

Page page = Page::Workspace;
std::string log_text = "Kagrenac / Vivec desktop GUI\nSelect a workspace or command.\n";
std::string fields[4];
int active_field = -1;
bool browse_requested = false;
bool output_browse_requested = false;

struct PendingCommand {
    CommandFunction command = nullptr;
    std::vector<std::string> args;
    std::string label;
    bool refresh = false;
};
PendingCommand pending;

class StreamCapture {
public:
    StreamCapture() : old_out_(std::cout.rdbuf(buffer_.rdbuf())), old_err_(std::cerr.rdbuf(buffer_.rdbuf())) {}
    ~StreamCapture() { std::cout.rdbuf(old_out_); std::cerr.rdbuf(old_err_); }
    std::string take() { return buffer_.str(); }
private:
    std::ostringstream buffer_;
    std::streambuf* old_out_;
    std::streambuf* old_err_;
};

int run(CommandFunction command, const std::vector<std::string>& values = {}) {
    std::vector<char*> argv;
    argv.reserve(values.size());
    for (const auto& value : values) argv.push_back(const_cast<char*>(value.c_str()));
    CommandArgs args(static_cast<int>(argv.size()), argv.empty() ? nullptr : argv.data());
    StreamCapture capture;
    const int result = command(args);
    std::string output = capture.take();
    std::replace(output.begin(), output.end(), '\r', '\n');
    if (!output.empty()) log_text += output;
    log_text += result == 0 ? "\n[completed]\n" : "\n[command failed: " + std::to_string(result) + "]\n";
    if (log_text.size() > 24000) log_text.erase(0, log_text.size() - 24000);
    return result;
}

bool button(Rectangle rect, const char* label, bool selected = false) {
    const Vector2 mouse = GetMousePosition();
    const bool hover = CheckCollisionPointRec(mouse, rect);
    DrawRectangleRec(rect, selected ? Color{47, 91, 116, 255} : hover ? Color{58, 67, 78, 255} : Color{38, 44, 52, 255});
    DrawRectangleLinesEx(rect, 1.0f, Color{74, 84, 96, 255});
    DrawText(label, static_cast<int>(rect.x + 12), static_cast<int>(rect.y + 12), 17, RAYWHITE);
    return hover && IsMouseButtonReleased(MOUSE_BUTTON_LEFT);
}

void queue_command(CommandFunction command, std::vector<std::string> args, std::string label, bool refresh = false) {
    pending.command = command;
    pending.args = std::move(args);
    pending.label = std::move(label);
    pending.refresh = refresh;
}

void draw_loading(const std::string& label) {
    BeginDrawing();
    ClearBackground(Color{18, 21, 26, 255});
    DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), Color{8, 10, 14, 230});
    const std::string title = "Loading";
    const int title_width = MeasureText(title.c_str(), 32);
    DrawText(title.c_str(), (GetScreenWidth() - title_width) / 2, GetScreenHeight() / 2 - 36, 32, RAYWHITE);
    const std::string detail = label.empty() ? "Working..." : label;
    const int detail_width = MeasureText(detail.c_str(), 18);
    DrawText(detail.c_str(), (GetScreenWidth() - detail_width) / 2, GetScreenHeight() / 2 + 12, 18, Color{190, 198, 208, 255});
    EndDrawing();
}

std::string pick_directory(const char* title) {
    const std::string zenity_command = std::string("zenity --file-selection --directory --title='") + title + "' 2>/dev/null";
    const std::string kdialog_command = std::string("kdialog --getexistingdirectory \"$HOME\" --title '") + title + "' 2>/dev/null";
    const char* commands[] = {zenity_command.c_str(), kdialog_command.c_str()};
    for (const char* command : commands) {
        FILE* pipe = popen(command, "r");
        if (!pipe) continue;
        std::string picked;
        char buffer[1024];
        while (std::fgets(buffer, sizeof(buffer), pipe)) picked += buffer;
        const int status = pclose(pipe);
        while (!picked.empty() && (picked.back() == '\n' || picked.back() == '\r')) picked.pop_back();
        if (status == 0 && !picked.empty()) return picked;
    }
    log_text += "\nNo folder picker available. Install zenity or kdialog, or type the folder path.\n";
    return {};
}

const std::vector<Action>& actions_for(Page selected) {
    static const std::vector<Action> plugin = {
        {"Plugin info", cmd_info}, {"Masters", cmd_masters}, {"Load order", cmd_load_order},
        {"Validate", cmd_validate}, {"Export plugin binary", cmd_export_plugin}, {"Plugin statistics", cmd_stats},
        {"Export JSON", cmd_plugin_json}, {"Export manifest", cmd_manifest}
    };
    static const std::vector<Action> assets = {
        {"Index assets", cmd_index_assets}, {"Scan assets", cmd_scan_assets}, {"Resolve BSA", cmd_get_bsa},
        {"Extract all", cmd_extract_all}, {"Get meshes", cmd_get_meshes}, {"NIF batch", cmd_convert_nif_batch},
        {"Get textures", cmd_get_textures}, {"Get sound", cmd_get_sound}, {"Get animations", cmd_get_animations},
        {"Copy loose audio", cmd_get_audio}
    };
    static const std::vector<Action> media = {
        {"Convert splash", cmd_convert_splash}, {"Convert videos", cmd_convert_videos},
        {"Copy music", cmd_copy_music}, {"Copy sound", cmd_copy_sound}
    };
    static const std::vector<Action> godot = {
        {"Build baked project", cmd_build_all, {"--godot"}},
        {"Build GOTY project", cmd_build_all, {"--godot", "--goty"}},
        {"Build streamed project", cmd_build_all, {"--stream"}},
        {"Build hybrid project", cmd_build_all, {"--hybrid"}},
        {"Export full world", cmd_export_world, {"--godot"}},
        {"Build cell scenes", cmd_export_scene, {"--godot"}},
        {"Export terrain", cmd_export_terrain, {"--godot"}},
        {"Export .tres", cmd_export_tres, {"--godot"}},
        {"Verify project", cmd_verify, {"--godot"}},
        {"Engine-neutral data", cmd_build_all, {"--engine-data"}}
    };
    static const std::vector<Action> empty;
    switch (selected) {
        case Page::Plugin: return plugin;
        case Page::Assets: return assets;
        case Page::Media: return media;
        case Page::Godot: return godot;
        default: return empty;
    }
}

void refresh_workspace() {
    auto& settings = get_settings();
    settings.load();
    fields[0] = settings.data_files_path;
    fields[1] = settings.working_plugin;
    fields[2] = settings.export_path.empty() ? "./data_files" : settings.export_path;
    fields[3] = settings.godot_project_path;
}

void update_input() {
    if (active_field < 0) return;
    int codepoint = GetCharPressed();
    while (codepoint > 0) {
        if (codepoint >= 32 && codepoint < 127 && fields[active_field].size() < 512)
            fields[active_field].push_back(static_cast<char>(codepoint));
        codepoint = GetCharPressed();
    }
    if (IsKeyPressed(KEY_BACKSPACE) && !fields[active_field].empty()) fields[active_field].pop_back();
    if (IsKeyPressed(KEY_ENTER)) {
        switch (active_field) {
            case 0: queue_command(cmd_workspace_use, {fields[0]}, "Opening Data Files", true); break;
            case 1: queue_command(cmd_workspace_use, {fields[1]}, "Setting the working plugin", true); break;
            case 2: queue_command(cmd_set_export, {fields[2]}, "Setting the output data_files folder", true); break;
            case 3: queue_command(cmd_godot_project_init, {fields[3]}, "Preparing the Godot project", true); break;
        }
        active_field = -1;
    }
    if (IsKeyPressed(KEY_ESCAPE)) active_field = -1;
}

void draw_workspace() {
    const char* labels[] = {"Source Data Files", "Working plugin", "Output data_files folder", "Godot project (default ./_godot)"};
    const int y_positions[] = {130, 240, 350, 460};
    for (int i = 0; i < 4; ++i) {
        DrawText(labels[i], 250, y_positions[i] - 26, 17, Color{190, 198, 208, 255});
        const float box_width = (i == 0 || i == 2) ? 300.0f : 420.0f;
        Rectangle box{250.0f, static_cast<float>(y_positions[i]), box_width, 44.0f};
        DrawRectangleRec(box, active_field == i ? Color{48, 56, 66, 255} : Color{30, 35, 41, 255});
        DrawRectangleLinesEx(box, 1.0f, active_field == i ? SKYBLUE : Color{74, 84, 96, 255});
        const std::string shown = fields[i].empty() ? "Click to enter path or plugin name" : fields[i];
        DrawText(shown.c_str(), 262, y_positions[i] + 13, 15, fields[i].empty() ? GRAY : RAYWHITE);
        if (active_field == i) DrawText("Enter: save   Esc: cancel", 480, y_positions[i] + 50, 13, SKYBLUE);
        if (active_field < 0 && CheckCollisionPointRec(GetMousePosition(), box) && IsMouseButtonReleased(MOUSE_BUTTON_LEFT))
            active_field = i;
        if ((i == 0 || i == 2) && button(Rectangle{560.0f, static_cast<float>(y_positions[i]), 110.0f, 44.0f}, "Browse")) {
            if (i == 0) browse_requested = true;
            else output_browse_requested = true;
        }
    }
    DrawText("Edit a field, then press Enter. Workspace settings are shared with vivec and the TUI.",
             250, 570, 15, Color{170, 179, 190, 255});
}

void draw_logs() {
    Rectangle panel{700.0f, 105.0f, 670.0f, 735.0f};
    DrawRectangleRec(panel, Color{24, 28, 33, 255});
    DrawRectangleLinesEx(panel, 1.0f, Color{67, 76, 87, 255});
    DrawText("Command output", 720, 120, 19, RAYWHITE);
    std::vector<std::string> lines;
    std::istringstream input(log_text);
    std::string line;
    while (std::getline(input, line)) {
        if (line.empty()) lines.emplace_back();
        while (line.size() > 82) {
            lines.push_back(line.substr(0, 82));
            line.erase(0, 82);
        }
        lines.push_back(line);
    }
    const int visible = 39;
    const size_t start = lines.size() > visible ? lines.size() - visible : 0;
    int y = 157;
    for (size_t i = start; i < lines.size(); ++i, y += 17)
        DrawText(lines[i].c_str(), 720, y, 14, Color{205, 211, 219, 255});
}

} // namespace

int main() {
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);
    InitWindow(1400, 900, "Kagrenac / Vivec");
    SetTargetFPS(60);
    refresh_workspace();
    const char* pages[] = {"Workspace", "Plugin", "Assets", "Media", "Godot project"};

    while (!WindowShouldClose()) {
        if (pending.command) {
            draw_loading(pending.label);
            run(pending.command, pending.args);
            if (pending.refresh) refresh_workspace();
            pending = {};
        }
        if (browse_requested) {
            browse_requested = false;
            draw_loading("Choose the Data Files folder");
            const std::string picked = pick_directory("Source Data Files");
            if (!picked.empty()) {
                fields[0] = picked;
                queue_command(cmd_workspace_use, {picked}, "Opening Data Files", true);
            }
        }
        if (output_browse_requested) {
            output_browse_requested = false;
            draw_loading("Choose the output data_files folder");
            const std::string picked = pick_directory("Output data_files folder");
            if (!picked.empty()) {
                fields[2] = picked;
                queue_command(cmd_set_export, {picked}, "Setting the output data_files folder", true);
            }
        }
        update_input();
        BeginDrawing();
        ClearBackground(Color{18, 21, 26, 255});
        DrawText("KAGRENAC  /  VIVEC", 28, 24, 27, RAYWHITE);
        DrawText("TES data, asset conversion, and Godot project tools", 29, 59, 15, Color{158, 170, 184, 255});

        for (int i = 0; i < 5; ++i) {
            Rectangle rect{25.0f, 112.0f + i * 58.0f, 195.0f, 44.0f};
            if (button(rect, pages[i], static_cast<int>(page) == i)) {
                page = static_cast<Page>(i);
                active_field = -1;
                if (page == Page::Workspace) refresh_workspace();
            }
        }

        if (page == Page::Workspace) {
            draw_workspace();
        } else {
            const auto& actions = actions_for(page);
            for (size_t i = 0; i < actions.size(); ++i) {
                const int col = static_cast<int>(i % 2);
                const int row = static_cast<int>(i / 2);
                Rectangle rect{250.0f + col * 210.0f, 125.0f + row * 58.0f, 198.0f, 44.0f};
                if (button(rect, actions[i].label))
                    queue_command(actions[i].command, actions[i].args, actions[i].label);
            }
        }
        draw_logs();
        EndDrawing();
    }
    CloseWindow();
    return 0;
}
