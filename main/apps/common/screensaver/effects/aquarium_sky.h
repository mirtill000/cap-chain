/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

// The light of the aquarium during the day. No dependency on the display and on the clock.
namespace aquarium {

constexpr std::uint32_t NightTint = 0x23466B;

constexpr std::uint32_t mix(std::uint32_t from, std::uint32_t to, float part)
{
    std::uint32_t result = 0;
    for (const int shift : {16, 8, 0}) {
        const auto a = static_cast<float>((from >> shift) & 0xFFU);
        const auto b = static_cast<float>((to >> shift) & 0xFFU);
        result |= static_cast<std::uint32_t>(a + (b - a) * part + 0.5F) << shift;
    }
    return result;
}

struct Sky {
    std::uint32_t air   = 0xF1F7FA;
    std::uint32_t water = 0xA9DCEB;
    std::uint32_t deep  = 0x93CEE3;
    // How much of the night is on everything else, from 0.
    float shade = 0.0F;
    // From 0 to 1 while it is above the water, otherwise negative.
    float sun  = -1.0F;
    float moon = -1.0F;
    // From 0 to 1.
    float stars = 0.0F;
};

inline constexpr int DayMinutes = 24 * 60;

// The minute is negative without a clock: then it is day, as it has always been.
inline Sky skyAt(int minute)
{
    if (minute < 0) {
        return {};
    }
    struct Stop {
        int minute;
        std::uint32_t air;
        std::uint32_t water;
        std::uint32_t deep;
        float shade;
        float stars;
    };
    constexpr std::array<Stop, 9> Stops = {{
        {0, 0x26365A, 0x2F658A, 0x275777, 0.50F, 1.0F},
        {5 * 60, 0x26365A, 0x2F658A, 0x275777, 0.50F, 1.0F},
        {6 * 60 + 30, 0xFAD5C6, 0x9CCBDD, 0x84B8CF, 0.12F, 0.0F},
        {8 * 60, 0xF1F7FA, 0xA9DCEB, 0x93CEE3, 0.0F, 0.0F},
        {17 * 60, 0xF1F7FA, 0xA9DCEB, 0x93CEE3, 0.0F, 0.0F},
        {18 * 60 + 45, 0xFBC09A, 0x9FC6D2, 0x87B2C6, 0.10F, 0.0F},
        {19 * 60 + 45, 0xB99AC4, 0x6E9FBD, 0x5B8BAC, 0.28F, 0.2F},
        {21 * 60, 0x26365A, 0x2F658A, 0x275777, 0.50F, 1.0F},
        {DayMinutes, 0x26365A, 0x2F658A, 0x275777, 0.50F, 1.0F},
    }};
    minute %= DayMinutes;
    std::size_t next = 1;
    while (Stops[next].minute <= minute) {
        ++next;
    }
    const auto& from = Stops[next - 1];
    const auto& to   = Stops[next];
    const float part = static_cast<float>(minute - from.minute) / static_cast<float>(to.minute - from.minute);

    Sky sky;
    sky.air   = mix(from.air, to.air, part);
    sky.water = mix(from.water, to.water, part);
    sky.deep  = mix(from.deep, to.deep, part);
    sky.shade = from.shade + (to.shade - from.shade) * part;
    sky.stars = from.stars + (to.stars - from.stars) * part;

    const auto way = [minute](int rise, int hours) {
        const int since = (minute - rise + DayMinutes) % DayMinutes;
        return since <= hours * 60 ? static_cast<float>(since) / static_cast<float>(hours * 60) : -1.0F;
    };
    sky.sun  = way(6 * 60 + 15, 13);
    sky.moon = way(20 * 60, 10);
    return sky;
}

}  // namespace aquarium
