#include <keening/tes3/morrowind_ini.hpp>
#include <cassert>
#include <filesystem>
#include <iostream>

int main() {
    keening::tes3::MorrowindIni ini;
    const char* text =
        "; comment\n"
        "[General]\n"
        "ShowMenu=1\n"
        "Timescale=30\n"
        "[Weather]\n"
        "Sky=sky_night.dds\n";
    assert(ini.load_text(text));
    assert(ini.has("General", "ShowMenu"));
    assert(ini.get("General", "Timescale") == "30");
    assert(ini.get("Missing", "Nope", "fallback") == "fallback");

    const auto path = std::filesystem::temp_directory_path() / "kagrenac_morrowind_ini_test.ini";
    assert(ini.save(path.string()));
    keening::tes3::MorrowindIni reloaded;
    assert(reloaded.load(path.string()));
    assert(reloaded.get("Weather", "Sky") == "sky_night.dds");
    std::filesystem::remove(path);
    std::cout << "morrowind_ini_test: PASS\n";
}
