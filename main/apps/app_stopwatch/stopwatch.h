/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

// Counts with the milliseconds of the device, also while its app is closed.
namespace stopwatch {

class Stopwatch {
public:
    static constexpr std::size_t MaximumLaps = 50;

    bool running() const
    {
        return _running;
    }
    std::uint32_t elapsed(std::uint32_t now) const
    {
        return _before + (_running ? now - _since : 0U);
    }
    void toggle(std::uint32_t now)
    {
        _before  = elapsed(now);
        _since   = now;
        _running = !_running;
    }
    // False when it is stopped or full.
    bool lap(std::uint32_t now)
    {
        if (!_running || _count == MaximumLaps) {
            return false;
        }
        const std::uint32_t total = elapsed(now);
        _laps[_count++]           = total - _lap_start;
        _lap_start                = total;
        return true;
    }
    // False while it runs.
    bool reset()
    {
        if (_running) {
            return false;
        }
        *this = {};
        return true;
    }
    std::uint32_t currentLap(std::uint32_t now) const
    {
        return elapsed(now) - _lap_start;
    }
    std::size_t laps() const
    {
        return _count;
    }
    std::uint32_t lapTime(std::size_t index) const
    {
        return _laps[index];
    }
    // Index of the shortest or of the longest lap. The first one when they are equal.
    std::size_t shortest() const
    {
        return find([](std::uint32_t a, std::uint32_t b) { return a < b; });
    }
    std::size_t longest() const
    {
        return find([](std::uint32_t a, std::uint32_t b) { return a > b; });
    }

private:
    template <typename Better>
    std::size_t find(Better better) const
    {
        std::size_t best = 0;
        for (std::size_t index = 1; index < _count; ++index) {
            if (better(_laps[index], _laps[best])) {
                best = index;
            }
        }
        return best;
    }

    bool _running            = false;
    std::uint32_t _before    = 0;
    std::uint32_t _since     = 0;
    std::uint32_t _lap_start = 0;
    std::size_t _count       = 0;
    std::array<std::uint32_t, MaximumLaps> _laps{};
};

}  // namespace stopwatch
