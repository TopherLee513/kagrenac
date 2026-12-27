/**
 * @file kagrenac/workshop/src/command_loader.cpp
 * @brief command loader.
 */

// kagrenac/workshop/src/command_loader.cpp
#include "vivec/command_loader.hpp"

#include <filesystem>
#include <iostream>

#ifdef __linux__
#include <dlfcn.h>
#endif

#ifdef _WIN32
#include <windows.h>
#endif

namespace fs = std::filesystem;

namespace vivec {

CommandRegistry& CommandRegistry::get() {
    static CommandRegistry instance;
    return instance;
}

void CommandRegistry::register_command(const std::string& name, const CommandInfo& info) {
    m_commands[name] = info;
    std::cout << "[CommandRegistry] Registered: " << name << "\n";
}

void CommandRegistry::unregister_command(const std::string& name) {
    m_commands.erase(name);
}

CommandInfo* CommandRegistry::get_command(const std::string& name) {
    auto it = m_commands.find(name);
    if (it != m_commands.end()) {
        return &it->second;
    }
    return nullptr;
}

std::map<std::string, CommandInfo> CommandRegistry::get_all_commands() const {
    return m_commands;
}

int CommandRegistry::execute(const std::string& name, const std::vector<std::string>& args) {
    auto* cmd = get_command(name);
    if (!cmd) {
        std::cerr << "Unknown command: " << name << "\n";
        return 1;
    }
    return cmd->func(args);
}

bool CommandRegistry::has_command(const std::string& name) const {
    return m_commands.find(name) != m_commands.end();
}

bool CommandRegistry::load_commands_from_library(const std::string& library_path) {
    if (!fs::exists(library_path)) {
        return false;
    }

#ifdef __linux__
    void* handle = dlopen(library_path.c_str(), RTLD_LAZY);
    if (!handle) {
        std::cerr << "Failed to load library: " << dlerror() << "\n";
        return false;
    }

    using InitFunc = void(*)();
    auto init = (InitFunc)dlsym(handle, "register_wraithguard_commands");
    if (init) {
        init();
        m_loaded_libraries.push_back(handle);
        std::cout << "[CommandRegistry] Loaded commands from: " << library_path << "\n";
        return true;
    }

    dlclose(handle);
#endif

#ifdef _WIN32
    HMODULE handle = LoadLibraryA(library_path.c_str());
    if (!handle) {
        std::cerr << "Failed to load library: " << GetLastError() << "\n";
        return false;
    }

    using InitFunc = void(*)();
    auto init = (InitFunc)GetProcAddress(handle, "register_wraithguard_commands");
    if (init) {
        init();
        m_loaded_libraries.push_back((void*)handle);
        std::cout << "[CommandRegistry] Loaded commands from: " << library_path << "\n";
        return true;
    }

    FreeLibrary(handle);
#endif

    return false;
}

void CommandRegistry::load_commands_from_directory(const std::string& directory) {
    if (!fs::exists(directory) || !fs::is_directory(directory)) {
        return;
    }

    for (const auto& entry : fs::directory_iterator(directory)) {
        if (entry.is_regular_file()) {
            std::string ext = entry.path().extension().string();
#ifdef __linux__
            if (ext == ".so") {
#elif _WIN32
            if (ext == ".dll") {
#endif
                load_commands_from_library(entry.path().string());
            }
        }
    }
}

} // namespace vivec