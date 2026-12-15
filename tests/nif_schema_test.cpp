#include <sunder/nif_reader.hpp>
#include <sunder/nif_schema.hpp>
#include <sunder/nif_document.hpp>
#include <sunder/scene_json.hpp>
#include <cstdint>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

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

    const auto make_modern_header = [](uint32_t version, uint32_t user_version,
                                       uint32_t stream_version) {
        std::vector<uint8_t> bytes;
        const std::string header = version == 0x14000005u
            ? "Gamebryo File Format, Version 20.0.0.5\n"
            : "Gamebryo File Format, Version 20.2.0.7\n";
        bytes.insert(bytes.end(), header.begin(), header.end());
        const auto append_u8 = [&bytes](uint8_t value) { bytes.push_back(value); };
        const auto append_u16 = [&bytes](uint16_t value) {
            bytes.push_back(static_cast<uint8_t>(value));
            bytes.push_back(static_cast<uint8_t>(value >> 8));
        };
        const auto append_u32 = [&bytes](uint32_t value) {
            for (int i = 0; i < 4; ++i) bytes.push_back(static_cast<uint8_t>(value >> (8 * i)));
        };
        const auto append_export_string = [&append_u8](const std::string& value) {
            append_u8(static_cast<uint8_t>(value.size() + 1));
            for (const char c : value) append_u8(static_cast<uint8_t>(c));
            append_u8(0);
        };
        append_u32(version);
        append_u8(1); // Little-endian file.
        append_u32(user_version);
        append_u32(1); // One block.
        append_u32(stream_version);
        append_export_string("author");
        if (stream_version < 131) append_export_string("process");
        append_export_string("export");
        if (stream_version >= 103) append_export_string("path");
        append_u16(1); // One block type.
        append_u32(6);
        for (const char c : std::string("NiNode")) append_u8(static_cast<uint8_t>(c));
        append_u16(0); // Block type index.
        if (version >= 0x14020005u) append_u32(0); // Empty block payload.
        if (version >= 0x14010001u) {
            append_u32(1); // One header string.
            append_u32(4); // Maximum string length.
            append_u32(4);
            for (const char c : std::string("TEST")) append_u8(static_cast<uint8_t>(c));
        }
        append_u32(2); // Group IDs follow the optional string table.
        append_u32(0x11223344u);
        append_u32(0x55667788u);
        if (version == 0x14000005u) append_u8(0xa5); // First un-sized Oblivion block byte.
        return bytes;
    };
    for (const auto [version, stream_version] : {
             std::pair<uint32_t, uint32_t>{0x14000005u, 11u},
             std::pair<uint32_t, uint32_t>{0x14020007u, 34u}}) {
        sunder::nif::Document document;
        const auto bytes = make_modern_header(version, 11, stream_version);
        if (!document.parse(bytes, error) || document.version() != version ||
            document.user_version() != 11 || document.user_version_2() != stream_version ||
            document.blocks().size() != 1 || document.blocks().front().type != "NiNode" ||
            document.num_groups() != 2 ||
            document.body_offset() != bytes.size() - (version == 0x14000005u ? 1u : 0u)) {
            std::cerr << "Modern Bethesda NIF header parse failed: " << error << '\n';
            return 1;
        }
    }
    auto truncated_fo3_header = make_modern_header(0x14020007u, 11, 34);
    truncated_fo3_header.pop_back();
    sunder::nif::Document truncated_document;
    if (truncated_document.parse(truncated_fo3_header, error)) {
        std::cerr << "Truncated FO3 NIF group table was accepted\n";
        return 1;
    }
    if (!schema.has_type("NiTextureEffect") || !schema.has_type("NiGeometryDataFlags")) {
        std::cerr << "Expected nif.xml type or bitfield definition missing\n";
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
