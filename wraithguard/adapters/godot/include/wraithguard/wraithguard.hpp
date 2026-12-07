/**
 * @file wraithguard/include/wraithguard/wraithguard.hpp
 * @brief Umbrella include for the primary Wraithguard pipeline and asset APIs.
 */

// wraithguard/include/wraithguard/wraithguard.hpp
#pragma once

#include "wraithguard/godot_types.hpp"
#include "wraithguard/core/types.hpp"

/**
 * Wraithguard public surface.
 *
 * This header re-exports the primary Wraithguard types for callers that prefer
 * a single include. New code can include only the APIs it uses.
 */

#include "wraithguard/conversion_context.hpp"
#include "wraithguard/export_layout.hpp"
#include "wraithguard/pipeline.hpp"
#include "wraithguard/asset_input.hpp"
#include "wraithguard/asset_builder.hpp"

