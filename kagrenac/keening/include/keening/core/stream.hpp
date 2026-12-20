/**
 * @file keening/include/keening/core/stream.hpp
 * @brief stream.
 */

// keening/include/keening/core/stream.hpp
// Byte-level access to plugin files. No record semantics.
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace keening {

/** Sequential / random byte access over one plugin file. */
class EsmStream {
public:
    virtual ~EsmStream() = default;
    virtual bool good() const = 0;
    virtual std::string last_error() const = 0;
    virtual std::uint64_t size() const = 0;
    virtual std::uint64_t tell() const = 0;
    virtual bool seek(std::uint64_t abs) = 0;
    virtual std::size_t read(void* dst, std::size_t n) = 0;
    virtual std::string path() const = 0;
};

using EsmStreamPtr = std::unique_ptr<EsmStream>;

EsmStreamPtr stream_esm(const std::string& input_path);

/** Ordered set of open plugin streams (for multi-master load order). */
class PluginStreamSet {
public:
    virtual ~PluginStreamSet() = default;
    virtual bool good() const = 0;
    virtual std::string last_error() const = 0;
    virtual std::size_t count() const = 0;
    virtual EsmStream* at(std::size_t index) = 0;
    virtual EsmStream* by_name(const std::string& filename) = 0;
    virtual std::vector<std::string> names() const = 0;
};

std::unique_ptr<PluginStreamSet> stream_plugins(const std::vector<std::string>& input_paths);

} // namespace keening
