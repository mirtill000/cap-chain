/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "key_sets.h"

namespace quick_keys {

KeySets load();
bool save(const KeySets& keys);

// Remotes calls them, so that the keys follow their signals and macros.
void forgetSignals(const std::vector<std::size_t>& slots);
void renameMacro(std::string_view from, const std::string& to);
void forgetMacro(std::string_view name);

}  // namespace quick_keys
