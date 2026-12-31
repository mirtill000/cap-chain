/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

// What the check of the clock uses of main/hal/hal.h, moved by the test.
enum class WifiState : std::uint8_t {
    Off,
    Failed,
};

struct DeviceSettings {
    bool autoTimeSync = true;
};

class Hal {
public:
    std::uint32_t now = 0;
    DeviceSettings settings;
    std::vector<std::string> networks = {"Home"};
    bool stationOn                    = false;
    // A network in reach.
    bool reachable = true;
    int starts     = 0;
    std::optional<std::uint32_t> syncedAt;

    std::uint32_t millis() const
    {
        return now;
    }
    const DeviceSettings& deviceSettings() const
    {
        return settings;
    }
    std::vector<std::string> savedWifiNames() const
    {
        return networks;
    }
    std::optional<std::uint32_t> timeSyncAge() const
    {
        return syncedAt ? std::optional<std::uint32_t>(now - *syncedAt) : std::nullopt;
    }
    bool startWifiStation()
    {
        ++starts;
        stationOn = true;
        return true;
    }
    bool stopWifiStation()
    {
        stationOn = false;
        return true;
    }
    bool isWifiConnected() const
    {
        return stationOn && reachable;
    }
    WifiState getWifiState() const
    {
        return WifiState::Off;
    }
};

Hal& GetHAL();
