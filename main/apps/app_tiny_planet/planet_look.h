/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

// How the planet looks. A record gives new ones, and the game stays the same.
namespace tiny_planet {

struct Look {
    const char* name;
    // Record that gives it, in kilometers.
    int record;
    std::uint32_t sea;
    std::uint32_t land;
    int moons;
    // Black without a ring.
    std::uint32_t ring;
};

inline constexpr std::array<Look, 6> Looks = {{
    {"Home", 0, 0x8FC7EA, 0x9BD39A, 0, 0},
    {"Moonlight", 500, 0x8FC7EA, 0x9BD39A, 1, 0},
    {"Ringed", 1000, 0x8ED6CF, 0xF3D79A, 0, 0xF2B77E},
    {"Rusty", 1500, 0xEFA07E, 0xD9795A, 2, 0},
    {"Frozen", 2200, 0xE3F3FB, 0xA9D3EE, 1, 0xBFD9F5},
    {"Golden", 3000, 0xF9D86E, 0xF2B447, 2, 0xFBEBB0},
}};

constexpr bool unlocked(std::size_t look, int record)
{
    return look < Looks.size() && record >= Looks[look].record;
}

}  // namespace tiny_planet
