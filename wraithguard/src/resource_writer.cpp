/**
 * @file wraithguard/src/resource_writer.cpp
 * @brief resource writer.
 */

// wraithguard/src/resource_writer.cpp
#include "wraithguard/resource_writer.hpp"
#include "wraithguard/export_layout.hpp"


#include <sunder/nif_converter.hpp>
#include <sunder/image_converter.hpp>
#include <sunder/video_converter.hpp>

#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <cctype>

namespace fs = std::filesystem;

namespace wraithguard {

struct ResourceWriter::Impl {
    ConversionContext ctx;
    std::string last_error;
    explicit Impl(const ConversionContext& c) : ctx(c) {}

    void fail(const std::string& e) { last_error = e; }

    std::string data_root() const { return ExportLayout::plugin_root(ctx); }
    std::string meshes_root() const { return ExportLayout::meshes_dir(ctx); }
    std::string textures_root() const { return ExportLayout::textures_dir(ctx); }
};

ResourceWriter::ResourceWriter(const ConversionContext& ctx)
    : m_impl(std::make_unique<Impl>(ctx)) {}

ResourceWriter::~ResourceWriter() = default;

const std::string& ResourceWriter::error() const {
    return m_impl->last_error;
}

bool ResourceWriter::write_plugin_header(const keening::ESMReader& reader) {
    ExportLayout::ensure_dirs(m_impl->ctx);
    const fs::path out = fs::path(m_impl->data_root()) /
                         (m_impl->ctx.identity.plugin_name + ".header.json");
    std::ofstream f(out);
    if (!f) {
        m_impl->fail("cannot write " + out.string());
        return false;
    }
    f << "{\n"
      << "  \"plugin_name\": \"" << reader.get_plugin_name() << "\",\n"
      << "  \"path\": \"" << reader.get_file_path() << "\",\n"
      << "  \"game_id\": \"" << m_impl->ctx.identity.game_id << "\"\n"
      << "}\n";
    if (!f) {
        m_impl->fail("write failed: " + out.string());
        return false;
    }
    return true;
}

namespace {

std::string escape_godot_string(const std::string& value) {
    std::string out;
    out.reserve(value.size() + 8);
    for (char c : value) {
        if (c == '\\' || c == '"') out.push_back('\\');
        if (c == '\n') { out += "\\n"; continue; }
        if (c == '\r') { out += "\\r"; continue; }
        if (c == '\t') { out += "\\t"; continue; }
        out.push_back(c);
    }
    return out;
}
}

bool ResourceWriter::write_record_list(const std::string& record_type,
                                       const std::vector<keening::RecordView>& records) {
    ExportLayout::ensure_dirs(m_impl->ctx);
    const fs::path dir = fs::path(m_impl->data_root()) / "resources";
    std::error_code ec;
    fs::create_directories(dir, ec);
    if (ec) { m_impl->fail("cannot create " + dir.string() + ": " + ec.message()); return false; }

    // One typed aggregate resource per record type. The canonical .km/.kp
    // remains authoritative for complete/lossless record data; this resource is
    // the editor/runtime index and deliberately avoids one-file-per-record.
    const fs::path out = dir / (record_type + ".tres");
    std::ofstream f(out);
    if (!f) { m_impl->fail("cannot write " + out.string()); return false; }
    f << "[gd_resource type=\"Resource\" format=3]\n\n[resource]\n"
      << "metadata/kagrenac_record_type = \"" << escape_godot_string(record_type) << "\"\n"
      << "metadata/kagrenac_record_count = " << records.size() << "\n"
      << "metadata/kagrenac_source = \"" << escape_godot_string(m_impl->ctx.identity.plugin_name) << "\"\n";

    // Keep a compact list of logical IDs. Full subrecords remain in the
    // canonical binary so resource files stay small and readable on mobile.
    std::vector<std::string> ids;
    ids.reserve(records.size());
    for (const auto& view : records) {
        if (!view || !view.record) continue;
        std::string id;
        if (const auto* name = view.record->find("NAME")) id = name->as_string();
        if (id.empty()) id = record_type + "_" + std::to_string(view.index);
        ids.push_back(id);
    }
    f << "metadata/kagrenac_ids = PackedStringArray(";
    for (size_t i = 0; i < ids.size(); ++i) {
        if (i) f << ", ";
        f << "\"" << escape_godot_string(ids[i]) << "\"";
    }
    f << ")\n";

    std::ofstream index(dir / (record_type + ".json"));
    if (!index) { m_impl->fail("cannot write " + (dir / (record_type + ".json")).string()); return false; }
    index << "{\n  \"record_type\": \"" << escape_godot_string(record_type)
          << "\",\n  \"count\": " << records.size() << "\n}\n";
    if (!f || !index) { m_impl->fail("write failed for " + record_type); return false; }
    return true;
}

bool ResourceWriter::write_world_data(const keening::tes3::WorldData& world) {
    ExportLayout::ensure_dirs(m_impl->ctx);
    const fs::path dir = fs::path(m_impl->data_root());
    std::error_code ec;
    fs::create_directories(dir, ec);
    if (ec) {
        m_impl->fail("cannot create " + dir.string() + ": " + ec.message());
        return false;
    }
    const fs::path out = dir / "_world_summary.json";
    std::ofstream f(out);
    if (!f) {
        m_impl->fail("cannot write " + out.string());
        return false;
    }
    f << "{\n"
      << "  \"cells\": " << world.cells.size() << ",\n"
      << "  \"lands\": " << world.lands.size() << ",\n"
      << "  \"statics\": " << world.statics.size() << ",\n"
      << "  \"npcs\": " << world.npcs.size() << ",\n"
      << "  \"weapons\": " << world.weapons.size() << ",\n"
      << "  \"armors\": " << world.armors.size() << "\n"
      << "}\n";
    return static_cast<bool>(f);
}

bool ResourceWriter::write_gltf_mesh(const std::string& nif_path,
                                     const std::vector<uint8_t>& nif_data) {
    ExportLayout::ensure_dirs(m_impl->ctx);
    fs::path rel = fs::path(nif_path).filename();
    fs::path out = fs::path(m_impl->meshes_root()) / rel;
    out.replace_extension(".gltf");
    std::error_code ec;
    fs::create_directories(out.parent_path(), ec);
    if (ec) {
        m_impl->fail("cannot create " + out.parent_path().string() + ": " + ec.message());
        return false;
    }
    sunder::NIFConverter converter;
    sunder::NIFInfo info;
    if (!converter.parse(nif_data, info)) {
        m_impl->fail("NIF parse failed for " + nif_path + ": " + converter.last_error());
        return false;
    }
    if (!converter.to_gltf(info, out.string())) {
        m_impl->fail("glTF export failed for " + nif_path + ": " + converter.last_error());
        return false;
    }
    return true;
}

bool ResourceWriter::write_texture(const std::string& texture_path,
                                   const std::vector<uint8_t>& texture_data) {
    ExportLayout::ensure_dirs(m_impl->ctx);
    fs::path rel = fs::path(texture_path).filename();
    fs::path out = fs::path(m_impl->textures_root()) / rel;
    out.replace_extension(".png");
    std::error_code ec;
    fs::create_directories(out.parent_path(), ec);
    if (ec) {
        m_impl->fail("cannot create " + out.parent_path().string() + ": " + ec.message());
        return false;
    }
    sunder::ImageConverter converter;
    if (!converter.convert_to_png(texture_data, out.string())) {
        m_impl->fail("texture conversion failed for " + texture_path + ": " + converter.last_error());
        return false;
    }
    return true;
}

bool ResourceWriter::write_video(const std::string& video_path,
                                 const std::vector<uint8_t>& video_data) {
    ExportLayout::ensure_dirs(m_impl->ctx);
    fs::path out = fs::path(ExportLayout::video_dir(m_impl->ctx)) /
                   fs::path(video_path).filename();
    out.replace_extension(".ogv");
    std::error_code ec;
    fs::create_directories(out.parent_path(), ec);
    if (ec) {
        m_impl->fail("cannot create " + out.parent_path().string() + ": " + ec.message());
        return false;
    }
    sunder::BikConverter converter;
    if (!converter.is_available()) {
        m_impl->fail("video conversion requires FFmpeg for " + video_path);
        return false;
    }
    // FFmpeg's portable file API is used internally. The source bytes never
    // enter the export tree and the temporary is removed immediately.
    fs::path tmp = fs::temp_directory_path() / ("wraithguard_" + std::to_string(video_data.size()) + ".bik");
    {
        std::ofstream tf(tmp, std::ios::binary);
        if (!tf) { m_impl->fail("cannot create temporary video input"); return false; }
        tf.write(reinterpret_cast<const char*>(video_data.data()), static_cast<std::streamsize>(video_data.size()));
    }
    const bool ok = converter.convert_to_ogv(tmp.string(), out.string());
    std::error_code remove_ec; fs::remove(tmp, remove_ec);
    if (!ok) {
        m_impl->fail("video conversion failed for " + video_path);
        return false;
    }
    return true;
}

} // namespace wraithguard
