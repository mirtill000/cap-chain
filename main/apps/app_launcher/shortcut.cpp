/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "shortcut.h"

#include <algorithm>
#include <array>
#include <hal/hal.h>

namespace {

constexpr char SavedKey[] = "dash_tiles";
// Only the right tile, before 0.24.0.
constexpr char OldKey[]                = "dash_tile";
constexpr std::string_view WeatherText = "weather";
constexpr std::string_view AlarmText   = "alarm";
constexpr std::string_view PetText     = "pet";
// No tile was wanted.
constexpr std::string_view NoneText    = "none";
constexpr std::string_view AppPrefix   = "app:";
constexpr std::string_view MacroPrefix = "macro:";

struct Renamed {
    std::string_view from;
    std::string_view to;
};

// Names of older versions, that can be in the saved choice.
constexpr std::array<Renamed, 6> RenamedApps = {{
    {"Recorder", "Quick Notes"},
    {"IMU Bubble Level", "Bubble Level"},
    {"Pomodoro Timer", "Pomodoro"},
    {"Remote", "BLE Remote"},
    {"Universal", "Universal Remote"},
    {"QR", "QR Codes"},
}};

bool startsWith(std::string_view text, std::string_view start)
{
    return text.size() > start.size() && text.substr(0, start.size()) == start;
}

}  // namespace

namespace launcher {

std::vector<std::string_view> textLines(std::string_view text)
{
    std::vector<std::string_view> lines;
    while (!text.empty()) {
        const auto end = std::min(text.find('\n'), text.size());
        if (end > 0) {
            lines.push_back(text.substr(0, end));
        }
        text.remove_prefix(std::min(end + 1, text.size()));
    }
    return lines;
}

std::string_view currentAppName(std::string_view name)
{
    for (const auto& renamed : RenamedApps) {
        if (name == renamed.from) {
            return renamed.to;
        }
    }
    return name;
}

std::string serializeShortcut(const Shortcut& shortcut)
{
    switch (shortcut.kind) {
        case Shortcut::Kind::App:
            return std::string(AppPrefix) + shortcut.name;
        case Shortcut::Kind::Macro:
            return std::string(MacroPrefix) + shortcut.name;
        case Shortcut::Kind::Weather:
            return std::string(WeatherText);
        case Shortcut::Kind::Alarm:
            return std::string(AlarmText);
        default:
            return std::string(PetText);
    }
}

Shortcut parseShortcut(std::string_view text)
{
    if (startsWith(text, AppPrefix)) {
        return {Shortcut::Kind::App, std::string(currentAppName(text.substr(AppPrefix.size())))};
    }
    if (startsWith(text, MacroPrefix)) {
        return {Shortcut::Kind::Macro, std::string(text.substr(MacroPrefix.size()))};
    }
    if (text == WeatherText) {
        return {Shortcut::Kind::Weather, {}};
    }
    return {text == AlarmText ? Shortcut::Kind::Alarm : Shortcut::Kind::Pet, {}};
}

std::vector<Shortcut> loadShortcuts()
{
    const std::string text = GetHAL().loadAppText(SavedKey);
    if (text.empty()) {
        return {{Shortcut::Kind::Weather, {}}, parseShortcut(GetHAL().loadAppText(OldKey))};
    }
    std::vector<Shortcut> shortcuts;
    for (const auto line : textLines(text)) {
        if (line != NoneText && shortcuts.size() < MaximumShortcuts) {
            shortcuts.push_back(parseShortcut(line));
        }
    }
    return shortcuts;
}

bool saveShortcuts(const std::vector<Shortcut>& shortcuts)
{
    std::string text(shortcuts.empty() ? NoneText : std::string_view{});
    for (const auto& shortcut : shortcuts) {
        text += (text.empty() ? "" : "\n") + serializeShortcut(shortcut);
    }
    return GetHAL().saveAppText(SavedKey, text);
}

void renameMacroShortcut(std::string_view from, const std::string& to)
{
    auto shortcuts = loadShortcuts();
    bool changed   = false;
    for (auto& shortcut : shortcuts) {
        if (shortcut.kind == Shortcut::Kind::Macro && shortcut.name == from) {
            shortcut.name = to;
            changed       = true;
        }
    }
    if (changed) {
        saveShortcuts(shortcuts);
    }
}

void removeMacroShortcut(std::string_view name)
{
    auto shortcuts = loadShortcuts();
    const auto end = std::remove_if(shortcuts.begin(), shortcuts.end(), [name](const Shortcut& shortcut) {
        return shortcut.kind == Shortcut::Kind::Macro && shortcut.name == name;
    });
    if (end != shortcuts.end()) {
        shortcuts.erase(end, shortcuts.end());
        saveShortcuts(shortcuts);
    }
}

}  // namespace launcher
