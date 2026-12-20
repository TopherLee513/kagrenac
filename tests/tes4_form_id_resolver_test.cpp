#include "keening/core/tes4_form_id_resolver.hpp"

#include <cassert>
#include <iostream>

int main() {
    keening::Tes4FormIdResolver resolver;
    std::string error;
    assert(resolver.add_plugin("Oblivion.esm", {}, error));
    assert(resolver.add_plugin("Knights.esp", {"OBLIVION.ESM"}, error));
    assert(resolver.add_plugin("DLCShiveringIsles.esp",
                               {"Oblivion.esm", "Knights.esp"}, error));
    assert(resolver.size() == 3);

    const auto oblivion_record = resolver.resolve(0, 0x00001234u);
    assert(oblivion_record);
    assert(oblivion_record->plugin_name == "Oblivion.esm");
    assert(oblivion_record->object_id == 0x1234u);
    assert(oblivion_record->load_order_index == 0);
    assert(oblivion_record->load_order_form_id == 0x00001234u);
    assert(oblivion_record->belongs_to_source_plugin);

    const auto knights_master_ref = resolver.resolve(1, 0x00005678u);
    assert(knights_master_ref);
    assert(knights_master_ref->plugin_name == "Oblivion.esm");
    assert(knights_master_ref->load_order_form_id == 0x00005678u);
    assert(!knights_master_ref->belongs_to_source_plugin);
    const auto knights_own_record = resolver.resolve(1, 0x01005678u);
    assert(knights_own_record);
    assert(knights_own_record->plugin_name == "Knights.esp");
    assert(knights_own_record->load_order_form_id == 0x01005678u);
    assert(knights_own_record->belongs_to_source_plugin);

    const auto dlc_oblivion_ref = resolver.resolve(2, 0x0000abcdu);
    const auto dlc_knights_ref = resolver.resolve(2, 0x0100abcdu);
    const auto dlc_own_ref = resolver.resolve(2, 0x0200abcdu);
    assert(dlc_oblivion_ref && dlc_oblivion_ref->load_order_form_id == 0x0000abcdu);
    assert(dlc_knights_ref && dlc_knights_ref->load_order_form_id == 0x0100abcdu);
    assert(dlc_own_ref && dlc_own_ref->load_order_form_id == 0x0200abcdu);
    assert(!resolver.resolve(2, 0x0300abcdu)); // No slot 3 in this plugin.
    assert(!resolver.resolve(2, 0)); // Null reference.
    assert(!resolver.resolve(3, 0x00000001u)); // Invalid source plugin.

    assert(resolver.encode_for_plugin(2, "OBLIVION.ESM", 0xabcdu) == 0x0000abcdu);
    assert(resolver.encode_for_plugin(2, "knights.ESP", 0xabcdu) == 0x0100abcdu);
    assert(resolver.encode_for_plugin(2, "DLCShiveringIsles.esp", 0xabcdu) == 0x0200abcdu);
    assert(!resolver.encode_for_plugin(2, "missing.esp", 1));
    assert(!resolver.encode_for_plugin(2, "Oblivion.esm", 0x01000000u));
    assert(resolver.load_order_index("/games/Oblivion.esm") == 0);

    assert(!resolver.add_plugin("duplicate.esp", {"missing.esm"}, error));
    assert(error.find("must be loaded before") != std::string::npos);
    assert(!resolver.add_plugin("OBLIVION.ESM", {}, error));
    assert(error.find("duplicate") != std::string::npos);

    // Plugin identity includes the extension: same-stem masters occupy
    // independent load-order slots and must resolve independently.
    keening::Tes4FormIdResolver same_stem_resolver;
    assert(same_stem_resolver.add_plugin("Example.esm", {}, error));
    assert(same_stem_resolver.add_plugin("Example.esp", {}, error));
    assert(same_stem_resolver.add_plugin("Patch.esp", {"Example.esm", "Example.esp"}, error));
    const auto esm_ref = same_stem_resolver.resolve(2, 0x00001234u);
    const auto esp_ref = same_stem_resolver.resolve(2, 0x01001234u);
    assert(esm_ref && esm_ref->plugin_name == "Example.esm");
    assert(esp_ref && esp_ref->plugin_name == "Example.esp");
    assert(esm_ref->load_order_form_id == 0x00001234u);
    assert(esp_ref->load_order_form_id == 0x01001234u);
    assert(same_stem_resolver.load_order_index("/mods/Example.esm") == 0);
    assert(same_stem_resolver.load_order_index("/mods/Example.esp") == 1);

    std::cout << "TES4 load-order FormID resolution passed\n";
    return 0;
}
