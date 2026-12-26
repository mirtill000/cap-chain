/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <array>
#include <cstdint>
#include <deque>
#include <hal/hal.h>
#include <string>
#include <string_view>
#include <vector>

namespace wifi_guard {

using Bssid = std::array<std::uint8_t, 6>;

std::string bssidText(const Bssid& bssid);

// Access points approved by the user for each saved network.
class Trust {
public:
    // Damaged text gives an empty list.
    static Trust load(const std::string& text);
    std::string save() const;

    bool trusted(const std::string& ssid, const Bssid& bssid) const;
    // Whether some access point of the network was approved.
    bool learned(const std::string& ssid) const;
    // False when there is no room.
    bool set(const std::string& ssid, const Bssid& bssid, bool trusted);

private:
    struct Entry {
        std::string ssid;
        std::vector<Bssid> bssids;
    };

    std::vector<Entry> _entries;
};

struct AccessPoint {
    WifiNetwork network;
    bool trusted = false;
};

struct Watched {
    std::string ssid;
    bool learned = false;
    // In order of appearance, so that a new one never takes the place of the selected row.
    std::vector<AccessPoint> accessPoints;
    int unknown = 0;

    // An access point that was not there when the network was approved.
    bool alarm() const
    {
        return learned && unknown > 0;
    }
};

std::vector<Watched> compare(const std::vector<std::string>& saved, const std::vector<WifiNetwork>& networks,
                             const Trust& trust);

// Disconnection frames of the last minute. A few are normal when devices leave or roam.
class Disconnections {
public:
    void add(std::uint32_t now, int count);
    int lastMinute(std::uint32_t now);
    bool alarm(std::uint32_t now)
    {
        return lastMinute(now) >= AlarmCount;
    }

private:
    // An estimate: each channel is heard for a small part of the time.
    static constexpr int AlarmCount = 10;

    struct Entry {
        std::uint32_t at = 0;
        int count        = 0;
    };

    std::deque<Entry> _entries;
};

}  // namespace wifi_guard
