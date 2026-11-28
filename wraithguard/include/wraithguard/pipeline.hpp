// wraithguard/include/wraithguard/pipeline.hpp
#pragma once

/** @file
 * @brief Public Wraithguard API for staged plugin conversion and Godot project generation.
 */

#include "wraithguard/conversion_context.hpp"
#include "wraithguard/export_layout.hpp"

#include <keening/plugin.hpp>
#include <keening/tes3/world_data.hpp>

#include <memory>
#include <string>
#include <vector>

namespace wraithguard {

/**
 * @class Pipeline
 * @brief Single entry point for ESM → Godot conversion (and stream shell generation).
 *
 * All configuration lives in ConversionContext.
 * Run one stage, a subset, or the full ordered pipeline via run().
 *
 * @par Stage graphs
 * - **GodotStream**: Scenes → Verify only (no Parse, no Convert*).
 * - **GodotProject / Hybrid / Export**: Parse (multi-plugin load order) →
 *   Convert* → Terrain → Tres → Scenes → Verify.
 *
 * @note Callers must not request conversion stages under GodotStream; run(Stage)
 *       hard-rejects them.
 */
class Pipeline {
public:
    Pipeline();
    ~Pipeline();

    Pipeline(const Pipeline&) = delete;
    Pipeline& operator=(const Pipeline&) = delete;

    /** Set / replace the full conversion context. Required before run. */
    void set_context(ConversionContext ctx);
    const ConversionContext& context() const;

    /** Run every stage in order. */
    bool run();

    /** Run an explicit ordered list of stages. */
    bool run(const std::vector<Stage>& stages);

    /** Run a single stage. */
    bool run(Stage stage);

    /** Last error string (empty on success). */
    const std::string& error() const;

    /** Cumulative report from the last run / stage. */
    const ConversionReport& report() const;

    /** Access parsed world data after Stage::Parse (nullptr before). */
    const keening::tes3::WorldData* world_data() const;
    const keening::PluginDocument* plugin() const;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace wraithguard
