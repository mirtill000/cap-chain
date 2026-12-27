/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

// The processor rests while the display is off, so that the battery lasts longer.
namespace power_save {

bool enabled();
// False when it was not saved.
bool setEnabled(bool enabled);

struct PowerOffTime {
    std::string_view label;
    std::uint32_t hours;
};
// How long the display stays off before the device turns off too.
inline constexpr std::array<PowerOffTime, 4> PowerOffTimes = {{
    {"Never", 0},
    {"1 hour", 1},
    {"8 hours", 8},
    {"1 day", 24},
}};
// Index in the list above.
int powerOffTime();
bool setPowerOffTime(int index);

// On battery with Power Save on. It is read every few seconds.
bool active();

// Call it at each frame of an app that must go on in the dark, such as a guard.
void keepRunning();

// How long the last standby on battery lasted, and what it took. Empty when there was none.
std::string lastStandby();

// Called by the main loop after the display.
void update(std::uint32_t now);

}  // namespace power_save
