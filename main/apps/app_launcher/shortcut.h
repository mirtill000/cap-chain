/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <cstdint>
#include <string>
#include <cstddef>
#include <string_view>
#include <vector>

namespace launcher {

// What a tile of the dashboard shows.
struct Shortcut {
    enum class Kind : std::uint8_t {
        Pet,
        App,
        // A macro of Remotes, sent without leaving the dashboard.
        Macro,
        Weather,
        // When the next alarm rings.
        Alarm,
    };

    Kind kind = Kind::Pet;
    std::string name;

    bool operator==(const Shortcut& other) const
    {
        return kind == other.kind && name == other.name;
    }
};

std::string serializeShortcut(const Shortcut& shortcut);
// The pet for an empty or damaged text.
Shortcut parseShortcut(std::string_view text);

inline constexpr std::size_t MaximumShortcuts = 6;

// At first the weather and the tile of the older versions.
std::vector<Shortcut> loadShortcuts();
bool saveShortcuts(const std::vector<Shortcut>& shortcuts);

// The parts of a saved text, without the empty ones.
std::vector<std::string_view> textLines(std::string_view text);
// The name of an app that had another one in an older version.
std::string_view currentAppName(std::string_view name);

// Remotes calls them, so that a tile follows its macro.
void renameMacroShortcut(std::string_view from, const std::string& to);
void removeMacroShortcut(std::string_view name);

}  // namespace launcher
