/**
 * @file wraithguard/include/wraithguard/scene_builder.hpp
 * @brief scene builder.
 */

// wraithguard/include/wraithguard/scene_builder.hpp
#pragma once

#include "wraithguard/conversion_context.hpp"

#include <keening/tes3/world_data.hpp>
#include <sunder/bsa_reader.hpp>

#include <memory>
#include <string>

namespace wraithguard {

/**
 * Builds Godot .tscn scenes from already-parsed WorldData.
 * Configured solely via ConversionContext.
 */
class SceneBuilder {
public:
    explicit SceneBuilder(const ConversionContext& ctx);
    ~SceneBuilder();

    SceneBuilder(const SceneBuilder&) = delete;
    SceneBuilder& operator=(const SceneBuilder&) = delete;

    /**
     * Build scenes for cells matching the context filter.
     * empty cell_names = all cells (subject to interior/exterior flags).
     */
    bool build(const keening::tes3::WorldData& world,
               const sunder::BSAInfo* bsa = nullptr);

    const std::string& error() const;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace wraithguard
