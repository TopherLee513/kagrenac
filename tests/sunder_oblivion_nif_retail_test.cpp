#include "sunder/nif_converter.hpp"
#include "sunder/nif_document.hpp"
#include "sunder/nif_scene.hpp"
#include "sunder/stream.hpp"

#include <algorithm>
#include <cctype>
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

    const std::vector<std::string> wanted{
        "battle.nif", "restoration.nif", "obminetrap01.nif"};
    const auto paths = archive->list_files();
    std::vector<std::string> selected;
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

    size_t failures = 0;
    for (const auto& path : selected) {
        auto stream = archive->open_entry(path);
        if (!stream || !stream->good()) {
            std::cerr << "Could not read archive entry: " << path << '\n';
            ++failures;
            continue;
        }
        const auto bytes = stream->read_all();
        if (argc >= 3) {
            std::filesystem::create_directories(argv[2]);
            const auto output_path = std::filesystem::path(argv[2]) / basename_lower(path);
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
            if (basename_lower(path) == "battle.nif" || basename_lower(path) == "obminetrap01.nif") {
                sunder::nif::Document document;
                std::string document_error;
                sunder::nif::Scene scene;
                if (document.parse(bytes, document_error)) {
                    scene.parse(document, document_error);
                    const auto& blocks = document.blocks();
                    const size_t first = basename_lower(path) == "battle.nif"
                        ? (blocks.size() > 1430 ? 1412 : 0) : 147;
                    const size_t last = basename_lower(path) == "battle.nif"
                        ? std::min(blocks.size(), first + 20)
                        : std::min(blocks.size(), first + 18);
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
        }
        std::cout << '\n';
    }
    return failures == 0 ? 0 : 3;
}
