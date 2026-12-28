#include <sunder/kf_converter.hpp>
#include <sunder/nif_document.hpp>
#include <sunder/stream.hpp>

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iomanip>
#include <map>
#include <string>
#include <vector>

namespace {

std::string lower(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    return value;
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cout << "Skipped retail KF audit; pass one or more TES4+ mesh BSAs.\n";
        return 0;
    }

    const bool entry_filter = argc >= 4 && std::string(argv[1]) == "--entry";
    const std::string wanted_entry = entry_filter ? lower(argv[2]) : std::string{};
    const int first_archive = entry_filter ? 3 : 1;
    if (first_archive >= argc) {
        std::cerr << "Pass a BSA after --entry <path>.\n";
        return 1;
    }

    std::size_t total = 0;
    std::size_t parsed_count = 0;
    std::size_t unsupported_channels = 0;
    std::size_t parsed_spline_tracks = 0;
    std::size_t parsed_float_tracks = 0;
    std::size_t parsed_bool_tracks = 0;
    std::size_t parsed_point3_tracks = 0;
    std::size_t parsed_spline_float_tracks = 0;
    std::size_t parsed_spline_point3_tracks = 0;
    std::map<std::string, std::size_t> unsupported_reasons;
    std::map<std::string, std::size_t> failures;
    std::map<std::string, std::vector<std::string>> failure_samples;
    for (int archive_index = first_archive; archive_index < argc; ++archive_index) {
        const std::string archive_path = argv[archive_index];
        auto archive = sunder::stream_bsa(archive_path);
        if (!archive || !archive->open(archive_path)) {
            std::cerr << "Could not open KF archive: " << archive_path << '\n';
            return 1;
        }
        const auto paths = archive->list_files();
        std::size_t archive_total = 0;
        std::size_t archive_parsed = 0;
        std::size_t archive_clips = 0;
        std::size_t archive_unsupported = 0;
        std::size_t archive_spline_tracks = 0;
        std::size_t archive_float_tracks = 0;
        std::size_t archive_bool_tracks = 0;
        std::size_t archive_point3_tracks = 0;
        std::size_t archive_spline_float_tracks = 0;
        std::size_t archive_spline_point3_tracks = 0;
        for (const auto& path : paths) {
            if (!lower(path).ends_with(".kf")) continue;
            if (entry_filter && lower(path) != wanted_entry) continue;
            ++total;
            ++archive_total;
            auto stream = archive->open_entry(path);
            if (!stream || !stream->good()) {
                ++failures["archive entry read failed"];
                continue;
            }
            sunder::KFInfo info;
            sunder::KFConverter converter;
            const auto bytes = stream->read_all();
            if (!converter.parse(bytes, info)) {
                const auto reason = converter.last_error();
                const auto key = reason.empty() ? "unknown parse error" : reason;
                ++failures[key];
                auto& samples = failure_samples[key];
                if (samples.size() < 6)
                    samples.push_back(path + " [version=" + std::to_string(info.version_number) + "]");
                if (entry_filter) {
                    sunder::nif::Document document;
                    std::string document_error;
                    if (document.parse(bytes, document_error)) {
                        const auto& raw = document.data();
                        for (const auto& block : document.blocks()) {
                            if (block.type != "NiTransformData" && block.type != "NiControllerSequence")
                                continue;
                            std::cout << "block " << block.index << ' ' << block.type
                                      << " size=" << block.data_size << " bytes=";
                            const auto end = std::min(block.data_end, block.data_offset + 48);
                            for (auto offset = block.data_offset; offset < end; ++offset) {
                                std::cout << std::hex << std::setw(2) << std::setfill('0')
                                          << static_cast<unsigned>(raw[offset]);
                                if (offset + 1 < end) std::cout << ' ';
                            }
                            std::cout << std::dec << '\n';
                        }
                    }
                }
                continue;
            }
            ++parsed_count;
            ++archive_parsed;
            archive_clips += info.animations.empty() ? 1 : info.animations.size();
            unsupported_channels += info.unsupported_channel_count;
            archive_unsupported += info.unsupported_channel_count;
            for (const auto& animation : info.animations) {
                parsed_spline_tracks += animation.spline_tracks.size();
                archive_spline_tracks += animation.spline_tracks.size();
                parsed_float_tracks += animation.float_tracks.size();
                archive_float_tracks += animation.float_tracks.size();
                parsed_bool_tracks += animation.bool_tracks.size();
                archive_bool_tracks += animation.bool_tracks.size();
                parsed_point3_tracks += animation.point3_tracks.size();
                archive_point3_tracks += animation.point3_tracks.size();
                parsed_spline_float_tracks += animation.spline_float_tracks.size();
                archive_spline_float_tracks += animation.spline_float_tracks.size();
                parsed_spline_point3_tracks += animation.spline_point3_tracks.size();
                archive_spline_point3_tracks += animation.spline_point3_tracks.size();
            }
            if (info.animations.empty()) {
                parsed_spline_tracks += info.spline_tracks.size();
                archive_spline_tracks += info.spline_tracks.size();
                parsed_float_tracks += info.float_tracks.size();
                archive_float_tracks += info.float_tracks.size();
                parsed_bool_tracks += info.bool_tracks.size();
                archive_bool_tracks += info.bool_tracks.size();
                parsed_point3_tracks += info.point3_tracks.size();
                archive_point3_tracks += info.point3_tracks.size();
                parsed_spline_float_tracks += info.spline_float_tracks.size();
                archive_spline_float_tracks += info.spline_float_tracks.size();
                parsed_spline_point3_tracks += info.spline_point3_tracks.size();
                archive_spline_point3_tracks += info.spline_point3_tracks.size();
            }
            for (const auto& [reason, count] : info.unsupported_channel_reasons)
                unsupported_reasons[reason] += count;
            if (entry_filter && (!info.spline_tracks.empty() || !info.float_tracks.empty() ||
                !info.bool_tracks.empty() || !info.point3_tracks.empty() || !info.spline_float_tracks.empty() ||
                !info.spline_point3_tracks.empty() ||
                std::any_of(info.animations.begin(), info.animations.end(), [](const auto& animation) {
                    return !animation.spline_tracks.empty() || !animation.float_tracks.empty() ||
                        !animation.bool_tracks.empty() || !animation.point3_tracks.empty() ||
                        !animation.spline_float_tracks.empty() || !animation.spline_point3_tracks.empty();
                }))) {
                const auto output = std::filesystem::temp_directory_path() / "kagrenac-retail-kf-audit.gltf";
                if (!converter.to_gltf(info, output.string())) {
                    std::cerr << "Multi-clip glTF export failed for " << path << ": "
                              << converter.last_error() << '\n';
                    return 3;
                }
                std::ifstream exported(output, std::ios::binary);
                const std::string json((std::istreambuf_iterator<char>(exported)), {});
                std::filesystem::remove(output);
                if (json.find("\"spline_tracks\"") == std::string::npos ||
                    (parsed_spline_tracks != 0 &&
                     json.find("\"translation_control_points\"") == std::string::npos) ||
                    (parsed_float_tracks != 0 && json.find("\"float_tracks\"") == std::string::npos) ||
                    (parsed_bool_tracks != 0 && json.find("\"bool_tracks\"") == std::string::npos) ||
                    (parsed_point3_tracks != 0 && json.find("\"point3_tracks\"") == std::string::npos) ||
                    (parsed_spline_float_tracks != 0 &&
                     json.find("\"spline_float_tracks\"") == std::string::npos) ||
                    (parsed_spline_point3_tracks != 0 &&
                     json.find("\"spline_point3_tracks\"") == std::string::npos)) {
                    std::cerr << "KF auxiliary track data missing from glTF extras for " << path << '\n';
                    return 5;
                }
                std::cout << "KF auxiliary track extras verified: " << path << '\n';
            }
            if (entry_filter && info.animations.size() > 1) {
                const auto output = std::filesystem::temp_directory_path() / "kagrenac-retail-kf-audit.gltf";
                if (!converter.to_gltf(info, output.string())) {
                    std::cerr << "Multi-clip glTF export failed for " << path << ": "
                              << converter.last_error() << '\n';
                    return 3;
                }
                std::ifstream exported(output, std::ios::binary);
                const std::string json((std::istreambuf_iterator<char>(exported)), {});
                std::filesystem::remove(output);
                std::size_t exported_clips = 0;
                for (std::size_t position = 0;
                     (position = json.find("\"samplers\"", position)) != std::string::npos;
                     position += 9) ++exported_clips;
                if (exported_clips != info.animations.size()) {
                    std::cerr << "Expected " << info.animations.size() << " exported clips, found "
                              << exported_clips << " in " << path << '\n';
                    return 4;
                }
                std::cout << "Multi-clip export verified: " << path << " clips="
                          << exported_clips << '\n';
            }
        }
        std::cout << archive_path << ": parsed=" << archive_parsed << '/' << archive_total
                  << " clips=" << archive_clips
                  << " spline_tracks=" << archive_spline_tracks
                  << " float_tracks=" << archive_float_tracks
                  << " bool_tracks=" << archive_bool_tracks
                  << " point3_tracks=" << archive_point3_tracks
                  << " spline_float_tracks=" << archive_spline_float_tracks
                  << " spline_point3_tracks=" << archive_spline_point3_tracks
                  << " unsupported_channels=" << archive_unsupported << '\n';
    }

    std::cout << "TES4+ retail KF total=" << parsed_count << '/' << total
              << " unsupported_channels=" << unsupported_channels
              << " parsed_spline_tracks=" << parsed_spline_tracks
              << " parsed_float_tracks=" << parsed_float_tracks
              << " parsed_bool_tracks=" << parsed_bool_tracks
              << " parsed_point3_tracks=" << parsed_point3_tracks
              << " parsed_spline_float_tracks=" << parsed_spline_float_tracks
              << " parsed_spline_point3_tracks=" << parsed_spline_point3_tracks
              << " failed=" << (total - parsed_count) << '\n';
    for (const auto& [reason, count] : unsupported_reasons)
        std::cout << "  unsupported " << count << " x " << reason << '\n';
    for (const auto& [reason, count] : failures)
    {
        std::cout << "  " << count << " x " << reason << '\n';
        for (const auto& path : failure_samples[reason]) std::cout << "    " << path << '\n';
    }
    return failures.empty() ? 0 : 2;
}
