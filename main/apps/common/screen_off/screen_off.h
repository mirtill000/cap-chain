/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <cstdint>

// Dims and turns off the display. The first press only wakes it.
namespace screen_off {

// Call it at each frame that needs the display, such as those of a game. It also wakes the display.
void stayOn();
// The same, but on battery the light may go down to half when no button is pressed.
void stayReadable();
// Call it at each frame whose buttons work without looking: the press that wakes the display is used too.
void useWakingPress();
// The buttons look released until all of them are.
void waitForRelease();

bool isOff();
// Off, dim or under a screensaver: the next press only wakes it.
bool isAsleep();
// Unless the app also uses that press.
bool isWakingPressUsed();
// Call it at each frame of a screensaver: what wakes it is the same that wakes the dark display.
void underScreensaver();
// Two presses in a row wake the display, instead of one. Kept in the settings.
bool isPocketLocked();
bool setPocketLocked(bool locked);
// Lowers the light under a screensaver, as time goes from 0 to 1. The display can still dim more and turn off.
void fade(float time);
// The light without fading and dimming.
int usualLight();
// Gives back the usual light.
void endFade();

// Call it at each frame of an app that sets the light by itself: the night mode does not change it.
void keepLight();

// Called by the main loop after the app.
void update(std::uint32_t now);

}  // namespace screen_off
