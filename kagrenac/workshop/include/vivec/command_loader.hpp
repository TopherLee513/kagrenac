/**
 * @file kagrenac/workshop/include/vivec/command_loader.hpp
 * @brief Command registration and dispatch support for Vivec.
 */

// kagrenac/workshop/include/vivec/command_loader.hpp
#pragma once

#include <string>
#include <vector>
#include <functional>
#include <map>
#include <memory>

namespace vivec {

// Command function signature
using CommandFunc = std::function<int(const std::vector<std::string>&)>;

struct CommandInfo {
    std::string name;
    std::string description;
    std::string usage;
    CommandFunc func;
    bool is_hidden = false;
};

class CommandRegistry {
public:
    static CommandRegistry& get();
    
    void register_command(const std::string& name, const CommandInfo& info);
    void unregister_command(const std::string& name);
    CommandInfo* get_command(const std::string& name);
    std::map<std::string, CommandInfo> get_all_commands() const;
    int execute(const std::string& name, const std::vector<std::string>& args);
    bool has_command(const std::string& name) const;
    bool load_commands_from_library(const std::string& library_path);
    void load_commands_from_directory(const std::string& directory);

private:
    CommandRegistry() = default;
    std::map<std::string, CommandInfo> m_commands;
    std::vector<void*> m_loaded_libraries;
};

// Macro for easy command registration
#define REGISTER_COMMAND(name, description, usage, func) \
    static bool _registered_##name = []() { \
        vivec::CommandRegistry::get().register_command(#name, { \
            #name, description, usage, func, false \
        }); \
        return true; \
    }();

} // namespace vivec