/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace launcher {

// What the right tile of the dashboard shows.
struct Shortcut {
    enum class Kind : std::uint8_t {
        Pet,
        App,
        // A macro of Remotes, sent without leaving the dashboard.
        Macro,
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

Shortcut loadShortcut();
bool saveShortcut(const Shortcut& shortcut);

// Remotes calls them, so that the tile follows its macro.
void renameMacroShortcut(std::string_view from, const std::string& to);
void removeMacroShortcut(std::string_view name);

}  // namespace launcher
