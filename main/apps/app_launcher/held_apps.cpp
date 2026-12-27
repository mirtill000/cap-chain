/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "held_apps.h"

#include "shortcut.h"

#include <algorithm>
#include <hal/hal.h>

namespace {

constexpr char SavedKey[]           = "hold_apps";
constexpr std::string_view NoneText = "none";
// Only with the display on.
constexpr std::string_view AwakeText = "awake";

}  // namespace

namespace launcher {

HeldApps loadHeldApps()
{
    HeldApps apps;
    const std::string text = GetHAL().loadAppText(SavedKey);
    const auto lines       = textLines(text);
    for (std::size_t index = 0; index < std::min(lines.size(), apps.names.size()); ++index) {
        apps.names[index] = lines[index] == NoneText ? std::string_view{} : currentAppName(lines[index]);
    }
    apps.asleep = lines.size() <= HeldKeyCount || lines[HeldKeyCount] != AwakeText;
    return apps;
}

bool saveHeldApps(const HeldApps& apps)
{
    std::string text;
    for (const auto& name : apps.names) {
        text += (name.empty() ? std::string(NoneText) : name) + "\n";
    }
    if (!apps.asleep) {
        text += std::string(AwakeText) + "\n";
    }
    return GetHAL().saveAppText(SavedKey, text);
}

const std::string& heldApp(const HeldApps& apps, Key key)
{
    static const std::string none;
    return key == Key::None ? none : apps.names[static_cast<std::size_t>(key) - 1];
}

}  // namespace launcher
