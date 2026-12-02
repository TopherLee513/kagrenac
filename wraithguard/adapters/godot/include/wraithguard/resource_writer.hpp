/**
 * @file wraithguard/include/wraithguard/resource_writer.hpp
 * @brief resource writer.
 */

// wraithguard/include/wraithguard/resource_writer.hpp
#pragma once

#include "wraithguard/conversion_context.hpp"

#include <keening/core/plugin.hpp>
#include <keening/tes3/world_data.hpp>

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace wraithguard {

/**
 * Writes Godot .tres resources and converted asset files.
 * Configured solely via ConversionContext (no individual setters).
 */
class ResourceWriter {
public:
    explicit ResourceWriter(const ConversionContext& ctx);
    ~ResourceWriter();

    ResourceWriter(const ResourceWriter&) = delete;
    ResourceWriter& operator=(const ResourceWriter&) = delete;

    bool write_plugin_header(const keening::ESMReader& reader);
    bool write_record_list(const std::string& record_type,
                           const std::vector<keening::RecordView>& records);
    /** Typed WorldData → per-type .tres (preferred over raw ESMRecord lists). */
    bool write_world_data(const keening::tes3::WorldData& world);

    bool write_gltf_mesh(const std::string& nif_path,
                         const std::vector<uint8_t>& nif_data);
    bool write_texture(const std::string& texture_path,
                       const std::vector<uint8_t>& texture_data);
    bool write_video(const std::string& video_path,
                     const std::vector<uint8_t>& video_data);

    const std::string& error() const;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace wraithguard
