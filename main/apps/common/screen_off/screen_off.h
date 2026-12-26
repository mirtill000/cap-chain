/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <cstdint>

// Dims and turns off the display inside the apps. The first press only wakes it.
namespace screen_off {

// Call it at each frame that needs the display, such as those of a game. It also wakes the display.
void stayOn();
// Call it at each frame whose buttons work without looking: the press that wakes the display is used too.
void useWakingPress();
// The buttons look released until all of them are.
void waitForRelease();

// Called by the main loop after the app.
void update(std::uint32_t now);

}  // namespace screen_off
