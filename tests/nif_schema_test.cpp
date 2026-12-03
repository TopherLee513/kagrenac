#include <sunder/nif_reader.hpp>
#include <sunder/nif_schema.hpp>
#include <sunder/scene_json.hpp>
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
    // An empty rotation channel is immediately followed by translation keys.
    // Silt Strider and Kwama Worker NIFs both use this layout.
    const std::vector<uint8_t> keyframes = {
        0, 0, 0, 0,       // No rotation keys or rotation type.
        1, 0, 0, 0,       // One translation key.
        1, 0, 0, 0,       // Linear interpolation.
        0, 0, 0, 0,       // Time.
        0, 0, 128, 63,    // X = 1.
        0, 0, 0, 0,       // Y.
        0, 0, 0, 0,       // Z.
        0, 0, 0, 0,       // No scale keys.
    };
    sunder::nif::Reader keyframe_reader(keyframes);
    if (!schema.skip_block(keyframe_reader, "NiKeyframeData", 0x04000002, error)
        || keyframe_reader.tell() != keyframes.size()) {
        std::cerr << "Zero-rotation NiKeyframeData misread: " << error << '\n';
        return 1;
    }
    sunder::scene::Scene source;
    sunder::scene::Material foliage;
    foliage.alpha_mode = sunder::scene::AlphaMode::Mask;
    foliage.alpha_cutoff = 0.42f;
    source.materials.push_back(foliage);
    sunder::scene::Scene restored;
    if (!sunder::scene::from_json(sunder::scene::to_json(source), restored, error)
        || restored.materials.size() != 1
        || restored.materials.front().alpha_mode != sunder::scene::AlphaMode::Mask
        || restored.materials.front().alpha_cutoff < 0.419f
        || restored.materials.front().alpha_cutoff > 0.421f) {
        std::cerr << "Portable alpha metadata JSON round-trip failed: " << error << '\n';
        return 1;
    }
    // Existing scene JSON files predate alpha metadata and must remain opaque.
    if (!sunder::scene::from_json(nlohmann::json{{"materials", nlohmann::json::array({nlohmann::json::object()})}}, restored, error)
        || restored.materials.front().alpha_mode != sunder::scene::AlphaMode::Opaque) {
        std::cerr << "Legacy scene JSON did not default to opaque materials: " << error << '\n';
        return 1;
    }
    std::cout << "Loaded nif.xml: schema definitions available\n";
    return 0;
}
