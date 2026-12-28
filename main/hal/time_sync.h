/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <cstdint>
#include <ctime>
#include <optional>
#include <string_view>

namespace hal {

// The clock keeps UTC. Until a zone is chosen it may hold local time, set by hand: the network would move it by hours.
inline bool canSyncTime(std::string_view timezone)
{
    return !timezone.empty() && timezone != "UTC0";
}

// From 2026, as far as the clock can count.
inline bool isPlausibleTime(std::time_t time)
{
    return time >= 1767225600 && time < 4102444800;
}

// Asks for the time when Wi-Fi is on for something else: it never turns it on.
class TimeSync {
public:
    enum class Step : std::uint8_t {
        None,
        Start,
        Stop,
    };

    Step update(std::uint32_t now, bool allowed, bool connected)
    {
        const bool wanted = allowed && connected && (!_synced_at || now - *_synced_at >= IntervalMs);
        if (wanted == _asking) {
            return Step::None;
        }
        _asking = wanted;
        return wanted ? Step::Start : Step::Stop;
    }
    void synced(std::uint32_t now)
    {
        _synced_at = now;
    }
    // Milliseconds. Nothing since the start.
    std::optional<std::uint32_t> age(std::uint32_t now) const
    {
        return _synced_at ? std::optional<std::uint32_t>(now - *_synced_at) : std::nullopt;
    }

private:
    static constexpr std::uint32_t IntervalMs = 6 * 60 * 60 * 1000;

    bool _asking = false;
    std::optional<std::uint32_t> _synced_at;
};

}  // namespace hal
