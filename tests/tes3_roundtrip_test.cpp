#include "keening/core/plugin.hpp"
#include <filesystem>
#include <fstream>
#include <vector>
#include <iostream>

static std::vector<unsigned char> read_all(const std::string& p) {
    std::ifstream f(p, std::ios::binary);
    if (!f) return {};
    f.seekg(0, std::ios::end); auto n=f.tellg(); f.seekg(0);
    std::vector<unsigned char> d(static_cast<size_t>(n));
    if (!d.empty()) f.read(reinterpret_cast<char*>(d.data()), n);
    return d;
}
int main(int argc, char** argv) {
    if (argc != 2) { std::cerr << "usage: tes3_roundtrip_test Morrowind.esm\n"; return 2; }
    keening::PluginDocument doc;
    if (!doc.load(argv[1])) { std::cerr << doc.error() << "\n"; return 1; }
    if (doc.format() != keening::EsmFormat::TES3) return 1;
    const auto before = read_all(argv[1]);
    const auto out = (std::filesystem::temp_directory_path() / "kagrenac-tes3-roundtrip.esm").string();
    // A byte-exact round trip must preserve the source HEDR record count. Some
    // community plugins have stale counts that are intentionally normalized
    // only when callers explicitly request an updated count.
    if (!doc.save(out, false)) { std::cerr << doc.error() << "\n"; return 1; }
    const auto after = read_all(out);
    std::filesystem::remove(out);
    if (before != after) {
        std::cerr << "TES3 byte round-trip mismatch: " << before.size() << " -> " << after.size() << "\n";
        return 1;
    }
    std::cout << "TES3 byte round-trip PASS: " << before.size() << " bytes\n";
    return 0;
}
