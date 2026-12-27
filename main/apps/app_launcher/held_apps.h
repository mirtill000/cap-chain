/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "held_key.h"

#include <array>
#include <cstddef>
#include <string>

// The apps that open when a button stays down, on the dashboard or with the display asleep.
namespace launcher {

inline constexpr std::size_t HeldKeyCount = 3;

struct HeldApps {
    // For PREV, OK and NEXT, in this order. Empty for none.
    std::array<std::string, HeldKeyCount> names = {"Voice Memos", "Assistant", "Light"};
    // Also with the display off, dim or under a screensaver.
    bool asleep = true;
};

HeldApps loadHeldApps();
bool saveHeldApps(const HeldApps& apps);

const std::string& heldApp(const HeldApps& apps, Key key);

}  // namespace launcher
