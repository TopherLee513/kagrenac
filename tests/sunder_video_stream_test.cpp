#include <sunder/bik_converter.hpp>
#include <sunder/stream.hpp>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

int main(int argc, char** argv) {
    std::string error;
    auto invalid = sunder::stream_bik(
        sunder::stream_bytes(std::vector<std::uint8_t>{'B', 'I', 'K', 'f', 0}), &error);
    if (invalid || error.empty()) {
        std::cerr << "Invalid BIK input was not rejected with a diagnostic\n";
        return 1;
    }

    if (argc < 2) return 0;

    auto video = sunder::stream_bik(argv[1], &error);
    if (!video || !video->good()) {
        std::cerr << "Could not open BIK sample: " << error << '\n';
        return 2;
    }
    const sunder::VideoStreamInfo info = video->info();
    if (info.width <= 0 || info.height <= 0 || info.fps <= 0.0 || info.codec.empty()) {
        std::cerr << "BIK stream metadata is incomplete\n";
        return 3;
    }

    sunder::VideoFrame first;
    if (!video->read_video_frame(first) || first.width != info.width ||
        first.height != info.height ||
        first.rgba.size() != static_cast<std::size_t>(info.width) * info.height * 4u) {
        std::cerr << "BIK decoder did not produce a complete RGBA frame: "
                  << video->last_error() << '\n';
        return 4;
    }

    sunder::VideoFrame second;
    if (!video->read_video_frame(second) || second.rgba.empty() ||
        second.timestamp_sec < first.timestamp_sec) {
        std::cerr << "BIK decoder did not advance video timestamps: "
                  << video->last_error() << '\n';
        return 5;
    }

    if (info.has_audio) {
        sunder::VideoAudioFrame audio;
        if (!video->read_audio_frame(audio) || audio.sample_rate <= 0 || audio.channels <= 0 ||
            audio.samples.empty() || audio.samples.size() % static_cast<std::size_t>(audio.channels) != 0) {
            std::cerr << "BIK decoder did not produce an interleaved audio chunk: "
                      << video->last_error() << '\n';
            return 6;
        }
    }

    if (!video->seek(0.0)) {
        std::cerr << "BIK decoder could not seek to the beginning: " << video->last_error() << '\n';
        return 7;
    }
    sunder::VideoFrame after_seek;
    if (!video->read_video_frame(after_seek) || after_seek.rgba.empty()) {
        std::cerr << "BIK decoder did not resume after seek: " << video->last_error() << '\n';
        return 8;
    }

    if (argc >= 3) {
        sunder::BikConverter converter;
        const std::filesystem::path output_path(argv[2]);
        if (!converter.is_available() ||
            !converter.convert_to_ogv(argv[1], output_path.string())) {
            std::cerr << "BIK-to-OGV conversion failed\n";
            return 9;
        }
        std::ifstream output(output_path, std::ios::binary);
        char signature[4]{};
        output.read(signature, sizeof(signature));
        if (output.gcount() != 4 || std::string(signature, sizeof(signature)) != "OggS") {
            std::cerr << "Converted file does not have an Ogg container header\n";
            return 10;
        }
    }

    std::cout << "Decoded " << info.codec << " " << info.width << 'x' << info.height
              << " at " << info.fps << " fps; audio=" << (info.has_audio ? "yes" : "no")
              << "; timestamps=" << first.timestamp_sec << "s/seeked\n";
    return 0;
}
