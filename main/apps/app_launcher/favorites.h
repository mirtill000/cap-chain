/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <string>
#include <vector>

// The apps chosen in Settings, by name. They stay in their own folders too.
namespace launcher {

std::vector<std::string> loadFavorites();
// Adds the app at the end, or removes it.
bool setFavorite(const std::string& name, bool favorite);

}  // namespace launcher
