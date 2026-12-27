/**
 * @file kagrenac/workshop/include/vivec/tui.hpp
 * @brief tui.
 */

#pragma once

namespace vivec {

struct CommandArgs;

/** Run the dependency-free interactive terminal interface for Vivec. */
int run_tui();

/** @brief Command entry point for `vivec tui`. */
int cmd_tui(const CommandArgs& args);

} // namespace vivec
