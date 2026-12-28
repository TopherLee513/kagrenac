/**
 * @file sunder/include/sunder/stream.hpp
 * @brief stream.
 */

// sunder/include/sunder/stream.hpp
// Stream APIs: open once, read chunks or whole payload. Decode-on-the-fly friendly.
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace sunder {

/** Abstract read stream (file, BSA entry, or decoded media). */
class ByteStream {
public:
    virtual ~ByteStream() = default;

    virtual bool good() const = 0;
    virtual std::string last_error() const = 0;

    /** Total size if known, else 0. */
    virtual std::uint64_t size() const = 0;
    virtual std::uint64_t tell() const = 0;
    virtual bool seek(std::uint64_t abs_offset) = 0;

    /** Read up to n bytes into dst. Returns bytes read (0 = EOF or error). */
    virtual std::size_t read(void* dst, std::size_t n) = 0;

    /** Convenience: read entire remaining payload. */
    std::vector<std::uint8_t> read_all();
};

using ByteStreamPtr = std::unique_ptr<ByteStream>;

// ---------------------------------------------------------------------------
// BSA
// ---------------------------------------------------------------------------

/**
 * Mount a BSA for random access by internal path.
 * stream_bsa("Morrowind.bsa") returns a handle; then open_entry("meshes\\x.nif").
 */
class BsaArchive {
public:
    virtual ~BsaArchive() = default;
    virtual bool open(const std::string& bsa_path) = 0;
    virtual void close() = 0;
    virtual bool is_open() const = 0;
    virtual std::string last_error() const = 0;
    virtual std::size_t file_count() const = 0;
    virtual std::vector<std::string> list_files() const = 0;
    virtual bool has_file(const std::string& internal_path) const = 0;
    /** Stream one entry (does not load whole file until read). */
    virtual ByteStreamPtr open_entry(const std::string& internal_path) = 0;
};

std::unique_ptr<BsaArchive> stream_bsa(const std::string& input_path);

/** One-shot: open BSA entry as stream (archive stays alive via shared ownership). */
ByteStreamPtr stream_bsa_entry(const std::string& bsa_path, const std::string& internal_path);

// ---------------------------------------------------------------------------
// Loose files
// ---------------------------------------------------------------------------

ByteStreamPtr stream_file(const std::string& input_path);
/** Wrap already-read bytes as a seekable stream. */
ByteStreamPtr stream_bytes(std::vector<std::uint8_t> bytes);

// ---------------------------------------------------------------------------
// Media / mesh (decode may be lazy or full-buffer depending on backend)
// ---------------------------------------------------------------------------

/** BIK as sequential frame/audio stream. Backend may require FFmpeg. */
struct VideoStreamInfo {
    int width = 0;
    int height = 0;
    double fps = 0.0;
    double duration_sec = 0.0;
    std::string codec;
    bool has_audio = false;
    int audio_sample_rate = 0;
    int audio_channels = 0;
};

struct VideoFrame {
    std::vector<std::uint8_t> rgba;
    int width = 0;
    int height = 0;
    double timestamp_sec = 0.0;
};

struct VideoAudioFrame {
    // Interleaved float PCM, normalized to [-1, 1].
    std::vector<float> samples;
    int sample_rate = 0;
    int channels = 0;
    double timestamp_sec = 0.0;
};

class VideoStream {
public:
    virtual ~VideoStream() = default;
    virtual bool good() const = 0;
    virtual std::string last_error() const = 0;
    virtual VideoStreamInfo info() const = 0;
    /** Decode the next video frame as RGBA. False means EOF or decoder error. */
    virtual bool read_video_frame(VideoFrame& frame) = 0;
    /** Pull the next decoded audio chunk, if present. */
    virtual bool read_audio_frame(VideoAudioFrame& frame) { (void)frame; return false; }
    /** Seek to a presentation timestamp. Returns false if the backend cannot seek. */
    virtual bool seek(double timestamp_sec) { (void)timestamp_sec; return false; }
    /** Compatibility helper for callers that only need pixels. */
    virtual std::vector<std::uint8_t> next_frame_rgba() {
        VideoFrame frame;
        if (!read_video_frame(frame)) return {};
        return std::move(frame.rgba);
    }
};

std::unique_ptr<VideoStream> stream_bik(const std::string& input_path);
std::unique_ptr<VideoStream> stream_bik(const std::string& input_path, std::string* error);
std::unique_ptr<VideoStream> stream_bik(ByteStreamPtr input, std::string* error = nullptr);

/** NIF as stream of raw file bytes (parse separately) or future node iterator. */
ByteStreamPtr stream_nif(const std::string& input_path);

} // namespace sunder
