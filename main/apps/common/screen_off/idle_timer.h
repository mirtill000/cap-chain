/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <cmath>
#include <cstdint>

namespace screen_off {

enum class Level : std::uint8_t {
    Full,
    Dim,
    Off,
};

// From the usual brightness to a low one, as time goes from 0 to 1. The eye sees equal steps in equal times.
inline int fadedBrightness(int usual, int lowest, float time)
{
    if (usual <= lowest || lowest <= 0 || time <= 0.0F) {
        return usual;
    }
    const float ratio = static_cast<float>(lowest) / static_cast<float>(usual);
    return time >= 1.0F ? lowest : static_cast<int>(std::lround(static_cast<float>(usual) * std::pow(ratio, time)));
}

// Dims after half of the chosen time and turns off at the end.
class IdleTimer {
public:
    void active(std::uint32_t now)
    {
        _last_activity = now;
    }

    // Zero never turns off.
    Level level(std::uint32_t now, std::uint32_t offAfterMs) const
    {
        const std::uint32_t idle = now - _last_activity;
        if (offAfterMs == 0 || idle < offAfterMs / 2) {
            return Level::Full;
        }
        return idle < offAfterMs ? Level::Dim : Level::Off;
    }

    // How much of the way to the softer light has been done: from 0 to 1, in one second.
    float softness(std::uint32_t now) const
    {
        const std::uint32_t idle = now - _last_activity;
        if (idle <= SoftAfterMs) {
            return 0.0F;
        }
        return idle >= SoftAfterMs + SoftenMs ? 1.0F : static_cast<float>(idle - SoftAfterMs) / SoftenMs;
    }

private:
    static constexpr std::uint32_t SoftAfterMs = 15000;
    static constexpr std::uint32_t SoftenMs    = 1000;
    std::uint32_t _last_activity               = 0;
};

}  // namespace screen_off
