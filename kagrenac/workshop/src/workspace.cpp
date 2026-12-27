/**
 * @file kagrenac/workshop/src/workspace.cpp
 * @brief workspace.
 */

// kagrenac/workshop/src/workspace.cpp
#include "vivec/workspace.hpp"

#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

namespace vivec {

namespace fs = std::filesystem;
using json = nlohmann::json;

Workspace& Workspace::instance() {
    static Workspace inst;
    return inst;
}

fs::path Workspace::config_path() {
    // Prefer local .vivec_workspace.json next to cwd for portability
    return fs::current_path() / ".vivec_workspace.json";
}

bool Workspace::load() {
    auto path = config_path();
    if (!fs::exists(path)) {
        cfg_ = WorkspaceConfig{};
        return true;
    }

    std::ifstream in(path);
    if (!in) {
        std::cerr << "[vivec] Failed to open workspace: " << path << "\n";
        return false;
    }

    const std::string text((std::istreambuf_iterator<char>(in)),
                           std::istreambuf_iterator<char>());
    json j = json::parse(text, nullptr, false);
    if (j.is_discarded() || !j.is_object()) {
        std::cerr << "[vivec] Failed to parse workspace: " << path << "\n";
        return false;
    }

    cfg_.data_files_root    = j.value("data_files_root", "");
    cfg_.export_root        = j.value("export_root", "");
    cfg_.active_plugin      = j.value("active_plugin", "");
    cfg_.godot_project_root = j.value("godot_project_root", "");
    if (j.contains("recent_plugins") && j["recent_plugins"].is_array()) {
        cfg_.recent_plugins.clear();
        for (const auto& v : j["recent_plugins"]) {
            if (v.is_string()) cfg_.recent_plugins.push_back(v.get<std::string>());
        }
    }
    return true;
}

bool Workspace::save() const {
    json j;
    j["data_files_root"]    = cfg_.data_files_root;
    j["export_root"]        = cfg_.export_root;
    j["active_plugin"]      = cfg_.active_plugin;
    j["godot_project_root"] = cfg_.godot_project_root;
    j["recent_plugins"]     = cfg_.recent_plugins;

    std::ofstream out(config_path());
    if (!out) {
        std::cerr << "[vivec] Failed to open workspace for writing: " << config_path() << "\n";
        return false;
    }
    out << j.dump(2, ' ', true, json::error_handler_t::replace) << "\n";
    return static_cast<bool>(out);
}

void Workspace::set_data_files(const std::string& path) {
    cfg_.data_files_root = fs::absolute(path).string();
}

void Workspace::set_export_root(const std::string& path) {
    cfg_.export_root = fs::absolute(path).string();
}

void Workspace::set_active_plugin(const std::string& name) {
    cfg_.active_plugin = name;
    // maintain recent list
    auto& r = cfg_.recent_plugins;
    r.erase(std::remove(r.begin(), r.end(), name), r.end());
    r.insert(r.begin(), name);
    if (r.size() > 16) r.resize(16);
}

void Workspace::set_godot_project(const std::string& path) {
    cfg_.godot_project_root = fs::absolute(path).string();
}

std::vector<std::string> Workspace::list_plugins() const {
    std::vector<std::string> out;
    if (!cfg_.valid()) return out;
    std::error_code ec;
    for (auto& p : fs::directory_iterator(cfg_.data_files_root, ec)) {
            if (!p.is_regular_file()) continue;
            auto ext = p.path().extension().string();
            for (char& c : ext) c = static_cast<char>(tolower(c));
            if (ext == ".esm" || ext == ".esp" || ext == ".omwaddon")
                out.push_back(p.path().filename().string());
        }
        std::sort(out.begin(), out.end());
    return out;
}

std::optional<std::string> Workspace::resolve_plugin_path(const std::string& name_or_path) const {
    fs::path p(name_or_path);
    if (p.is_absolute() && fs::exists(p))
        return p.string();
    if (!cfg_.data_files_root.empty()) {
        fs::path candidate = fs::path(cfg_.data_files_root) / name_or_path;
        if (fs::exists(candidate))
            return candidate.string();
    }
    if (fs::exists(p))
        return fs::absolute(p).string();
    return std::nullopt;
}

} // namespace vivec
