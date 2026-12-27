/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <algorithm>
#include <cstdint>
#include <string_view>

// When the night begins and what it does to the light. No dependency on the hardware.
namespace night {

enum class Mode : std::uint8_t {
    // From nine in the evening to seven in the morning.
    Evening,
    Off,
    Always,
    Count,
};

inline constexpr int FirstHour       = 21;
inline constexpr int LastHour        = 7;
inline constexpr int LowestLight     = 10;
inline constexpr const char* Names[] = {"Evening", "Off", "Always"};

// Evening for an empty or damaged text.
inline Mode parseMode(std::string_view text)
{
    return text == "off" ? Mode::Off : (text == "always" ? Mode::Always : Mode::Evening);
}

inline const char* serializeMode(Mode mode)
{
    return mode == Mode::Off ? "off" : (mode == Mode::Always ? "always" : "");
}

// The hour is negative without a clock.
inline bool isNight(Mode mode, int hour)
{
    return mode == Mode::Always || (mode == Mode::Evening && hour >= 0 && (hour >= FirstHour || hour < LastHour));
}

inline int nightLight(int usual)
{
    return std::min(usual, std::max(LowestLight, usual * 2 / 5));
}

}  // namespace night
