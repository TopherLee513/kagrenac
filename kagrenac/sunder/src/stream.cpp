/**
 * @file sunder/src/stream.cpp
 * @brief stream.
 */

// sunder/src/stream.cpp
// Minimal implementations — wire to BSAScanner / ifstream.
#include "sunder/stream.hpp"
#include "sunder/bsa_reader.hpp"
#include "sunder/bik_converter.hpp"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <memory>
#include <vector>

namespace sunder {
namespace {

class FileByteStream : public ByteStream {
public:
    explicit FileByteStream(const std::string& path) {
        f_.open(path, std::ios::binary);
        if (!f_) {
            err_ = "Cannot open: " + path;
            return;
        }
        f_.seekg(0, std::ios::end);
        size_ = static_cast<std::uint64_t>(f_.tellg());
        f_.seekg(0);
    }

    bool good() const override { 
        return f_.good() && err_.empty(); 
    }
    
    std::string last_error() const override { 
        return err_; 
    }
    
    std::uint64_t size() const override { 
        return size_; 
    }
    
    std::uint64_t tell() const override {
        return static_cast<std::uint64_t>(const_cast<std::ifstream&>(f_).tellg());
    }
    
    bool seek(std::uint64_t abs) override {
        f_.clear();
        f_.seekg(static_cast<std::streamoff>(abs));
        return static_cast<bool>(f_);
    }
    
    std::size_t read(void* dst, std::size_t n) override {
        f_.read(reinterpret_cast<char*>(dst), static_cast<std::streamsize>(n));
        return static_cast<std::size_t>(f_.gcount());
    }

private:
    std::ifstream f_;
    std::uint64_t size_ = 0;
    std::string err_;
};

class MemoryByteStream : public ByteStream {
public:
    explicit MemoryByteStream(std::vector<std::uint8_t> data) : data_(std::move(data)) {}
    
    bool good() const override { return true; }
    
    std::string last_error() const override { return {}; }
    
    std::uint64_t size() const override { return data_.size(); }
    
    std::uint64_t tell() const override { return pos_; }
    
    bool seek(std::uint64_t abs) override {
        if (abs > data_.size()) return false;
        pos_ = abs;
        return true;
    }
    
    std::size_t read(void* dst, std::size_t n) override {
        if (pos_ >= data_.size()) return 0;
        const std::size_t avail = static_cast<std::size_t>(data_.size() - pos_);
        const std::size_t take = n < avail ? n : avail;
        std::memcpy(dst, data_.data() + pos_, take);
        pos_ += take;
        return take;
    }

private:
    std::vector<std::uint8_t> data_;
    std::uint64_t pos_ = 0;
};

class Tes3BsaArchive : public BsaArchive {
public:
    bool open(const std::string& bsa_path) override {
        path_ = bsa_path;
        info_ = BSAScanner::scan(bsa_path);
        return info_.num_files > 0;
    }
    
    void close() override { 
        info_ = {}; 
        path_.clear(); 
    }
    
    bool is_open() const override { 
        return info_.num_files > 0; 
    }
    
    std::string last_error() const override { 
        return info_.error; 
    }
    
    std::size_t file_count() const override { 
        return info_.num_files; 
    }
    
    std::vector<std::string> list_files() const override {
        std::vector<std::string> files;
        files.reserve(info_.files.size());
        for (const auto& entry : info_.files) files.push_back(entry.name);
        return files;
    }
    
    bool has_file(const std::string& internal_path) const override {
        const std::string key = tes3::TES3BSAParser::normalize_path(internal_path);
        if (info_.file_index.count(key)) return true;
        std::string slash = key;
        std::replace(slash.begin(), slash.end(), '\\', '/');
        if (info_.file_index.count(slash)) return true;
        return info_.hash_index.count(tes3::TES3BSAParser::hash_path(key)) != 0;
    }
    
    ByteStreamPtr open_entry(const std::string& internal_path) override {
        // Use the directory captured by open(). Rescanning the archive for
        // every texture re-reads the whole BSA header.
        std::vector<uint8_t> data;
        std::unique_ptr<BSAParser> parser;
        if (info_.type == BSAType::TES3) parser = std::make_unique<tes3::TES3BSAParser>();
        else if (info_.type == BSAType::TES4 || info_.type == BSAType::FO3 || info_.type == BSAType::FONV)
            parser = std::make_unique<TES4BSAParser>();
        if (!parser || !parser->extract_file(info_, path_, internal_path, data) || data.empty())
            return nullptr;
        return std::make_unique<MemoryByteStream>(std::move(data));
    }

private:
    std::string path_;
    BSAInfo info_;
};

// Simple BIK video stream that extracts frames using the converter
class BikVideoStream : public VideoStream {
public:
    explicit BikVideoStream(const std::string& path) : path_(path) {
        converter_ = std::make_unique<BikConverter>();
        info_ = converter_->get_info(path);
        if (info_.width > 0 && info_.height > 0) {
            good_ = true;
        }
    }
    
    bool good() const override { return good_; }
    
    std::string last_error() const override { return last_error_; }
    
    VideoStreamInfo info() const override {
        VideoStreamInfo vinfo;
        vinfo.width = info_.width;
        vinfo.height = info_.height;
        vinfo.duration_sec = info_.duration;
        vinfo.codec = info_.video_codec;
        return vinfo;
    }
    
    std::vector<std::uint8_t> next_frame_rgba() override {
        // This is a simplified implementation
        // Full implementation would need FFmpeg integration
        // For now, return empty (EOF)
        return {};
    }

private:
    std::string path_;
    std::unique_ptr<BikConverter> converter_;
    VideoInfo info_;
    bool good_ = false;
    std::string last_error_;
};

} // namespace

std::vector<std::uint8_t> ByteStream::read_all() {
    std::vector<std::uint8_t> out;
    const auto sz = size();
    if (sz > 0) {
        const auto remaining = sz - tell();
        out.resize(static_cast<std::size_t>(remaining));
        read(out.data(), out.size());
        return out;
    }
    std::uint8_t buf[4096];
    while (true) {
        const auto n = read(buf, sizeof buf);
        if (n == 0) break;
        out.insert(out.end(), buf, buf + n);
    }
    return out;
}

std::unique_ptr<BsaArchive> stream_bsa(const std::string& input_path) {
    auto a = std::make_unique<Tes3BsaArchive>();
    if (!a->open(input_path))
        return nullptr;
    return a;
}

ByteStreamPtr stream_bsa_entry(const std::string& bsa_path, const std::string& internal_path) {
    auto data = BSAScanner::extract(bsa_path, internal_path);
    if (data.empty())
        return nullptr;
    return std::make_unique<MemoryByteStream>(std::move(data));
}

ByteStreamPtr stream_file(const std::string& input_path) {
    auto s = std::make_unique<FileByteStream>(input_path);
    if (!s->good())
        return nullptr;
    return s;
}

ByteStreamPtr stream_bytes(std::vector<std::uint8_t> bytes) {
    return std::make_unique<MemoryByteStream>(std::move(bytes));
}

ByteStreamPtr stream_nif(const std::string& input_path) {
    return stream_file(input_path);
}

std::unique_ptr<VideoStream> stream_bik(const std::string& input_path) {
    // Try to create a BIK video stream
    auto stream = std::make_unique<BikVideoStream>(input_path);
    if (!stream->good()) {
        return nullptr;
    }
    return stream;
}

} // namespace sunder
