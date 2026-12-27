#include <sunder/nif_reader.hpp>
#include <sunder/nif_schema.hpp>
#include <sunder/nif_document.hpp>
#include <sunder/nif_scene.hpp>
#include <sunder/scene_json.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <string>
#include <tuple>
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
                                       uint32_t stream_version, const std::string& block_type,
                                       uint32_t block_size) {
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
        append_u32(static_cast<uint32_t>(block_type.size()));
        for (const char c : block_type) append_u8(static_cast<uint8_t>(c));
        append_u16(0); // Block type index.
        if (version >= 0x14020005u) append_u32(block_size);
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
        const auto bytes = make_modern_header(version, 11, stream_version, "NiNode", 0);
        if (!document.parse(bytes, error) || document.version() != version ||
            document.user_version() != 11 || document.user_version_2() != stream_version ||
            document.blocks().size() != 1 || document.blocks().front().type != "NiNode" ||
            document.num_groups() != 2 ||
            document.body_offset() != bytes.size() - (version == 0x14000005u ? 1u : 0u)) {
            std::cerr << "Modern Bethesda NIF header parse failed: " << error << '\n';
            return 1;
        }
    }
    // The same Bethesda nullable-string sentinel accepted by the schema
    // fallback must also work in semantic readers for 20.0 NIF blocks.
    sunder::nif::Document nullable_string_document;
    const auto nullable_string_header = make_modern_header(0x14000005u, 11, 11, "NiNode", 0);
    if (!nullable_string_document.parse(nullable_string_header, error)) {
        std::cerr << "Nullable-string NIF header parse failed: " << error << '\n';
        return 1;
    }
    const std::vector<uint8_t> absent_string{0xff, 0xff, 0xff, 0xff};
    sunder::nif::Reader absent_string_reader(absent_string);
    std::string decoded_string = "not-empty";
    if (!nullable_string_document.read_string(absent_string_reader, decoded_string, error) ||
        !decoded_string.empty() || absent_string_reader.tell() != absent_string.size()) {
        std::cerr << "20.0 NIF absent-string sentinel failed: " << error << '\n';
        return 1;
    }
    const std::vector<uint8_t> regular_string{4, 0, 0, 0, 't', 'e', 's', 't'};
    sunder::nif::Reader regular_string_reader(regular_string);
    if (!nullable_string_document.read_string(regular_string_reader, decoded_string, error) ||
        decoded_string != "test" || regular_string_reader.tell() != regular_string.size()) {
        std::cerr << "20.0 NIF sized-string regression: " << error << '\n';
        return 1;
    }
    // Generic Gamebryo 10.0.1.0 has a modern type table but no Bethesda
    // stream header or block-size table. Oblivion-era files can align the
    // first block with zero padding before the NiNode payload.
    std::vector<uint8_t> generic_10_nif;
    const std::string generic_header = "Gamebryo File Format, Version 10.0.1.0\n";
    generic_10_nif.insert(generic_10_nif.end(), generic_header.begin(), generic_header.end());
    const auto append_generic_u32 = [&generic_10_nif](uint32_t value) {
        for (int i = 0; i < 4; ++i) generic_10_nif.push_back(static_cast<uint8_t>(value >> (8 * i)));
    };
    const auto append_generic_u16 = [&generic_10_nif](uint16_t value) {
        generic_10_nif.push_back(static_cast<uint8_t>(value));
        generic_10_nif.push_back(static_cast<uint8_t>(value >> 8));
    };
    append_generic_u32(0x0A000100u);
    append_generic_u32(1); // one block
    append_generic_u16(1); // one block type
    append_generic_u32(6);
    for (const char c : std::string("NiNode")) generic_10_nif.push_back(static_cast<uint8_t>(c));
    append_generic_u16(0); // block type index
    append_generic_u32(0); // no groups
    const size_t generic_body_offset = generic_10_nif.size();
    generic_10_nif.insert(generic_10_nif.end(), 4, 0); // alignment padding
    append_generic_u32(4); // name length
    for (const char c : std::string("Root")) generic_10_nif.push_back(static_cast<uint8_t>(c));
    append_generic_u32(0); // no extra data
    append_generic_u32(0xffffffffu); // no controller
    append_generic_u16(0); // flags
    for (int i = 0; i < 12 + 36; ++i) generic_10_nif.push_back(0); // translation and rotation
    append_generic_u32(0x3f800000u); // scale = 1
    append_generic_u32(0); // no properties
    append_generic_u32(0xffffffffu); // no collision object
    append_generic_u32(0); // no children; generic layout ends here
    append_generic_u32(1); // one root
    append_generic_u32(0); // block zero is the root
    sunder::nif::Document generic_document;
    sunder::nif::Scene generic_scene;
    sunder::NIFInfo generic_info;
    if (!generic_document.parse(generic_10_nif, error) ||
        generic_document.user_version_2() != 0 || generic_document.has_block_sizes() ||
        !generic_scene.parse(generic_document, error) ||
        generic_document.blocks().front().data_offset != generic_body_offset + 4 ||
        !generic_scene.to_legacy_info(generic_info, error) ||
        !generic_info.root || generic_info.root->children.size() != 1 ||
        generic_info.root->children.front()->name != "Root") {
        std::cerr << "Generic 10.0.1.0 padded NiNode parsing failed: " << error << '\n';
        return 1;
    }

    // Gamebryo 10.2 TexDesc still includes the PS2 L/K shorts before the
    // texture-transform flag. Keep a following source-texture block aligned.
    std::vector<uint8_t> generic_102_texturing;
    const std::string generic_102_header = "Gamebryo File Format, Version 10.2.0.0\n";
    generic_102_texturing.insert(generic_102_texturing.end(),
                                generic_102_header.begin(), generic_102_header.end());
    const auto append_102_u8 = [&generic_102_texturing](uint8_t value) {
        generic_102_texturing.push_back(value);
    };
    const auto append_102_u16 = [&append_102_u8](uint16_t value) {
        append_102_u8(static_cast<uint8_t>(value));
        append_102_u8(static_cast<uint8_t>(value >> 8));
    };
    const auto append_102_u32 = [&append_102_u8](uint32_t value) {
        for (int byte = 0; byte < 4; ++byte)
            append_102_u8(static_cast<uint8_t>(value >> (byte * 8)));
    };
    const auto append_102_string = [&append_102_u32, &append_102_u8](const std::string& value) {
        append_102_u32(static_cast<uint32_t>(value.size()));
        for (const char byte : value) append_102_u8(static_cast<uint8_t>(byte));
    };
    const auto append_102_export_string = [&append_102_u8](const std::string& value) {
        append_102_u8(static_cast<uint8_t>(value.size() + 1));
        for (const char byte : value) append_102_u8(static_cast<uint8_t>(byte));
        append_102_u8(0);
    };
    append_102_u32(0x0A020000u);
    append_102_u32(10); // User version.
    append_102_u32(2); // NiTexturingProperty and NiSourceTexture.
    append_102_u32(11); // Oblivion BS stream version.
    append_102_export_string("author");
    append_102_export_string("process");
    append_102_export_string("export");
    append_102_u16(2);
    append_102_string("NiTexturingProperty");
    append_102_string("NiSourceTexture");
    append_102_u16(0);
    append_102_u16(1);
    append_102_u32(0); // No groups.
    const size_t generic_102_property_offset = generic_102_texturing.size();
    append_102_string(""); // NiObjectNET name.
    append_102_u32(0); // Extra data count.
    append_102_u32(0xffffffffu); // Controller.
    append_102_u32(2); // Apply mode.
    append_102_u32(6); // Five empty slots plus bump map.
    for (int slot = 0; slot < 5; ++slot) append_102_u8(0);
    append_102_u8(1); // Has bump map.
    append_102_u32(1); // NiSourceTexture block reference.
    append_102_u32(3); // Clamp.
    append_102_u32(2); // Filter.
    append_102_u32(0); // UV set.
    append_102_u16(0); // PS2 L.
    append_102_u16(0); // PS2 K.
    append_102_u8(0); // Has texture transform.
    for (int value = 0; value < 6; ++value) append_102_u32(0); // Bump extras.
    append_102_u32(0); // Shader texture count.
    const size_t generic_102_texture_offset = generic_102_texturing.size();
    append_102_string("texture"); // NiObjectNET name.
    append_102_u32(0); // Extra data count.
    append_102_u32(0xffffffffu); // Controller.
    append_102_u8(1); // External texture.
    append_102_string("textures/test.dds");
    append_102_u32(0xffffffffu); // Pixel data.
    append_102_u32(0); // Pixel layout.
    append_102_u32(0); // Mipmaps.
    append_102_u32(0); // Alpha format.
    append_102_u8(0); // Static.
    append_102_u8(1); // Direct rendering.
    append_102_u32(1); // One root.
    append_102_u32(0); // The texturing property is the root.
    sunder::nif::Document generic_102_document;
    sunder::nif::Scene generic_102_scene;
    if (!generic_102_document.parse(generic_102_texturing, error) ||
        !generic_102_scene.parse(generic_102_document, error) ||
        generic_102_document.blocks().size() != 2 ||
        generic_102_document.blocks()[0].data_offset != generic_102_property_offset ||
        generic_102_document.blocks()[1].data_offset != generic_102_texture_offset ||
        generic_102_scene.textures().size() != 1 ||
        generic_102_scene.textures().front().path != "textures/test.dds") {
        std::cerr << "10.2.0.0 TexDesc PS2 L/K layout lost block alignment: " << error << '\n';
        return 1;
    }

    // TES4 10.0.1.2 NiSkinData still carries its optional partition reference
    // before Has Vertex Weights. The TES3/modern decoder choice must not alter
    // that versioned field layout.
    std::vector<uint8_t> oblivion_skin_data;
    const std::string skin_header = "Gamebryo File Format, Version 10.0.1.2\n";
    oblivion_skin_data.insert(oblivion_skin_data.end(), skin_header.begin(), skin_header.end());
    const auto append_skin_u8 = [&oblivion_skin_data](uint8_t value) {
        oblivion_skin_data.push_back(value);
    };
    const auto append_skin_u16 = [&append_skin_u8](uint16_t value) {
        append_skin_u8(static_cast<uint8_t>(value));
        append_skin_u8(static_cast<uint8_t>(value >> 8));
    };
    const auto append_skin_u32 = [&append_skin_u8](uint32_t value) {
        for (int byte = 0; byte < 4; ++byte)
            append_skin_u8(static_cast<uint8_t>(value >> (byte * 8)));
    };
    const auto append_skin_string = [&append_skin_u32, &append_skin_u8](const std::string& value) {
        append_skin_u32(static_cast<uint32_t>(value.size()));
        for (const char byte : value) append_skin_u8(static_cast<uint8_t>(byte));
    };
    const auto append_skin_export = [&append_skin_u8](const std::string& value) {
        append_skin_u8(static_cast<uint8_t>(value.size() + 1));
        for (const char byte : value) append_skin_u8(static_cast<uint8_t>(byte));
        append_skin_u8(0);
    };
    append_skin_u32(0x0A000102u);
    append_skin_u32(2); // Skin instance followed by skin data.
    append_skin_u32(3); // Bethesda stream version for the file header.
    append_skin_export("author");
    append_skin_export("process");
    append_skin_export("export");
    append_skin_u16(2); // Two block types.
    append_skin_string("NiSkinInstance");
    append_skin_string("NiSkinData");
    append_skin_u16(0); // Skin instance type.
    append_skin_u16(1); // Skin data type.
    append_skin_u32(0); // No groups.
    append_skin_u32(1); // NiSkinData block reference.
    append_skin_u32(0xffffffffu); // Skeleton root (no partition ref in 10.0.1.2).
    append_skin_u32(1); // One bone.
    append_skin_u32(0); // Bone reference.
    for (int component = 0; component < 13; ++component) append_skin_u32(0); // NiTransform.
    append_skin_u32(0); // No bones.
    append_skin_u32(0xffffffffu); // No skin partition.
    append_skin_u8(0); // No vertex weights.
    append_skin_u32(0); // No roots.
    sunder::nif::Document oblivion_skin_document;
    sunder::nif::Scene oblivion_skin_scene;
    if (!oblivion_skin_document.parse(oblivion_skin_data, error) ||
        !oblivion_skin_scene.parse(oblivion_skin_document, error) ||
        oblivion_skin_scene.skins().size() != 2 ||
        oblivion_skin_document.blocks()[0].data_size != 16 ||
        oblivion_skin_document.blocks()[1].data_size != 61) {
        std::cerr << "10.0.1.2 NiSkinInstance/NiSkinData partition fields misaligned: "
                  << error << '\n';
        return 1;
    }
    auto truncated_fo3_header = make_modern_header(0x14020007u, 11, 34, "NiNode", 0);
    truncated_fo3_header.pop_back();
    sunder::nif::Document truncated_document;
    if (truncated_document.parse(truncated_fo3_header, error)) {
        std::cerr << "Truncated FO3 NIF group table was accepted\n";
        return 1;
    }
    auto oblivion_integer_extra = make_modern_header(
        0x14000005u, 11, 11, "NiIntegerExtraData", 0);
    oblivion_integer_extra.pop_back(); // Replace the header fixture's first-body sentinel.
    const auto append_integer_u32 = [](std::vector<uint8_t>& bytes, uint32_t value) {
        for (int i = 0; i < 4; ++i) bytes.push_back(static_cast<uint8_t>(value >> (8 * i)));
    };
    append_integer_u32(oblivion_integer_extra, 8); // "BSXFlags" string length.
    for (const char c : std::string("BSXFlags"))
        oblivion_integer_extra.push_back(static_cast<uint8_t>(c));
    append_integer_u32(oblivion_integer_extra, 32); // Editor marker flag.
    append_integer_u32(oblivion_integer_extra, 0); // No root footer entries.
    sunder::nif::Document integer_extra_document;
    sunder::nif::Scene integer_extra_scene;
    if (!integer_extra_document.parse(oblivion_integer_extra, error) ||
        !integer_extra_scene.parse(integer_extra_document, error)) {
        std::cerr << "Oblivion NiIntegerExtraData block parsing failed: " << error << '\n';
        return 1;
    }
    std::vector<uint8_t> oblivion_101_group_id;
    const std::string oblivion_101_header = "Gamebryo File Format, Version 10.1.0.101\n";
    oblivion_101_group_id.insert(oblivion_101_group_id.end(),
                                 oblivion_101_header.begin(), oblivion_101_header.end());
    append_integer_u32(oblivion_101_group_id, 0x0A010065u); // 10.1.0.101.
    append_integer_u32(oblivion_101_group_id, 10); // User version.
    append_integer_u32(oblivion_101_group_id, 1); // One block.
    append_integer_u32(oblivion_101_group_id, 4); // Oblivion Bethesda stream version.
    const auto append_101_export_string = [&oblivion_101_group_id](const std::string& value) {
        oblivion_101_group_id.push_back(static_cast<uint8_t>(value.size() + 1));
        oblivion_101_group_id.insert(oblivion_101_group_id.end(), value.begin(), value.end());
        oblivion_101_group_id.push_back(0);
    };
    append_101_export_string("author");
    append_101_export_string("process");
    append_101_export_string("export");
    oblivion_101_group_id.push_back(1); oblivion_101_group_id.push_back(0); // One block type.
    append_integer_u32(oblivion_101_group_id, 18); // NiIntegerExtraData type name.
    const std::string extra_type = "NiIntegerExtraData";
    oblivion_101_group_id.insert(oblivion_101_group_id.end(), extra_type.begin(), extra_type.end());
    oblivion_101_group_id.push_back(0); oblivion_101_group_id.push_back(0); // Type index.
    append_integer_u32(oblivion_101_group_id, 0); // No group table entries.
    const size_t group_id_offset = oblivion_101_group_id.size();
    append_integer_u32(oblivion_101_group_id, 0); // Per-block Group ID.
    append_integer_u32(oblivion_101_group_id, 8); // "BSXFlags" string length.
    const std::string bsx_flags = "BSXFlags";
    oblivion_101_group_id.insert(oblivion_101_group_id.end(), bsx_flags.begin(), bsx_flags.end());
    append_integer_u32(oblivion_101_group_id, 32); // Editor marker flag.
    const size_t oblivion_101_block_end = oblivion_101_group_id.size();
    append_integer_u32(oblivion_101_group_id, 0); // Empty root list.
    sunder::nif::Document oblivion_101_document;
    sunder::nif::Scene oblivion_101_scene;
    if (!oblivion_101_document.parse(oblivion_101_group_id, error) ||
        !oblivion_101_scene.parse(oblivion_101_document, error) ||
        oblivion_101_document.blocks().front().data_offset != group_id_offset + sizeof(uint32_t) ||
        oblivion_101_document.blocks().front().data_end != oblivion_101_block_end) {
        std::cerr << "Oblivion 10.1 block Group ID alignment failed: " << error << '\n';
        return 1;
    }
    auto fo3_integer_extra = make_modern_header(
        0x14020007u, 11, 34, "NiIntegerExtraData", 8);
    append_integer_u32(fo3_integer_extra, 0); // String-table index for "TEST".
    append_integer_u32(fo3_integer_extra, 32); // Editor marker flag.
    append_integer_u32(fo3_integer_extra, 0); // No root footer entries.
    sunder::nif::Document fo3_integer_document;
    sunder::nif::Scene fo3_integer_scene;
    if (!fo3_integer_document.parse(fo3_integer_extra, error) ||
        fo3_integer_document.string_table().size() != 1 ||
        fo3_integer_document.string_table().front() != "TEST" ||
        !fo3_integer_scene.parse(fo3_integer_document, error)) {
        std::cerr << "FO3 NIF string-table reference parsing failed: " << error << '\n';
        return 1;
    }
    auto fo3_sequence = make_modern_header(
        0x14020007u, 11, 34, "NiControllerSequence", 46);
    append_integer_u32(fo3_sequence, 0); // Sequence name string-table index.
    append_integer_u32(fo3_sequence, 0); // No controlled blocks.
    append_integer_u32(fo3_sequence, 1); // Array growth size.
    append_integer_u32(fo3_sequence, 0x3f800000u); // Weight.
    append_integer_u32(fo3_sequence, 0xffffffffu); // Text keys.
    append_integer_u32(fo3_sequence, 0); // Cycle type.
    append_integer_u32(fo3_sequence, 0x3f800000u); // Frequency.
    append_integer_u32(fo3_sequence, 0x7f7fffffu); // Start time.
    append_integer_u32(fo3_sequence, 0xff7fffffu); // Stop time.
    append_integer_u32(fo3_sequence, 0xffffffffu); // Manager.
    append_integer_u32(fo3_sequence, 0); // Accumulation root string-table index.
    fo3_sequence.push_back(0); fo3_sequence.push_back(0); // No animation-note arrays.
    const size_t fo3_sequence_end = fo3_sequence.size();
    append_integer_u32(fo3_sequence, 0); // Empty root list.
    sunder::nif::Document fo3_sequence_document;
    sunder::nif::Scene fo3_sequence_scene;
    if (!fo3_sequence_document.parse(fo3_sequence, error) ||
        !fo3_sequence_scene.parse(fo3_sequence_document, error) ||
        fo3_sequence_document.blocks().front().data_end != fo3_sequence_end) {
        std::cerr << "FO3 NiControllerSequence string-table parsing failed: " << error << '\n';
        return 1;
    }
    auto fo3_float_controller = make_modern_header(
        0x14020007u, 11, 34, "NiFloatExtraDataController", 34);
    append_integer_u32(fo3_float_controller, 0xffffffffu); // Next controller.
    fo3_float_controller.push_back(0); fo3_float_controller.push_back(0); // Flags.
    append_integer_u32(fo3_float_controller, 0x3f800000u); // Frequency.
    append_integer_u32(fo3_float_controller, 0); // Phase.
    append_integer_u32(fo3_float_controller, 0x7f7fffffu); // Start time.
    append_integer_u32(fo3_float_controller, 0xff7fffffu); // Stop time.
    append_integer_u32(fo3_float_controller, 0xffffffffu); // Target.
    append_integer_u32(fo3_float_controller, 0xffffffffu); // Interpolator.
    append_integer_u32(fo3_float_controller, 0); // Extra Data Name string-table index.
    const size_t fo3_float_controller_end = fo3_float_controller.size();
    append_integer_u32(fo3_float_controller, 0); // Empty root list.
    sunder::nif::Document fo3_float_controller_document;
    sunder::nif::Scene fo3_float_controller_scene;
    if (!fo3_float_controller_document.parse(fo3_float_controller, error) ||
        !fo3_float_controller_scene.parse(fo3_float_controller_document, error) ||
        fo3_float_controller_document.blocks().front().data_end != fo3_float_controller_end) {
        std::cerr << "FO3 NiFloatExtraDataController alignment failed: " << error << '\n';
        return 1;
    }
    auto fo3_texturing = make_modern_header(
        0x14020007u, 11, 34, "NiTexturingProperty", 38);
    append_integer_u32(fo3_texturing, 0xffffffffu); // Name.
    append_integer_u32(fo3_texturing, 0); // Extra data count.
    append_integer_u32(fo3_texturing, 0xffffffffu); // Controller.
    fo3_texturing.push_back(4); fo3_texturing.push_back(0); // Property flags.
    append_integer_u32(fo3_texturing, 9); // Texture count.
    fo3_texturing.push_back(1); // Has base texture.
    append_integer_u32(fo3_texturing, 0xffffffffu); // Source texture.
    fo3_texturing.push_back(0); fo3_texturing.push_back(0); // Texture map flags.
    fo3_texturing.push_back(0); // No texture transform.
    for (int slot = 0; slot < 7; ++slot) fo3_texturing.push_back(0); // Other texture slots.
    append_integer_u32(fo3_texturing, 0); // Parallax offset.
    fo3_texturing.push_back(0); // First decal slot.
    const size_t fo3_texturing_end = fo3_texturing.size();
    append_integer_u32(fo3_texturing, 0); // Empty root list.
    sunder::nif::Document fo3_texturing_document;
    sunder::nif::Scene fo3_texturing_scene;
    if (!fo3_texturing_document.parse(fo3_texturing, error) ||
        !fo3_texturing_scene.parse(fo3_texturing_document, error) ||
        fo3_texturing_document.blocks().front().data_end != fo3_texturing_end) {
        std::cerr << "FO3 NiTexturingProperty alignment failed: " << error << '\n';
        return 1;
    }
    auto fo3_material = make_modern_header(
        0x14020007u, 11, 34, "NiMaterialProperty", 48);
    append_integer_u32(fo3_material, 0); // Name index.
    append_integer_u32(fo3_material, 0); // No extra data.
    append_integer_u32(fo3_material, 0xffffffffu); // No controller.
    for (int i = 0; i < 9; ++i) append_integer_u32(fo3_material, 0); // Three colors and three scalars.
    append_integer_u32(fo3_material, 0); // No root footer entries.
    sunder::nif::Document fo3_material_document;
    sunder::nif::Scene fo3_material_scene;
    if (!fo3_material_document.parse(fo3_material, error) ||
        !fo3_material_scene.parse(fo3_material_document, error) ||
        fo3_material_scene.materials().size() != 1) {
        std::cerr << "FO3 NiMaterialProperty stream-version parsing failed: " << error << '\n';
        return 1;
    }
    auto oblivion_skin_partition = make_modern_header(
        0x14000005u, 11, 11, "NiSkinPartition", 0);
    oblivion_skin_partition.pop_back(); // Replace the header fixture's first-body sentinel.
    append_integer_u32(oblivion_skin_partition, 1); // One partition.
    const auto append_partition_u16 = [&oblivion_skin_partition](uint16_t value) {
        oblivion_skin_partition.push_back(static_cast<uint8_t>(value));
        oblivion_skin_partition.push_back(static_cast<uint8_t>(value >> 8));
    };
    append_partition_u16(1); // Vertices.
    append_partition_u16(1); // Triangles.
    append_partition_u16(1); // Bones.
    append_partition_u16(0); // Strips (triangles are stored directly).
    append_partition_u16(1); // Weights per vertex.
    append_partition_u16(0); // Bone table.
    oblivion_skin_partition.push_back(1); // Has vertex map.
    append_partition_u16(0); // Vertex map.
    oblivion_skin_partition.push_back(1); // Has vertex weights.
    append_integer_u32(oblivion_skin_partition, 0x3f800000u); // Weight = 1.0.
    oblivion_skin_partition.push_back(1); // Has faces (present in 10.1+ layouts).
    append_partition_u16(0); append_partition_u16(0); append_partition_u16(0); // Triangle.
    oblivion_skin_partition.push_back(1); // Has bone indices.
    oblivion_skin_partition.push_back(0); // Bone index.
    const size_t partition_end = oblivion_skin_partition.size();
    append_integer_u32(oblivion_skin_partition, 0); // Empty root list.
    sunder::nif::Document skin_partition_document;
    sunder::nif::Scene skin_partition_scene;
    if (!skin_partition_document.parse(oblivion_skin_partition, error) ||
        !skin_partition_scene.parse(skin_partition_document, error) ||
        skin_partition_document.blocks().front().data_end != partition_end) {
        std::cerr << "Oblivion NiSkinPartition face-presence field alignment failed: " << error << '\n';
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
    const auto append_u32 = [](std::vector<uint8_t>& bytes, uint32_t value) {
        for (int i = 0; i < 4; ++i) bytes.push_back(static_cast<uint8_t>(value >> (8 * i)));
    };
    const auto append_u16 = [](std::vector<uint8_t>& bytes, uint16_t value) {
        bytes.push_back(static_cast<uint8_t>(value));
        bytes.push_back(static_cast<uint8_t>(value >> 8));
    };
    std::vector<uint8_t> generic_strips_data;
    generic_strips_data.push_back(0); generic_strips_data.push_back(0); // no vertices
    generic_strips_data.push_back(0); // Has Vertices
    generic_strips_data.push_back(0); generic_strips_data.push_back(0); // Data Flags
    generic_strips_data.push_back(0); // Has Normals
    generic_strips_data.insert(generic_strips_data.end(), 16, 0); // Bounding sphere
    generic_strips_data.push_back(0); // Has Vertex Colors
    generic_strips_data.push_back(0); generic_strips_data.push_back(0); // Consistency flags
    generic_strips_data.push_back(0); generic_strips_data.push_back(0); // no triangles
    generic_strips_data.push_back(0); generic_strips_data.push_back(0); // no strips
    generic_strips_data.push_back(0); generic_strips_data.push_back(0); // zero-length point table
    sunder::nif::Reader generic_strips_reader(generic_strips_data);
    if (!schema.skip_block(generic_strips_reader, "NiTriStripsData", 0x0A000100u, error) ||
        generic_strips_reader.tell() != generic_strips_data.size()) {
        std::cerr << "Generic 10.0.1.0 strip data expression parsing failed at "
                  << generic_strips_reader.tell() << "/" << generic_strips_data.size()
                  << ": " << error << '\n';
        return 1;
    }
    std::vector<uint8_t> generic_nonempty_strips = generic_strips_data;
    generic_nonempty_strips[29] = 1; // One strip.
    generic_nonempty_strips.push_back(3); generic_nonempty_strips.push_back(0); // Strip length.
    for (uint16_t index : {uint16_t{0}, uint16_t{1}, uint16_t{2}}) {
        generic_nonempty_strips.push_back(static_cast<uint8_t>(index));
        generic_nonempty_strips.push_back(static_cast<uint8_t>(index >> 8));
    }
    sunder::nif::Reader generic_nonempty_strips_reader(generic_nonempty_strips);
    if (!schema.skip_block(generic_nonempty_strips_reader, "NiTriStripsData", 0x0A000100u, error) ||
        generic_nonempty_strips_reader.tell() != generic_nonempty_strips.size()) {
        std::cerr << "Generic strip-length array width evaluation failed: " << error << '\n';
        return 1;
    }
    std::vector<uint8_t> oblivion_texturing;
    append_u32(oblivion_texturing, 0); // Empty NiObjectNET name.
    append_u32(oblivion_texturing, 0); // No extra data.
    append_u32(oblivion_texturing, 0xffffffffu); // No controller.
    append_u32(oblivion_texturing, 0); // Oblivion Apply Mode.
    append_u32(oblivion_texturing, 6); // Texture Count (includes bump slot).
    oblivion_texturing.insert(oblivion_texturing.end(), 6, 0); // Six absent texture slots.
    append_u32(oblivion_texturing, 0); // No shader textures.
    sunder::nif::Reader oblivion_texturing_reader(oblivion_texturing);
    if (!schema.skip_block(oblivion_texturing_reader, "NiTexturingProperty", 0x14000004u,
                           error, 11, 11) || oblivion_texturing_reader.tell() != oblivion_texturing.size()) {
        std::cerr << "Oblivion NiTexturingProperty schema layout failed: " << error << '\n';
        return 1;
    }
    const std::vector<uint8_t> material_word = {1, 0, 0, 0};
    sunder::nif::Reader oblivion_material_reader(material_word);
    sunder::nif::Reader fallout3_material_reader(material_word);
    if (!schema.skip_block(oblivion_material_reader, "HavokMaterial", 0x14000004u,
                           error, 11, 11) || oblivion_material_reader.tell() != material_word.size() ||
        !schema.skip_block(fallout3_material_reader, "HavokMaterial", 0x14020007u,
                           error, 11, 34) || fallout3_material_reader.tell() != material_word.size()) {
        std::cerr << "Oblivion/FO3 Havok material vercond selection failed: " << error << '\n';
        return 1;
    }
    std::vector<uint8_t> oblivion_mesh;
    const std::string mesh_header = "Gamebryo File Format, Version 20.0.0.4\n";
    oblivion_mesh.insert(oblivion_mesh.end(), mesh_header.begin(), mesh_header.end());
    append_u32(oblivion_mesh, 0x14000004u);
    oblivion_mesh.push_back(1); append_u32(oblivion_mesh, 11); append_u32(oblivion_mesh, 1);
    append_u32(oblivion_mesh, 11);
    const auto append_export_string = [&oblivion_mesh](const std::string& value) {
        oblivion_mesh.push_back(static_cast<uint8_t>(value.size() + 1));
        oblivion_mesh.insert(oblivion_mesh.end(), value.begin(), value.end());
        oblivion_mesh.push_back(0);
    };
    append_export_string("author"); append_export_string("process"); append_export_string("export");
    oblivion_mesh.push_back(1); oblivion_mesh.push_back(0);
    const std::string strip_type = "NiTriStripsData";
    append_u32(oblivion_mesh, static_cast<uint32_t>(strip_type.size()));
    oblivion_mesh.insert(oblivion_mesh.end(), strip_type.begin(), strip_type.end());
    oblivion_mesh.push_back(0); oblivion_mesh.push_back(0);
    append_u32(oblivion_mesh, 0); // No groups.
    append_u32(oblivion_mesh, 0); // Geometry group ID.
    oblivion_mesh.push_back(3); oblivion_mesh.push_back(0); // Three vertices.
    oblivion_mesh.push_back(0); oblivion_mesh.push_back(0); // Keep/compress flags.
    oblivion_mesh.push_back(1); // Has vertices.
    const auto append_float = [&oblivion_mesh, &append_u32](float value) {
        uint32_t raw = 0; std::memcpy(&raw, &value, sizeof(raw)); append_u32(oblivion_mesh, raw);
    };
    for (const auto point : {std::array<float, 3>{0,0,0}, {1,0,0}, {0,1,0}})
        for (float coordinate : point) append_float(coordinate);
    oblivion_mesh.push_back(1); oblivion_mesh.push_back(0); // One UV set.
    oblivion_mesh.push_back(0); // No normals.
    for (float value : {0.0f, 0.0f, 0.0f, 1.0f}) append_float(value);
    oblivion_mesh.push_back(0); // No vertex colors.
    for (const auto uv : {std::array<float, 2>{0,0}, {1,0}, {0,1}})
        for (float coordinate : uv) append_float(coordinate);
    oblivion_mesh.push_back(0); oblivion_mesh.push_back(0); // Consistency flags.
    append_u32(oblivion_mesh, 0xffffffffu); // No additional geometry data.
    oblivion_mesh.push_back(1); oblivion_mesh.push_back(0); // One triangle.
    oblivion_mesh.push_back(1); oblivion_mesh.push_back(0); // One strip.
    oblivion_mesh.push_back(3); oblivion_mesh.push_back(0); oblivion_mesh.push_back(1);
    for (uint16_t index : {uint16_t{0}, uint16_t{1}, uint16_t{2}}) {
        oblivion_mesh.push_back(static_cast<uint8_t>(index));
        oblivion_mesh.push_back(static_cast<uint8_t>(index >> 8));
    }
    append_u32(oblivion_mesh, 0); // No roots.
    sunder::nif::Document oblivion_mesh_document;
    sunder::nif::Scene oblivion_mesh_scene;
    if (!oblivion_mesh_document.parse(oblivion_mesh, error) ||
        !oblivion_mesh_scene.parse(oblivion_mesh_document, error) ||
        oblivion_mesh_scene.geometries().size() != 1 ||
        oblivion_mesh_scene.geometries().front().positions.size() != 9 ||
        oblivion_mesh_scene.geometries().front().uvs.size() != 6 ||
        oblivion_mesh_document.blocks().front().data_offset != oblivion_mesh_document.body_offset()) {
        std::cerr << "Oblivion mesh block parsing/absolute offsets failed: " << error << '\n';
        return 1;
    }

    // Some TES4 files retain the six-bit all-ones UV-count value on a geometry
    // block with zero vertices. It has no UV payload and must not be rejected
    // as an allocation-sized UV set array.
    std::vector<uint8_t> oblivion_empty_header;
    const std::string empty_header = "Gamebryo File Format, Version 20.0.0.4\n";
    oblivion_empty_header.insert(oblivion_empty_header.end(), empty_header.begin(), empty_header.end());
    append_u32(oblivion_empty_header, 0x14000004u);
    oblivion_empty_header.push_back(1); append_u32(oblivion_empty_header, 11); append_u32(oblivion_empty_header, 1);
    append_u32(oblivion_empty_header, 11);
    const auto append_oblivion_export_string = [&oblivion_empty_header](const std::string& value) {
        oblivion_empty_header.push_back(static_cast<uint8_t>(value.size() + 1));
        oblivion_empty_header.insert(oblivion_empty_header.end(), value.begin(), value.end());
        oblivion_empty_header.push_back(0);
    };
    append_oblivion_export_string("author");
    append_oblivion_export_string("process");
    append_oblivion_export_string("export");
    oblivion_empty_header.push_back(1); oblivion_empty_header.push_back(0); // One block type.
    const std::string empty_type = "NiTriShapeData";
    append_u32(oblivion_empty_header, static_cast<uint32_t>(empty_type.size()));
    oblivion_empty_header.insert(oblivion_empty_header.end(), empty_type.begin(), empty_type.end());
    oblivion_empty_header.push_back(0); oblivion_empty_header.push_back(0); // Block type index.
    append_u32(oblivion_empty_header, 0); // No block group IDs.
    append_u32(oblivion_empty_header, 0); // Geometry group ID.
    append_u16(oblivion_empty_header, 0); // No vertices.
    oblivion_empty_header.push_back(0); oblivion_empty_header.push_back(0); // Keep/compress flags.
    oblivion_empty_header.push_back(0); // No vertex array.
    append_u16(oblivion_empty_header, 0xffffu); // Six-bit UV count is 63; no vertices means no UV payload.
    oblivion_empty_header.push_back(0); // No normals.
    for (float value : {0.0f, 0.0f, 0.0f, 0.0f}) {
        uint32_t raw = 0; std::memcpy(&raw, &value, sizeof(raw)); append_u32(oblivion_empty_header, raw);
    }
    oblivion_empty_header.push_back(0); // No vertex colors.
    append_u16(oblivion_empty_header, 0); // Consistency flags.
    append_u32(oblivion_empty_header, 0xffffffffu); // No additional geometry data.
    append_u16(oblivion_empty_header, 0); // No triangles.
    append_u32(oblivion_empty_header, 0); // No triangle points.
    oblivion_empty_header.push_back(0); // No triangle array.
    append_u16(oblivion_empty_header, 0); // No match groups.
    append_u32(oblivion_empty_header, 0); // No roots.
    sunder::nif::Document oblivion_empty_document;
    sunder::nif::Scene oblivion_empty_scene;
    if (!oblivion_empty_document.parse(oblivion_empty_header, error) ||
        !oblivion_empty_scene.parse(oblivion_empty_document, error) ||
        oblivion_empty_scene.geometries().size() != 1 ||
        !oblivion_empty_scene.geometries().front().uvs.empty()) {
        std::cerr << "Oblivion empty geometry UV flag parsing failed: " << error << '\n';
        return 1;
    }

    // Fallout 3's 20.2.0.7 BSGeometryDataFlags encode UV presence in bit 0;
    // low bits 1..5 are not a UV-set count. This fixture reproduces the flags
    // value 0x0003 used by an installed FO3 rubble mesh, which has one UV set.
    std::vector<uint8_t> fallout3_strips_data;
    append_u32(fallout3_strips_data, 0); // Geometry group ID.
    append_u16(fallout3_strips_data, 3); // Three vertices.
    fallout3_strips_data.push_back(0); fallout3_strips_data.push_back(0); // Keep/compress flags.
    fallout3_strips_data.push_back(1); // Has vertices.
    const auto append_fallout3_float = [&fallout3_strips_data, &append_u32](float value) {
        uint32_t raw = 0;
        std::memcpy(&raw, &value, sizeof(raw));
        append_u32(fallout3_strips_data, raw);
    };
    for (const auto point : {std::array<float, 3>{0,0,0}, {1,0,0}, {0,1,0}})
        for (float coordinate : point) append_fallout3_float(coordinate);
    append_u16(fallout3_strips_data, 0x0003u); // BS Data Flags: Has UV + reserved bit.
    fallout3_strips_data.push_back(0); // No normals.
    for (float value : {0.0f, 0.0f, 0.0f, 1.0f}) append_fallout3_float(value); // Bounding sphere.
    fallout3_strips_data.push_back(0); // No vertex colors.
    for (const auto uv : {std::array<float, 2>{0,0}, {1,0}, {0,1}})
        for (float coordinate : uv) append_fallout3_float(coordinate);
    append_u16(fallout3_strips_data, 0); // Consistency flags.
    append_u32(fallout3_strips_data, 0xffffffffu); // No additional geometry data.
    append_u16(fallout3_strips_data, 1); // One triangle.
    append_u16(fallout3_strips_data, 1); // One strip.
    append_u16(fallout3_strips_data, 3); // Three indices in the strip.
    fallout3_strips_data.push_back(1); // Has points.
    for (uint16_t index : {uint16_t{0}, uint16_t{1}, uint16_t{2}})
        append_u16(fallout3_strips_data, index);
    auto fallout3_strips = make_modern_header(0x14020007u, 11u, 34u,
        "NiTriStripsData", static_cast<uint32_t>(fallout3_strips_data.size()));
    fallout3_strips.insert(fallout3_strips.end(), fallout3_strips_data.begin(), fallout3_strips_data.end());
    append_u32(fallout3_strips, 0); // No roots.
    sunder::nif::Document fallout3_strips_document;
    sunder::nif::Scene fallout3_strips_scene;
    if (!fallout3_strips_document.parse(fallout3_strips, error) ||
        !fallout3_strips_scene.parse(fallout3_strips_document, error) ||
        fallout3_strips_scene.geometries().size() != 1 ||
        fallout3_strips_scene.geometries().front().uvs.size() != 6 ||
        fallout3_strips_scene.geometries().front().indices.size() != 3) {
        std::cerr << "FO3 BSGeometryDataFlags UV-presence decoding failed: " << error << '\n';
        return 1;
    }

    // Generic NetImmerse 10.0.1.0 streams may align a block to 16 bytes with
    // a non-zero preamble. The schema must validate the aligned candidate
    // before the semantic decoder consumes the block.
    std::vector<uint8_t> aligned_generic_nif;
    const std::string aligned_generic_header = "NetImmerse File Format, Version 10.0.1.0\n";
    aligned_generic_nif.insert(aligned_generic_nif.end(), aligned_generic_header.begin(), aligned_generic_header.end());
    append_u32(aligned_generic_nif, 0x0A000100u);
    append_u32(aligned_generic_nif, 1); // One block.
    aligned_generic_nif.push_back(1); aligned_generic_nif.push_back(0); // One block type.
    const std::string aligned_extra_type = "NiIntegerExtraData";
    append_u32(aligned_generic_nif, static_cast<uint32_t>(aligned_extra_type.size()));
    aligned_generic_nif.insert(aligned_generic_nif.end(), aligned_extra_type.begin(), aligned_extra_type.end());
    aligned_generic_nif.push_back(0); aligned_generic_nif.push_back(0); // Block type index.
    append_u32(aligned_generic_nif, 0); // No groups.
    const size_t aligned_generic_body_offset = aligned_generic_nif.size();
    const size_t generic_padding = (16u - (aligned_generic_body_offset & 15u)) & 15u;
    aligned_generic_nif.insert(aligned_generic_nif.end(), generic_padding, 0x7f);
    append_u32(aligned_generic_nif, 4); // Extra data name length.
    aligned_generic_nif.insert(aligned_generic_nif.end(), {'T', 'e', 's', 't'});
    append_u32(aligned_generic_nif, 42); // Integer data.
    append_u32(aligned_generic_nif, 0); // No roots.
    sunder::nif::Document aligned_generic_document;
    sunder::nif::Scene aligned_generic_scene;
    if (generic_padding == 0 ||
        !aligned_generic_document.parse(aligned_generic_nif, error) ||
        !aligned_generic_scene.parse(aligned_generic_document, error) ||
        aligned_generic_document.blocks().front().data_offset !=
            ((aligned_generic_body_offset + 15u) & ~size_t{15u})) {
        std::cerr << "Generic NetImmerse 10.0.1.0 aligned block failed: " << error << '\n';
        return 1;
    }

    // Reject a false NiNode candidate whose unaligned payload begins with a
    // plausible object name and zero extra-data count, then recover the real
    // object after the same 18-byte string/count prefix seen in a retail
    // Oblivion NIF. Padding after the root keeps the false candidate in
    // bounds, so this also guards against schema-only probes accepting it.
    std::vector<uint8_t> prefixed_generic_nif;
    prefixed_generic_nif.insert(prefixed_generic_nif.end(), generic_header.begin(), generic_header.end());
    const auto append_prefixed_u32 = [&prefixed_generic_nif](uint32_t value) {
        for (int i = 0; i < 4; ++i)
            prefixed_generic_nif.push_back(static_cast<uint8_t>(value >> (8 * i)));
    };
    const auto append_prefixed_u16 = [&prefixed_generic_nif](uint16_t value) {
        prefixed_generic_nif.push_back(static_cast<uint8_t>(value));
        prefixed_generic_nif.push_back(static_cast<uint8_t>(value >> 8));
    };
    append_prefixed_u32(0x0A000100u);
    append_prefixed_u32(1);
    append_prefixed_u16(1);
    append_prefixed_u32(6);
    for (const char c : std::string("NiNode")) prefixed_generic_nif.push_back(static_cast<uint8_t>(c));
    prefixed_generic_nif.push_back(0); prefixed_generic_nif.push_back(0);
    append_prefixed_u32(0);
    const size_t prefixed_body_offset = prefixed_generic_nif.size();
    append_prefixed_u32(10);
    prefixed_generic_nif.insert(prefixed_generic_nif.end(),
                                {'B', 'i', 'p', '0', '1', ' ', 'H', 'e', 'a', 'd'});
    append_prefixed_u32(0);
    append_prefixed_u32(4);
    prefixed_generic_nif.insert(prefixed_generic_nif.end(), {'R', 'o', 'o', 't'});
    append_prefixed_u32(0);
    append_prefixed_u32(0xffffffffu);
    append_prefixed_u16(0);
    prefixed_generic_nif.insert(prefixed_generic_nif.end(), 12 + 36, 0);
    append_prefixed_u32(0x3f800000u);
    append_prefixed_u32(0);
    append_prefixed_u32(0xffffffffu);
    append_prefixed_u32(0);
    append_prefixed_u32(1);
    append_prefixed_u32(0);
    prefixed_generic_nif.insert(prefixed_generic_nif.end(), 400, 0);
    sunder::nif::Document prefixed_generic_document;
    sunder::nif::Scene prefixed_generic_scene;
    error.clear();
    const bool prefixed_document_ok = prefixed_generic_document.parse(prefixed_generic_nif, error);
    const bool prefixed_scene_ok = prefixed_document_ok && prefixed_generic_scene.parse(prefixed_generic_document, error);
    if (!prefixed_document_ok || !prefixed_scene_ok ||
        prefixed_generic_document.blocks().front().data_offset != prefixed_body_offset + 18 ||
        prefixed_generic_scene.nodes().empty() || prefixed_generic_scene.nodes().front().name != "Root") {
        std::cerr << "Generic NetImmerse 10.0.1.0 non-zero prefix recovery failed: " << error
                  << " body=" << prefixed_body_offset;
        if (prefixed_document_ok && !prefixed_generic_document.blocks().empty())
            std::cerr << " block=" << prefixed_generic_document.blocks().front().data_offset;
        if (prefixed_scene_ok && !prefixed_generic_scene.nodes().empty())
            std::cerr << " node=" << prefixed_generic_scene.nodes().front().name;
        std::cerr << '\n';
        return 1;
    }

    // NIF 10.0.1.0 writes triangle indices directly after Num Triangle Points;
    // the Has Triangles byte is introduced in 10.1.0.0.
    std::vector<uint8_t> generic_geometry_nif;
    const std::string generic_geometry_header = "NetImmerse File Format, Version 10.0.1.0\n";
    generic_geometry_nif.insert(generic_geometry_nif.end(), generic_geometry_header.begin(), generic_geometry_header.end());
    append_u32(generic_geometry_nif, 0x0A000100u);
    append_u32(generic_geometry_nif, 1); // One block.
    generic_geometry_nif.push_back(1); generic_geometry_nif.push_back(0); // One block type.
    const std::string generic_geometry_type = "NiTriShapeData";
    append_u32(generic_geometry_nif, static_cast<uint32_t>(generic_geometry_type.size()));
    generic_geometry_nif.insert(generic_geometry_nif.end(), generic_geometry_type.begin(), generic_geometry_type.end());
    generic_geometry_nif.push_back(0); generic_geometry_nif.push_back(0); // Block type index.
    append_u32(generic_geometry_nif, 0); // No groups.
    const auto append_generic_float = [&generic_geometry_nif, &append_u32](float value) {
        uint32_t raw = 0; std::memcpy(&raw, &value, sizeof(raw)); append_u32(generic_geometry_nif, raw);
    };
    generic_geometry_nif.push_back(3); generic_geometry_nif.push_back(0); // Three vertices.
    generic_geometry_nif.push_back(1); // Has vertices (no 10.1 keep/compress flags).
    for (const auto point : {std::array<float, 3>{0,0,0}, {1,0,0}, {0,1,0}})
        for (float coordinate : point) append_generic_float(coordinate);
    generic_geometry_nif.push_back(0); generic_geometry_nif.push_back(0); // No UV sets.
    generic_geometry_nif.push_back(0); // No normals.
    generic_geometry_nif.insert(generic_geometry_nif.end(), 16, 0); // Bounds.
    generic_geometry_nif.push_back(0); // No vertex colors.
    generic_geometry_nif.push_back(0); generic_geometry_nif.push_back(0); // Consistency flags.
    generic_geometry_nif.push_back(1); generic_geometry_nif.push_back(0); // One triangle.
    append_u32(generic_geometry_nif, 3); // Three triangle points.
    for (uint16_t index : {uint16_t{0}, uint16_t{1}, uint16_t{2}}) {
        generic_geometry_nif.push_back(static_cast<uint8_t>(index));
        generic_geometry_nif.push_back(static_cast<uint8_t>(index >> 8));
    }
    generic_geometry_nif.push_back(0); generic_geometry_nif.push_back(0); // No match groups.
    append_u32(generic_geometry_nif, 0); // No roots.
    sunder::nif::Document generic_geometry_document;
    sunder::nif::Scene generic_geometry_scene;
    if (!generic_geometry_document.parse(generic_geometry_nif, error) ||
        !generic_geometry_scene.parse(generic_geometry_document, error) ||
        generic_geometry_scene.geometries().size() != 1 ||
        generic_geometry_scene.geometries().front().positions.size() != 9 ||
        generic_geometry_scene.geometries().front().indices.size() != 3) {
        std::cerr << "Generic NetImmerse 10.0.1.0 triangle data layout failed: " << error << '\n';
        return 1;
    }

    // NetImmerse 3.3 and 4.x store normals, bounds, and colors before the UV
    // flags. Only 4.0.0.2 includes the separate Has UV boolean.
    const auto make_legacy_geometry = [&](uint32_t version, const std::string& header) {
        std::vector<uint8_t> bytes(header.begin(), header.end());
        append_u32(bytes, version);
        append_u32(bytes, 1); // One block.
        const std::string type = "NiTriShapeData";
        append_u32(bytes, static_cast<uint32_t>(type.size()));
        bytes.insert(bytes.end(), type.begin(), type.end());
        bytes.push_back(3); bytes.push_back(0); // Three vertices.
        const auto append_legacy_bool = [&bytes, &append_u32, version](bool value) {
            if (version <= 0x04000002u) append_u32(bytes, value ? 1u : 0u);
            else bytes.push_back(value ? 1u : 0u);
        };
        append_legacy_bool(true); // Has vertices.
        const auto append_legacy_float = [&bytes, &append_u32](float value) {
            uint32_t raw = 0;
            std::memcpy(&raw, &value, sizeof(raw));
            append_u32(bytes, raw);
        };
        for (const auto point : {std::array<float, 3>{0,0,0}, {1,0,0}, {0,1,0}})
            for (float coordinate : point) append_legacy_float(coordinate);
        append_legacy_bool(true); // Has normals.
        for (const auto point : {std::array<float, 3>{0,0,1}, {0,0,1}, {0,0,1}})
            for (float coordinate : point) append_legacy_float(coordinate);
        for (float value : {0.0f, 0.0f, 0.0f, 1.0f}) append_legacy_float(value); // Bounds.
        append_legacy_bool(false); // No vertex colors.
        bytes.push_back(1); bytes.push_back(0); // One UV set in Data Flags.
        if (version <= 0x04000002u) append_u32(bytes, 1); // Has UV, through 4.0.0.2.
        for (const auto uv : {std::array<float, 2>{0,0}, {1,0}, {0,1}})
            for (float coordinate : uv) append_legacy_float(coordinate);
        bytes.push_back(1); bytes.push_back(0); // One triangle.
        append_u32(bytes, 3); // Three triangle points.
        for (uint16_t index : {uint16_t{0}, uint16_t{1}, uint16_t{2}}) {
            bytes.push_back(static_cast<uint8_t>(index));
            bytes.push_back(static_cast<uint8_t>(index >> 8));
        }
        bytes.push_back(0); bytes.push_back(0); // No match groups.
        append_u32(bytes, 0); // No roots.
        return bytes;
    };
    for (const auto& [version, header] : {
             std::pair<uint32_t, std::string>{0x0330000Du, "NetImmerse File Format, Version 3.3.0.13\n"},
             std::pair<uint32_t, std::string>{0x04000002u, "NetImmerse File Format, Version 4.0.0.2\n"},
             std::pair<uint32_t, std::string>{0x04020100u, "NetImmerse File Format, Version 4.2.1.0\n"}}) {
        const auto bytes = make_legacy_geometry(version, header);
        sunder::nif::Document document;
        sunder::nif::Scene scene;
        if (!document.parse(bytes, error) || !scene.parse(document, error) ||
            scene.geometries().size() != 1 ||
            scene.geometries().front().positions.size() != 9 ||
            scene.geometries().front().normals.size() != 9 ||
            scene.geometries().front().uvs.size() != 6) {
            std::cerr << "Legacy " << header.substr(header.find("Version ") + 8, header.size())
                      << " geometry parse failed: " << error << '\n';
            return 1;
        }
    }

    // NetImmerse booleans are 32-bit in 4.0.0.2 and one byte from 4.1.0.1.
    // Oblivion's 4.2.1.0 marker_map.nif includes a bounding volume, so reading
    // this flag at the old width shifts the volume type to 768 and rejects it.
    for (const auto& [version, header, has_bounds] : {
             std::tuple<uint32_t, std::string, bool>{0x04000002u,
                 "NetImmerse File Format, Version 4.0.0.2\n", false},
             std::tuple<uint32_t, std::string, bool>{0x04020100u,
                 "NetImmerse File Format, Version 4.2.1.0\n", true}}) {
        std::vector<uint8_t> legacy_node(header.begin(), header.end());
        append_u32(legacy_node, version);
        append_u32(legacy_node, 1); // One block.
        const std::string node_type = "NiNode";
        append_u32(legacy_node, static_cast<uint32_t>(node_type.size()));
        legacy_node.insert(legacy_node.end(), node_type.begin(), node_type.end());
        append_u32(legacy_node, 4); // Name length.
        legacy_node.insert(legacy_node.end(), {'R', 'o', 'o', 't'});
        append_u32(legacy_node, 0xffffffffu); // No linked extra data.
        append_u32(legacy_node, 0xffffffffu); // No controller.
        legacy_node.push_back(0); legacy_node.push_back(0); // 16-bit flags.
        legacy_node.insert(legacy_node.end(), 48, 0); // Translation and rotation.
        append_u32(legacy_node, 0x3f800000u); // Scale = 1.
        legacy_node.insert(legacy_node.end(), 12, 0); // Velocity.
        append_u32(legacy_node, 0); // No properties.
        if (version < 0x04010001u) append_u32(legacy_node, has_bounds ? 1u : 0u);
        else legacy_node.push_back(has_bounds ? 1u : 0u);
        if (has_bounds) {
            append_u32(legacy_node, 0); // Sphere bounding volume.
            legacy_node.insert(legacy_node.end(), 16, 0); // Center and radius.
        }
        append_u32(legacy_node, 0); // No children.
        append_u32(legacy_node, 1); // One root.
        append_u32(legacy_node, 0); // Block zero is the root.
        sunder::nif::Document node_document;
        sunder::nif::Scene node_scene;
        if (!node_document.parse(legacy_node, error) || !node_scene.parse(node_document, error) ||
            node_scene.nodes().size() != 1 || node_scene.nodes().front().name != "Root") {
            std::cerr << "NetImmerse " << header.substr(header.find("Version ") + 8)
                      << " boolean/bounds layout failed: " << error << '\n';
            return 1;
        }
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

    // Oblivion NiStencilProperty has no flag word and keeps Draw Mode.
    // A following material name catches a two-byte short read.
    std::vector<uint8_t> stencil_nif;
    const std::string stencil_header = "Gamebryo File Format, Version 20.0.0.4\n";
    stencil_nif.insert(stencil_nif.end(), stencil_header.begin(), stencil_header.end());
    append_u32(stencil_nif, 0x14000004u);
    stencil_nif.push_back(1);
    append_u32(stencil_nif, 11);
    append_u32(stencil_nif, 2);
    append_u32(stencil_nif, 11);
    const auto append_stencil_export = [&stencil_nif](const std::string& value) {
        stencil_nif.push_back(static_cast<uint8_t>(value.size() + 1));
        stencil_nif.insert(stencil_nif.end(), value.begin(), value.end());
        stencil_nif.push_back(0);
    };
    append_stencil_export("author");
    append_stencil_export("process");
    append_stencil_export("export");
    stencil_nif.push_back(2); stencil_nif.push_back(0);
    const auto append_type_name = [&](const std::string& name) {
        append_u32(stencil_nif, static_cast<uint32_t>(name.size()));
        stencil_nif.insert(stencil_nif.end(), name.begin(), name.end());
    };
    append_type_name("NiStencilProperty");
    append_type_name("NiMaterialProperty");
    stencil_nif.push_back(0); stencil_nif.push_back(0);
    stencil_nif.push_back(1); stencil_nif.push_back(0);
    append_u32(stencil_nif, 0);
    const auto append_named_net = [&](const std::string& name) {
        append_u32(stencil_nif, static_cast<uint32_t>(name.size()));
        stencil_nif.insert(stencil_nif.end(), name.begin(), name.end());
        append_u32(stencil_nif, 0);
        append_u32(stencil_nif, 0xffffffffu);
    };
    append_named_net("");
    stencil_nif.push_back(1); // Stencil enabled.
    for (int field = 0; field < 7; ++field) append_u32(stencil_nif, field == 6 ? 3u : 0u);
    append_named_net("Mat");
    for (int component = 0; component < 12; ++component) append_u32(stencil_nif, 0);
    append_u32(stencil_nif, 0x41200000u); // Glossiness 10.
    append_u32(stencil_nif, 0x3f800000u); // Alpha 1.
    append_u32(stencil_nif, 1);
    append_u32(stencil_nif, 0);
    sunder::nif::Document stencil_document;
    sunder::nif::Scene stencil_scene;
    if (!stencil_document.parse(stencil_nif, error) ||
        !stencil_scene.parse(stencil_document, error) ||
        stencil_scene.materials().size() != 1) {
        std::cerr << "Oblivion NiStencilProperty/NiMaterialProperty alignment failed: "
                  << error << '\n';
        return 1;
    }

    // Manager-controlled blend interpolators omit the manual interp block.
    // Reading it would consume the following extra-data name.
    std::vector<uint8_t> blend;
    blend.push_back(1); // Flags: manager controlled.
    blend.push_back(0); // Empty interpolator array.
    append_u32(blend, 0); // Weight threshold.
    sunder::nif::Reader blend_reader(blend);
    if (!schema.skip_block(blend_reader, "NiBlendTransformInterpolator", 0x0A020000u,
                           error, 11, 11) || blend_reader.tell() != blend.size()) {
        std::cerr << "Manager-controlled NiBlendTransformInterpolator over-read at "
                  << blend_reader.tell() << "/" << blend.size() << ": " << error << '\n';
        return 1;
    }

    // TES4 10.1.0.106 blend interpolators store Manager Controlled before the
    // ushort array; the versioned fields must leave the following block aligned.
    std::vector<uint8_t> legacy_blend{0}; // Manager controlled prefix.
    append_u16(legacy_blend, 1); // Array size.
    append_u16(legacy_blend, 1); // Array grow by.
    append_u32(legacy_blend, 0xffffffffu); // Interpolator reference.
    append_u32(legacy_blend, 0); // Weight.
    append_u32(legacy_blend, 0); // Normalized weight.
    append_u32(legacy_blend, 0); // Priority.
    append_u32(legacy_blend, 0); // Ease spinner.
    legacy_blend.push_back(0); // Manager controlled.
    append_u32(legacy_blend, 0); // Weight threshold.
    legacy_blend.push_back(0); // Only use highest weight.
    append_u16(legacy_blend, 0); // Interp count.
    append_u16(legacy_blend, 0xffffu); // Single index.
    append_u32(legacy_blend, 0x80000000u); // High priority.
    append_u32(legacy_blend, 0x80000000u); // Next high priority.
    legacy_blend.insert(legacy_blend.end(), 12 + 16 + 4 + 3, 0); // NiQuatTransform + validity.
    sunder::nif::Reader legacy_blend_reader(legacy_blend);
    if (!schema.skip_block(legacy_blend_reader, "NiBlendTransformInterpolator", 0x0A01006Au,
                           error, 10, 5) || legacy_blend_reader.tell() != legacy_blend.size()) {
        std::cerr << "10.1.0.106 NiBlendTransformInterpolator layout failed at "
                  << legacy_blend_reader.tell() << "/" << legacy_blend.size() << ": " << error << '\n';
        return 1;
    }

    // 10.0.1.2 HavokMaterial is one uint. The later Oblivion enum is absent,
    // and bhkNiTriStripsShape has no Scale vector until 10.1.0.0.
    std::vector<uint8_t> strips_shape;
    append_u32(strips_shape, 0);
    append_u32(strips_shape, 0x3dcccccdu);
    for (int i = 0; i < 20; ++i) strips_shape.push_back(0);
    append_u32(strips_shape, 1);
    append_u32(strips_shape, 1);
    append_u32(strips_shape, 2);
    append_u32(strips_shape, 1);
    append_u32(strips_shape, 1);
    sunder::nif::Reader strips_reader(strips_shape);
    if (!schema.skip_block(strips_reader, "bhkNiTriStripsShape", 0x0A000102u,
                           error, 0, 3) || strips_reader.tell() != strips_shape.size()) {
        std::cerr << "10.0.1.2 bhkNiTriStripsShape size "
                  << strips_reader.tell() << "/" << strips_shape.size() << ": " << error << '\n';
        return 1;
    }

    // 10.0.1.2 Oblivion exports insert one zero dword before the first block.
    std::vector<uint8_t> legacy_node;
    const std::string legacy_header = "NetImmerse File Format, Version 10.0.1.2\n";
    legacy_node.insert(legacy_node.end(), legacy_header.begin(), legacy_header.end());
    append_u32(legacy_node, 0x0A000102u);
    append_u32(legacy_node, 1);
    append_u32(legacy_node, 3);
    const auto append_legacy_export = [&legacy_node](const std::string& value) {
        legacy_node.push_back(static_cast<uint8_t>(value.size() + 1));
        legacy_node.insert(legacy_node.end(), value.begin(), value.end());
        legacy_node.push_back(0);
    };
    append_legacy_export("author");
    append_legacy_export("process");
    append_legacy_export("export");
    legacy_node.push_back(1); legacy_node.push_back(0);
    append_u32(legacy_node, 6);
    legacy_node.insert(legacy_node.end(), {'N','i','N','o','d','e'});
    legacy_node.push_back(0); legacy_node.push_back(0);
    append_u32(legacy_node, 0);
    append_u32(legacy_node, 0); // Alignment padding.
    const std::string legacy_name(40, 'R');
    append_u32(legacy_node, static_cast<uint32_t>(legacy_name.size()));
    legacy_node.insert(legacy_node.end(), legacy_name.begin(), legacy_name.end());
    append_u32(legacy_node, 0);
    append_u32(legacy_node, 0xffffffffu);
    legacy_node.push_back(0); legacy_node.push_back(0);
    for (int i = 0; i < 48; ++i) legacy_node.push_back(0); // Translation and rotation.
    append_u32(legacy_node, 0x3f800000u);
    append_u32(legacy_node, 0);
    append_u32(legacy_node, 0xffffffffu);
    append_u32(legacy_node, 0);
    append_u32(legacy_node, 0);
    append_u32(legacy_node, 1);
    append_u32(legacy_node, 0);
    sunder::nif::Document legacy_document;
    sunder::nif::Scene legacy_scene;
    if (!legacy_document.parse(legacy_node, error) ||
        !legacy_scene.parse(legacy_document, error) ||
        legacy_scene.nodes().empty() || legacy_scene.nodes().front().name != legacy_name) {
        std::cerr << "10.0.1.2 padded NiNode parse failed: " << error << '\n';
        return 1;
    }

    // Bethesda 20.0 NIFs use 0xffffffff as an absent sized string in some
    // particle modifier names. Keep the schema skip aligned for the modifier
    // base and its GrowFade fields (25 bytes total in 20.0.0.4).
    const std::vector<uint8_t> grow_fade_modifier(25, 0);
    std::vector<uint8_t> nullable_grow_fade = grow_fade_modifier;
    std::fill(nullable_grow_fade.begin(), nullable_grow_fade.begin() + 4, 0xff);
    sunder::nif::Reader grow_fade_reader(nullable_grow_fade);
    if (!schema.skip_block(grow_fade_reader, "NiPSysGrowFadeModifier", 0x14000004u,
                           error, 10, 11) || grow_fade_reader.tell() != nullable_grow_fade.size()) {
        std::cerr << "20.0.0.4 nullable NiPSysGrowFadeModifier skip failed: " << error << '\n';
        return 1;
    }
    std::vector<uint8_t> nullable_position(13, 0);
    std::fill(nullable_position.begin(), nullable_position.begin() + 4, 0xff);
    sunder::nif::Reader position_reader(nullable_position);
    if (!schema.skip_block(position_reader, "NiPSysPositionModifier", 0x14000004u,
                           error, 10, 11) || position_reader.tell() != nullable_position.size()) {
        std::cerr << "20.0.0.4 nullable NiPSysPositionModifier skip failed: " << error << '\n';
        return 1;
    }
    sunder::scene::Scene source;
    sunder::scene::Node collision_owner;
    collision_owner.name = "DoorRoot";
    collision_owner.has_collision_object = true;
    collision_owner.meshes.push_back(0);
    source.nodes.push_back(collision_owner);
    sunder::scene::Mesh skinned_mesh;
    skinned_mesh.name = "Body";
    skinned_mesh.positions = {0, 0, 0};
    skinned_mesh.skin = 0;
    skinned_mesh.skin_weights = {{{0, 0.75f}, {1, 0.25f}}};
    source.meshes.push_back(skinned_mesh);
    sunder::scene::Skin skin;
    skin.skeleton_root = 0;
    skin.transform.translation[0] = 3.5f;
    sunder::scene::SkinBone bone;
    bone.node = 0;
    bone.bind_transform.scale = 0.5f;
    skin.bones.push_back(bone);
    source.skins.push_back(skin);
    sunder::scene::Material foliage;
    foliage.alpha_mode = sunder::scene::AlphaMode::Mask;
    foliage.alpha_cutoff = 0.42f;
    source.materials.push_back(foliage);
    sunder::scene::Scene restored;
    if (!sunder::scene::from_json(sunder::scene::to_json(source), restored, error)
        || restored.nodes.size() != 1
        || !restored.nodes.front().has_collision_object
        || restored.meshes.size() != 1
        || restored.meshes.front().skin != 0
        || restored.meshes.front().skin_weights.size() != 1
        || restored.meshes.front().skin_weights.front().size() != 2
        || restored.meshes.front().skin_weights.front()[1].bone != 1
        || restored.meshes.front().skin_weights.front()[1].weight < 0.249f
        || restored.skins.size() != 1
        || restored.skins.front().skeleton_root != 0
        || restored.skins.front().bones.front().bind_transform.scale < 0.499f
        || restored.skins.front().transform.translation[0] < 3.499f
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

    // A synthetic Morrowind skinned shape must carry NiSkinData's overall and
    // per-bone bind transforms, node links, and every vertex influence through
    // Sunder's portable scene conversion.
    std::vector<uint8_t> morrowind_skin_nif;
    const std::string morrowind_skin_header = "NetImmerse File Format, Version 4.0.0.2\n";
    morrowind_skin_nif.insert(morrowind_skin_nif.end(), morrowind_skin_header.begin(), morrowind_skin_header.end());
    const auto append_mw_u8 = [&morrowind_skin_nif](uint8_t value) { morrowind_skin_nif.push_back(value); };
    const auto append_mw_u16 = [&append_mw_u8](uint16_t value) {
        append_mw_u8(static_cast<uint8_t>(value)); append_mw_u8(static_cast<uint8_t>(value >> 8));
    };
    const auto append_mw_u32 = [&append_mw_u8](uint32_t value) {
        for (int byte = 0; byte < 4; ++byte) append_mw_u8(static_cast<uint8_t>(value >> (byte * 8)));
    };
    const auto append_mw_float = [&append_mw_u32](float value) {
        uint32_t raw = 0; std::memcpy(&raw, &value, sizeof(raw)); append_mw_u32(raw);
    };
    const auto append_mw_string = [&append_mw_u32, &append_mw_u8](const std::string& value) {
        append_mw_u32(static_cast<uint32_t>(value.size()));
        for (const char byte : value) append_mw_u8(static_cast<uint8_t>(byte));
    };
    append_mw_u32(0x04000002u);
    append_mw_u32(6);
    const auto append_mw_transform = [&append_mw_float](float tx, float ty, float tz, float scale) {
        for (float value : {1.0f,0.0f,0.0f, 0.0f,1.0f,0.0f, 0.0f,0.0f,1.0f}) append_mw_float(value);
        append_mw_float(tx); append_mw_float(ty); append_mw_float(tz); append_mw_float(scale);
    };
    const auto append_mw_av = [&append_mw_string, &append_mw_u32, &append_mw_u16,
                               &append_mw_float](const std::string& name) {
        append_mw_string(name);
        append_mw_u32(0xffffffffu); append_mw_u32(0xffffffffu); // Extra data/controller.
        append_mw_u16(0); // Flags.
        append_mw_float(0); append_mw_float(0); append_mw_float(0); // Translation.
        for (float value : {1.0f,0.0f,0.0f, 0.0f,1.0f,0.0f, 0.0f,0.0f,1.0f}) append_mw_float(value);
        append_mw_float(1); // Scale.
        append_mw_float(0); append_mw_float(0); append_mw_float(0); // Velocity.
        append_mw_u32(0); // Properties.
        append_mw_u32(0); // No bounding volume (4.0.0.2 bool width).
    };

    append_mw_string("NiNode");
    append_mw_av("Root");
    append_mw_u32(2); append_mw_u32(1); append_mw_u32(5); // Shape and bone children.
    append_mw_string("NiTriShape");
    append_mw_av("Body");
    append_mw_u32(2); append_mw_u32(3); // Geometry data and skin instance.
    append_mw_string("NiTriShapeData");
    append_mw_u16(1); // One vertex.
    append_mw_u32(1); append_mw_float(0); append_mw_float(0); append_mw_float(0); // Vertex.
    append_mw_u32(0); // No normals.
    append_mw_float(0); append_mw_float(0); append_mw_float(0); append_mw_float(1); // Bounds.
    append_mw_u32(0); // No vertex colors.
    append_mw_u16(0); append_mw_u32(0); // No UVs.
    append_mw_u16(0); append_mw_u32(0); append_mw_u16(0); // No triangles, points, or groups.
    append_mw_string("NiSkinInstance");
    append_mw_u32(4); append_mw_u32(5); // Skin data and skeleton root.
    append_mw_u32(1); append_mw_u32(5); // One bone node.
    append_mw_string("NiSkinData");
    append_mw_transform(4.25f, 0, 0, 1); // Skin transform.
    append_mw_u32(1); append_mw_u32(0xffffffffu); // Bone count, no partition.
    append_mw_transform(0, 2.5f, 0, 0.5f); // Bone bind transform.
    append_mw_float(0); append_mw_float(0); append_mw_float(0); append_mw_float(1); // Bone bound.
    append_mw_u16(1); append_mw_u16(0); append_mw_float(0.75f); // Vertex influence.
    append_mw_string("NiNode");
    append_mw_av("Bip01 Spine");
    append_mw_u32(0); // No children.
    append_mw_u32(1); append_mw_u32(0); // Root list.

    sunder::scene::Scene portable_skin_scene;
    sunder::NIFConverter skin_converter;
    if (!skin_converter.parse_scene(morrowind_skin_nif, portable_skin_scene) ||
        portable_skin_scene.skins.size() != 1 || portable_skin_scene.meshes.empty() ||
        portable_skin_scene.nodes.size() != 6 || portable_skin_scene.nodes[1].meshes.size() != 1) {
        std::cerr << "Morrowind skin fixture did not convert to a portable scene: "
                  << skin_converter.last_error() << '\n';
        return 1;
    }
    const auto& portable_mesh = portable_skin_scene.meshes[0];
    const auto& portable_rig = portable_skin_scene.skins[0];
    if (portable_mesh.skin != 0 || portable_mesh.skin_weights.size() != 1 ||
        portable_mesh.skin_weights[0].size() != 1 || portable_mesh.skin_weights[0][0].bone != 0 ||
        std::abs(portable_mesh.skin_weights[0][0].weight - 0.75f) > 0.001f ||
        portable_rig.skeleton_root != 5 || portable_rig.bones.size() != 1 ||
        portable_rig.bones[0].node != 5 ||
        std::abs(portable_rig.transform.translation[0] - 4.25f) > 0.001f ||
        std::abs(portable_rig.bones[0].bind_transform.translation[1] - 2.5f) > 0.001f ||
        std::abs(portable_rig.bones[0].bind_transform.scale - 0.5f) > 0.001f) {
        std::cerr << "Morrowind skin influences, skeleton links, or bind transforms were lost\n";
        return 1;
    }
    std::cout << "Loaded nif.xml: schema definitions available\n";
    return 0;
}
