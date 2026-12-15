/**
 * @file keening/include/keening/tes4/record_registry.hpp
 * @brief record registry.
 */

// keening/include/keening/tes4/record_registry.hpp
// TES4 (Oblivion) fourCC → handler registry. Single-pass parse into WorldData.
#pragma once

#include "keening/core/record_registry.hpp"
#include "keening/tes4/records.hpp"

namespace keening::tes4 {

class RecordParser;

/** Context passed to every TES4 record handler. */
struct ParseContext {
    WorldData& world;
    RecordParser& parser;
    GameId game_id = GameId::Tes4;
};

using Tes4RecordRegistry = keening::RecordRegistry<ParseContext>;

/**
 * Built-in TES4 registry for types with implemented ingest handlers.
 * Additional fourCCs can be registered as parsers land.
 * Safe for concurrent read-only dispatch.
 */
const Tes4RecordRegistry& tes4_record_registry();

} // namespace keening::tes4
