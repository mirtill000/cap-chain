/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"

#include <cstdlib>
#include <string_view>

// Invented devices. CHAIN_CAPTAIN_SIMU_BLE_SCAN=empty finds none, =memory and =failed cannot start.

namespace {

bool scanning            = false;
std::uint32_t started_at = 0;

std::string_view scenario()
{
    const char* value = std::getenv("CHAIN_CAPTAIN_SIMU_BLE_SCAN");
    return value == nullptr ? "" : value;
}

}  // namespace

BleScanStart Hal::startBleScan()
{
    if (scenario() == "memory") {
        return BleScanStart::NoMemory;
    }
    if (scenario() == "failed") {
        return BleScanStart::Failed;
    }
    scanning   = true;
    started_at = millis();
    return BleScanStart::Started;
}

void Hal::stopBleScan()
{
    scanning = false;
}

std::vector<BleDevice> Hal::bleDevices()
{
    std::vector<BleDevice> devices;
    const std::uint32_t elapsed = millis() - started_at;
    if (!scanning || scenario() == "empty") {
        return devices;
    }
    const auto add = [&devices, elapsed](std::uint32_t after, const char* name, std::uint8_t id, bool is_private,
                                         bool connectable, int rssi, int company) {
        if (elapsed >= after) {
            const int noise = static_cast<int>((elapsed / 500U + id) % 5U) - 2;
            devices.push_back({name,
                               {static_cast<std::uint8_t>(is_private ? 0x42 : 0xC2), 0, 0, 0, 0, id},
                               is_private,
                               connectable,
                               rssi + noise,
                               company,
                               elapsed % 400U});
        }
    };
    add(600, "Desk lamp", 1, false, true, -52, -1);
    add(900, "", 2, true, true, -61, 0x004C);
    add(1200, "Heart rate", 3, false, true, -70, -1);
    add(1500, "", 4, true, false, -77, 0x0006);
    add(2500, "", 5, false, false, -85, 0x1234);
    return devices;
}
