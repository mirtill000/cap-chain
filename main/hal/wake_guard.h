/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <cstdint>

// With the display asleep the buttons do nothing until one of them is pressed twice in a row: a pocket presses them
// too. The second press goes on as any other one, so it can also be held. No dependency on the hardware.
class WakeGuard {
public:
    // Shorter gaps are contacts that bounce.
    static constexpr std::uint32_t BounceMs = 30;
    // The first press is short, and the second one comes soon.
    static constexpr std::uint32_t LongestPressMs = 500;
    static constexpr std::uint32_t LongestGapMs   = 600;
    static constexpr std::uint32_t NoticeMs       = 1500;

    void setGuarded(bool guarded)
    {
        if (guarded && !_guarded) {
            _pressed = 0;
            _first   = 0;
        }
        _guarded = guarded;
    }

    // Takes a bit for each button that is down, and gives those that count.
    std::uint8_t filter(std::uint8_t down, std::uint32_t now)
    {
        if (!_guarded) {
            // A press that goes on when the guard comes back still counts until its end.
            _passing = down != 0;
            return down;
        }
        if (_passing) {
            _passing = down != 0;
            return down;
        }
        if (down == _pressed) {
            return 0;
        }
        const std::uint8_t before = _pressed;
        _pressed                  = down;
        if (down == 0) {
            // It has ended, or it bounces.
            _released_at = now;
            _first       = now - _since <= LongestPressMs && single(before) ? before : 0;
            return 0;
        }
        notice(now);
        const std::uint32_t gap = now - _released_at;
        if (before == 0 && _first == down) {
            if (gap >= BounceMs && gap <= LongestGapMs) {
                _passing = true;
                _first   = 0;
                _ignored = false;
                return down;
            }
            if (gap < BounceMs) {
                // The same press as before.
                return 0;
            }
        }
        // Another button, more than one, or too late: it can be the first of two.
        _since = before == 0 ? now : now - LongestPressMs - 1;
        _first = 0;
        return 0;
    }

    void notice(std::uint32_t now)
    {
        _ignored    = true;
        _ignored_at = now;
    }
    // A press was ignored a moment ago: whoever draws can tell how to wake it.
    bool ignored(std::uint32_t now) const
    {
        return _guarded && _ignored && now - _ignored_at < NoticeMs;
    }
    bool guarding() const
    {
        return _guarded && !_passing;
    }

private:
    static bool single(std::uint8_t buttons)
    {
        return (buttons & (buttons - 1)) == 0;
    }

    bool _guarded              = false;
    bool _passing              = false;
    bool _ignored              = false;
    std::uint8_t _pressed      = 0;
    std::uint8_t _first        = 0;
    std::uint32_t _since       = 0;
    std::uint32_t _released_at = 0;
    std::uint32_t _ignored_at  = 0;
};
