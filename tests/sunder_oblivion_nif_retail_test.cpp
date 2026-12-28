#include "sunder/nif_converter.hpp"
#include "sunder/nif_document.hpp"
#include "sunder/nif_scene.hpp"
#include "sunder/stream.hpp"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace {
std::string basename_lower(std::string path) {
    std::replace(path.begin(), path.end(), '\\', '/');
    const auto slash = path.find_last_of('/');
    path = path.substr(slash == std::string::npos ? 0 : slash + 1);
    std::transform(path.begin(), path.end(), path.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    return path;
}

std::string path_lower(std::string path) {
    std::replace(path.begin(), path.end(), '\\', '/');
    std::transform(path.begin(), path.end(), path.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    return path;
}
} // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cout << "Skipped retail NIF audit; pass Oblivion - Meshes.bsa to run it.\n";
        return 0;
    }

    auto archive = sunder::stream_bsa(argv[1]);
    if (!archive || !archive->open(argv[1])) {
        std::cerr << "Could not open Oblivion mesh archive: " << argv[1] << '\n';
        return 1;
    }

    const auto paths = archive->list_files();
    std::vector<std::string> selected;
    const bool stratified = argc >= 4 && std::string(argv[2]) == "--stratified";
    const bool ranged = argc >= 5 && std::string(argv[2]) == "--range";
    std::filesystem::path output_directory;
    size_t range_first = 0;
    size_t range_total = 0;
    if (stratified) {
        const size_t sample_count = static_cast<size_t>(std::stoul(argv[3]));
        if (argc >= 5) output_directory = argv[4];

        std::vector<std::string> nif_paths;
        for (const auto& path : paths) {
            if (path_lower(path).ends_with(".nif")) nif_paths.push_back(path);
        }
        std::sort(nif_paths.begin(), nif_paths.end(), [](const auto& a, const auto& b) {
            return path_lower(a) < path_lower(b);
        });
        if (sample_count == 0 || sample_count > nif_paths.size()) {
            std::cerr << "Invalid sample size " << sample_count << " for "
                      << nif_paths.size() << " retail NIF paths.\n";
            return 2;
        }
        selected.reserve(sample_count);
        for (size_t i = 0; i < sample_count; ++i) {
            selected.push_back(nif_paths[(i * nif_paths.size()) / sample_count]);
        }
        std::cout << "Stratified NIF sample: " << selected.size() << '/' << nif_paths.size()
                  << " from " << argv[1] << '\n';
    } else if (ranged) {
        const size_t first = static_cast<size_t>(std::stoul(argv[3]));
        const size_t count = static_cast<size_t>(std::stoul(argv[4]));
        if (argc >= 6) output_directory = argv[5];
        std::vector<std::string> nif_paths;
        for (const auto& path : paths) {
            if (path_lower(path).ends_with(".nif")) nif_paths.push_back(path);
        }
        std::sort(nif_paths.begin(), nif_paths.end(), [](const auto& a, const auto& b) {
            return path_lower(a) < path_lower(b);
        });
        if (count == 0 || first >= nif_paths.size() || count > nif_paths.size() - first) {
            std::cerr << "Invalid NIF range " << first << "+" << count << " for "
                      << nif_paths.size() << " retail NIF paths.\n";
            return 2;
        }
        selected.assign(nif_paths.begin() + static_cast<std::ptrdiff_t>(first),
                        nif_paths.begin() + static_cast<std::ptrdiff_t>(first + count));
        range_first = first;
        range_total = nif_paths.size();
        std::cout << "NIF range: " << first << ".." << (first + count - 1)
                  << " of " << nif_paths.size() << " from " << argv[1] << '\n';
    } else if (argc >= 4 && std::string(argv[2]) == "--entry") {
        const std::string requested = path_lower(argv[3]);
        const auto found = std::find_if(paths.begin(), paths.end(), [&](const auto& path) {
            return path_lower(path) == requested;
        });
        if (found == paths.end()) {
            std::cerr << "Missing retail NIF entry: " << argv[3] << '\n';
            return 2;
        }
        selected.push_back(*found);
        if (argc >= 5) output_directory = argv[4];
    } else {
        if (argc >= 3) output_directory = argv[2];
        const std::vector<std::string> wanted{"restoration.nif", "obminetrap01.nif"};
        for (const auto& path : paths) {
            if (std::find(wanted.begin(), wanted.end(), basename_lower(path)) != wanted.end())
                selected.push_back(path);
        }
        if (selected.size() != wanted.size()) {
            std::cerr << "Found " << selected.size() << '/' << wanted.size()
                      << " target retail NIFs in the archive.\n";
            for (const auto& target : wanted) {
                const bool found = std::any_of(selected.begin(), selected.end(), [&](const auto& path) {
                    return basename_lower(path) == target;
                });
                if (!found) std::cerr << "Missing archive entry: " << target << '\n';
            }
            return 2;
        }
    }

    size_t failures = 0;
    size_t index = 0;
    for (const auto& path : selected) {
        if (ranged) {
            std::cerr << "Auditing " << (range_first + index + 1) << '/' << range_total
                      << ": " << path << '\n' << std::flush;
        }
        auto stream = archive->open_entry(path);
        if (!stream || !stream->good()) {
            std::cerr << "Could not read archive entry: " << path << '\n';
            ++failures;
            continue;
        }
        const auto bytes = stream->read_all();
        if (!stratified && !output_directory.empty()) {
            std::filesystem::create_directories(output_directory);
            const auto output_path = output_directory / basename_lower(path);
            std::ofstream output(output_path, std::ios::binary);
            output.write(reinterpret_cast<const char*>(bytes.data()),
                         static_cast<std::streamsize>(bytes.size()));
            if (!output) {
                std::cerr << "Could not write extracted NIF: " << output_path << '\n';
                return 4;
            }
        }
        sunder::NIFConverter converter;
        sunder::NIFInfo info;
        const bool parsed = converter.parse(bytes, info);
        std::cout << (parsed ? "Parsed " : "Failed ") << path;
        if (!parsed) {
            std::cout << ": " << converter.last_error();
            {
                sunder::nif::Document document;
                std::string document_error;
                sunder::nif::Scene scene;
                if (document.parse(bytes, document_error)) {
                    scene.parse(document, document_error);
                    const auto& blocks = document.blocks();
                    unsigned int failed_index = 0;
                    const bool has_failed_index = std::sscanf(
                        converter.last_error().c_str(), "block %u", &failed_index) == 1;
                    const size_t first = has_failed_index && failed_index > 5
                        ? static_cast<size_t>(failed_index - 5) : 0;
                    const size_t last = has_failed_index
                        ? std::min(blocks.size(), static_cast<size_t>(failed_index) + 6)
                        : std::min(blocks.size(), size_t{24});
                    for (size_t index = first; index < last; ++index) {
                        const auto& block = blocks[index];
                        std::cout << "\n  " << block.index << ' ' << block.type << " 0x"
                                  << std::hex << block.data_offset << "..0x" << block.data_end
                                  << std::dec;
                        const auto diagnostic = scene.block_diagnostics().find(block.index);
                        if (diagnostic != scene.block_diagnostics().end())
                            std::cout << " [" << diagnostic->second << ']';
                    }
                }
            }
            ++failures;
        } else if (!output_directory.empty()) {
            std::filesystem::create_directories(output_directory);
            const auto output_path = output_directory / ("sample-" + std::to_string(index) + ".gltf");
            if (!converter.to_gltf(info, output_path.string())) {
                std::cout << ": glTF export failed: " << converter.last_error();
                ++failures;
            }
        }
        std::cout << '\n';
        ++index;
    }
    if (stratified)
        std::cout << "Converted " << selected.size() - failures << '/' << selected.size()
                  << " sampled NIFs; failures=" << failures << '\n';
    return failures == 0 ? 0 : 3;
}
