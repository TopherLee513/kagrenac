/**
 * @file keening/include/keening/keening.hpp
 * @brief Umbrella header for the Keening plugin parsing and world data APIs.
 */

// keening/include/keening/keening.hpp
// Public umbrella. Prefer including specific headers when possible.
#pragma once

#include "keening/core/plugin_binary.hpp"

// Core (format-agnostic)
#include "keening/core/core.hpp"

// Game-aware helpers
#include "keening/core/game_context.hpp"
#include "keening/core/game_reader.hpp"

// Semantic game layers. The build defines these macros for installed consumers.
#ifndef KEENING_ENABLE_TES3
#define KEENING_ENABLE_TES3 1
#endif
#ifndef KEENING_ENABLE_TES4
#define KEENING_ENABLE_TES4 0
#endif

#if KEENING_ENABLE_TES3
#include "keening/tes3/records.hpp"
#include "keening/tes3/world_data.hpp"
#include "keening/tes3/record_parser.hpp"
#include "keening/tes3/world_serializer.hpp"
#endif

#if KEENING_ENABLE_TES4
#include "keening/tes4/records.hpp"
#include "keening/tes4/record_parser.hpp"
#endif

// Shared utilities still living at top level
#include "keening/tes3/world_cache.hpp"
#include "keening/tes3/validator.hpp"
#include "keening/core/manipulator.hpp"
#include "keening/core/records_api.hpp"
#include "keening/text_exporter.hpp"
