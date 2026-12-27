/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <algorithm>
#include <cstdint>

namespace launcher {

enum class Key : std::uint8_t {
    None,
    Previous,
    Ok,
    Next,
};

// Tells a button that stays down from a short press. No dependency on the hardware.
class HeldKey {
public:
    // A short press ends before the first one.
    static constexpr std::uint32_t ShowMs = 250;
    static constexpr std::uint32_t FireMs = 750;

    // A button that is already down does not count until it is released.
    void reset()
    {
        *this = {};
    }

    // Returns true once, when the button was down for long enough. None is also for more buttons together.
    bool update(Key down, bool any, std::uint32_t now)
    {
        // Something else had the screen meanwhile, such as an alarm.
        const bool lost = now - _updated_at > LongestGapMs;
        _updated_at     = now;
        if (!any) {
            _key  = Key::None;
            _free = true;
            return false;
        }
        if (!_free || down == Key::None || (_key != Key::None && (lost || down != _key))) {
            _key  = Key::None;
            _free = false;
            return false;
        }
        if (_key == Key::None) {
            _key   = down;
            _since = now;
        }
        _held = now - _since;
        if (_held < FireMs) {
            return false;
        }
        _free = false;
        return true;
    }

    // The button of the last update that is on its way, or has just arrived.
    Key key() const
    {
        return _key;
    }
    // From 0 to 1, after the time of a short press.
    float progress() const
    {
        if (_key == Key::None || _held < ShowMs) {
            return 0.0F;
        }
        return std::min(1.0F, static_cast<float>(_held - ShowMs) / static_cast<float>(FireMs - ShowMs));
    }

private:
    static constexpr std::uint32_t LongestGapMs = 400;

    Key _key                  = Key::None;
    bool _free                = false;
    std::uint32_t _since      = 0;
    std::uint32_t _held       = 0;
    std::uint32_t _updated_at = 0;
};

}  // namespace launcher
