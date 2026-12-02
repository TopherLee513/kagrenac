#pragma once

/**
 * @file wraithguard/include/wraithguard/asset_input.hpp
 * @brief File, memory, and JSON input types for Wraithguard asset builders.
 */


#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <vector>
#include <utility>

namespace wraithguard {

enum class InputKind { File, Memory, Json };

struct AssetInput {
    InputKind kind = InputKind::File;
    std::string name;
    std::filesystem::path path;
    std::vector<std::uint8_t> bytes;
    std::string json;

    static AssetInput file(std::filesystem::path p) { AssetInput i; i.kind=InputKind::File; i.path=std::move(p); i.name=i.path.filename().string(); return i; }
    static AssetInput memory(std::string n, std::span<const std::uint8_t> b) { AssetInput i; i.kind=InputKind::Memory; i.name=std::move(n); i.bytes.assign(b.begin(), b.end()); return i; }
    static AssetInput json_data(std::string n, std::string text) { AssetInput i; i.kind=InputKind::Json; i.name=std::move(n); i.json=std::move(text); return i; }
};

} // namespace wraithguard
