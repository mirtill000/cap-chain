/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <cstdint>

namespace light {

inline constexpr std::uint32_t SosUnitMs = 200;
// Three dots, three dashes, three dots and the pause between words: 27 units of light and gaps, then 7.
inline constexpr std::uint32_t SosUnits = 34;

// Whether the light is on, some time after the start of the signal.
constexpr bool sosLit(std::uint32_t milliseconds)
{
    const std::uint32_t unit = milliseconds / SosUnitMs % SosUnits;
    if (unit < 6) {
        return unit % 2 == 0;
    }
    // One more dark unit between letters: a gap takes three.
    if (unit < 8) {
        return false;
    }
    if (unit < 20) {
        return (unit - 8) % 4 < 3;
    }
    if (unit < 22) {
        return false;
    }
    return unit < 27 && (unit - 22) % 2 == 0;
}

}  // namespace light
