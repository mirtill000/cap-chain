/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <cstdint>

namespace screen_off {

enum class Level : std::uint8_t {
    Full,
    Dim,
    Off,
};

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

private:
    std::uint32_t _last_activity = 0;
};

}  // namespace screen_off
