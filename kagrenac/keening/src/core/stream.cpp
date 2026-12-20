/**
 * @file keening/src/core/stream.cpp
 * @brief stream.
 */

// keening/src/core/stream_stub.cpp
#include "keening/core/stream.hpp"
#include <fstream>

namespace keening {

namespace {

class FileEsmStream : public EsmStream {
public:
    explicit FileEsmStream(std::string path) : m_path(std::move(path)) {
        m_file.open(m_path, std::ios::binary);
        if (!m_file) {
            m_error = "Cannot open: " + m_path;
            return;
        }
        m_file.seekg(0, std::ios::end);
        m_size = static_cast<std::uint64_t>(m_file.tellg());
        m_file.seekg(0);
        m_position = 0;
    }
    bool good() const override { return m_file.good() && m_error.empty(); }
    std::string last_error() const override { return m_error; }
    std::uint64_t size() const override { return m_size; }
    std::uint64_t tell() const override { return m_position; }
    bool seek(std::uint64_t abs) override {
        m_file.clear();
        m_file.seekg(static_cast<std::streamoff>(abs));
        if (!m_file) return false;
        m_position = abs;
        return true;
    }
    std::size_t read(void* dst, std::size_t n) override {
        m_file.read(reinterpret_cast<char*>(dst), static_cast<std::streamsize>(n));
        auto got = static_cast<std::size_t>(m_file.gcount());
        m_position += got;
        return got;
    }
    std::string path() const override { return m_path; }

private:
    std::string m_path;
    mutable std::ifstream m_file;
    std::uint64_t m_size = 0;
    std::uint64_t m_position = 0;
    std::string m_error;
};

class SimplePluginSet : public PluginStreamSet {
public:
    explicit SimplePluginSet(std::vector<EsmStreamPtr> streams, std::vector<std::string> names)
        : m_streams(std::move(streams)), m_names(std::move(names)) {}
    bool good() const override {
        for (const auto& s : m_streams)
            if (!s || !s->good()) return false;
        return !m_streams.empty();
    }
    std::string last_error() const override {
        for (const auto& s : m_streams)
            if (s && !s->last_error().empty()) return s->last_error();
        return m_streams.empty() ? "empty plugin set" : "";
    }
    std::size_t count() const override { return m_streams.size(); }
    EsmStream* at(std::size_t index) override {
        return index < m_streams.size() ? m_streams[index].get() : nullptr;
    }
    EsmStream* by_name(const std::string& filename) override {
        for (std::size_t i = 0; i < m_names.size(); ++i)
            if (m_names[i] == filename) return m_streams[i].get();
        return nullptr;
    }
    std::vector<std::string> names() const override { return m_names; }

private:
    std::vector<EsmStreamPtr> m_streams;
    std::vector<std::string> m_names;
};

} // namespace

EsmStreamPtr stream_esm(const std::string& input_path) {
    auto s = std::make_unique<FileEsmStream>(input_path);
    if (!s->good())
        return nullptr;
    return s;
}

std::unique_ptr<PluginStreamSet> stream_plugins(const std::vector<std::string>& input_paths) {
    std::vector<EsmStreamPtr> streams;
    std::vector<std::string> names;
    for (const auto& p : input_paths) {
        auto s = stream_esm(p);
        if (!s)
            return nullptr;
        names.push_back(p);
        streams.push_back(std::move(s));
    }
    return std::make_unique<SimplePluginSet>(std::move(streams), std::move(names));
}

} // namespace keening
