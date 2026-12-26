/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "shortcut.h"

#include <hal/hal.h>

namespace {

constexpr char SavedKey[]              = "dash_tile";
constexpr std::string_view AppPrefix   = "app:";
constexpr std::string_view MacroPrefix = "macro:";
// Its name until 0.14.0, that can be in the saved choice.
constexpr std::string_view RecorderName   = "Recorder";
constexpr std::string_view QuickNotesName = "Quick Notes";

bool startsWith(std::string_view text, std::string_view start)
{
    return text.size() > start.size() && text.substr(0, start.size()) == start;
}

}  // namespace

namespace launcher {

std::string serializeShortcut(const Shortcut& shortcut)
{
    if (shortcut.kind == Shortcut::Kind::Pet) {
        return {};
    }
    return std::string(shortcut.kind == Shortcut::Kind::App ? AppPrefix : MacroPrefix) + shortcut.name;
}

Shortcut parseShortcut(std::string_view text)
{
    if (startsWith(text, AppPrefix)) {
        const auto name = text.substr(AppPrefix.size());
        return {Shortcut::Kind::App, std::string(name == RecorderName ? QuickNotesName : name)};
    }
    if (startsWith(text, MacroPrefix)) {
        return {Shortcut::Kind::Macro, std::string(text.substr(MacroPrefix.size()))};
    }
    return {};
}

Shortcut loadShortcut()
{
    return parseShortcut(GetHAL().loadAppText(SavedKey));
}

bool saveShortcut(const Shortcut& shortcut)
{
    return GetHAL().saveAppText(SavedKey, serializeShortcut(shortcut));
}

void renameMacroShortcut(std::string_view from, const std::string& to)
{
    const auto shortcut = loadShortcut();
    if (shortcut.kind == Shortcut::Kind::Macro && shortcut.name == from) {
        saveShortcut({Shortcut::Kind::Macro, to});
    }
}

void removeMacroShortcut(std::string_view name)
{
    const auto shortcut = loadShortcut();
    if (shortcut.kind == Shortcut::Kind::Macro && shortcut.name == name) {
        saveShortcut({});
    }
}

}  // namespace launcher
