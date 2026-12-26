/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <cstdint>

namespace motion_game {

// Repeatable numbers for the rules of the games.
class Random {
public:
    explicit Random(std::uint32_t seed = 1) : _state(seed != 0 ? seed : 1)
    {
    }

    // From 0 to 1.
    float part()
    {
        _state ^= _state << 13U;
        _state ^= _state >> 17U;
        _state ^= _state << 5U;
        return static_cast<float>(_state >> 8U) / 16777215.0F;
    }
    float between(float from, float to)
    {
        return from + (to - from) * part();
    }

private:
    std::uint32_t _state;
};

}  // namespace motion_game
