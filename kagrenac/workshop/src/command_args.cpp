/**
 * @file kagrenac/workshop/src/command_args.cpp
 * @brief Parse shared command arguments for the CLI, TUI, and GUI.
 */
#include <vivec/commands.hpp>
#include <vivec/command_aliases.hpp>

namespace vivec {

CommandArgs::CommandArgs(int argc, char** argv) {
    for (int i = 0; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg.size() > 2 && arg[0] == '-' && arg[1] == '-') {
            std::string key = normalize_command(arg.substr(2));
            if (i + 1 < argc && argv[i + 1][0] != '-') {
                flags[key] = argv[++i];
                flags["--" + key] = flags[key];
            } else {
                flags[key] = "";
                flags["--" + key] = "";
            }
        } else if (arg.size() > 1 && arg[0] == '-' && arg[1] != '-') {
            flags[arg] = "";
        } else {
            args.push_back(arg);
        }
    }
}

bool CommandArgs::has_flag(const std::string& flag) const {
    std::string key = flag;
    while (!key.empty() && key[0] == '-') key.erase(0, 1);
    key = normalize_command(key);
    if (flags.find(key) != flags.end() || flags.find("--" + key) != flags.end()) return true;
    for (const auto& arg : args) {
        if (arg.size() < 3 || arg[0] != '-' || arg[1] != '-') continue;
        std::string candidate = normalize_command(arg.substr(2));
        const auto equals = candidate.find('=');
        if (equals != std::string::npos) candidate.resize(equals);
        if (candidate == key) return true;
    }
    return false;
}

std::string CommandArgs::get_value(const std::string& flag, const std::string& default_value) const {
    std::string key = flag;
    while (!key.empty() && key[0] == '-') key.erase(0, 1);
    key = normalize_command(key);
    auto found = flags.find(key);
    if (found != flags.end()) return found->second;
    found = flags.find("--" + key);
    if (found != flags.end()) return found->second;
    for (size_t i = 0; i < args.size(); ++i) {
        const auto& arg = args[i];
        if (arg.size() < 3 || arg[0] != '-' || arg[1] != '-') continue;
        std::string candidate = normalize_command(arg.substr(2));
        const auto equals = candidate.find('=');
        if (equals != std::string::npos) {
            if (candidate.substr(0, equals) == key) return candidate.substr(equals + 1);
            continue;
        }
        if (candidate == key) {
            if (i + 1 < args.size() && (args[i + 1].empty() || args[i + 1][0] != '-')) return args[i + 1];
            return {};
        }
    }
    return default_value;
}

} // namespace vivec
