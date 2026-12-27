/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "favorites.h"

#include "shortcut.h"

#include <algorithm>
#include <hal/hal.h>

namespace {
constexpr char SavedKey[] = "favorites";
}

namespace launcher {

std::vector<std::string> loadFavorites()
{
    const std::string text = GetHAL().loadAppText(SavedKey);
    std::vector<std::string> names;
    for (const auto line : textLines(text)) {
        names.emplace_back(currentAppName(line));
    }
    return names;
}

bool setFavorite(const std::string& name, bool favorite)
{
    auto names = loadFavorites();
    names.erase(std::remove(names.begin(), names.end(), name), names.end());
    if (favorite) {
        names.push_back(name);
    }
    std::string text;
    for (const auto& other : names) {
        text += (text.empty() ? "" : "\n") + other;
    }
    return GetHAL().saveAppText(SavedKey, text);
}

}  // namespace launcher
