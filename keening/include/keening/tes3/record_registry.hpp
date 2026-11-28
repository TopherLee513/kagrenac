/**
 * @file keening/include/keening/tes3/record_registry.hpp
 * @brief record registry.
 */

// keening/include/keening/tes3/record_registry.hpp
// TES3 fourCC → handler registry. Single-pass parse into WorldData.
#pragma once

#include "keening/core/record_registry.hpp"
#include "keening/tes3/world_data.hpp"

namespace keening::tes3 {

class RecordParser; // defined in record_parser.hpp

/** Context passed to every TES3 record handler. */
struct ParseContext {
    WorldData& world;
    RecordParser& parser;
};

using Tes3RecordRegistry = keening::RecordRegistry<ParseContext>;

/**
 * Built-in TES3 registry (STAT, CELL, LAND, NPC_, …).
 * Constructed once; safe for concurrent read-only dispatch.
 */
const Tes3RecordRegistry& tes3_record_registry();

} // namespace keening::tes3
