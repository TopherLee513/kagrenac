#include <sunder/nif_schema.hpp>
#include <iostream>
#include <string>

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "usage: sunder_nif_schema_test <nif.xml>\n";
        return 2;
    }
    auto& schema = sunder::nif::NifSchema::instance();
    std::string error;
    if (!schema.load(argv[1], error)) {
        std::cerr << error << '\n';
        return 1;
    }
    if (!schema.has_type("NiTextureEffect")) {
        std::cerr << "NiTextureEffect schema definition missing\n";
        return 1;
    }
    if (!schema.has_type("NiTriShapeData")) {
        std::cerr << "NiTriShapeData schema definition missing\n";
        return 1;
    }
    std::cout << "Loaded nif.xml: schema definitions available\n";
    return 0;
}
