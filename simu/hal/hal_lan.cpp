/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"

#include <algorithm>
#include <cstdlib>

// Invented devices on a network reserved for documentation, found in six seconds.

namespace {

constexpr std::uint32_t DurationMs = 6000;

bool active              = false;
std::uint32_t started_at = 0;

}  // namespace

bool Hal::startLanScan()
{
    active     = true;
    started_at = millis();
    return true;
}

void Hal::stopLanScan()
{
    active = false;
}

int Hal::lanScanProgress() const
{
    return static_cast<int>(std::min(GetHAL().millis() - started_at, DurationMs) * 100 / DurationMs);
}

std::vector<LanDevice> Hal::lanDevices()
{
    std::vector<LanDevice> devices;
    if (!active) {
        return devices;
    }
    const int progress = lanScanProgress();
    const auto add     = [&devices, progress](int after, std::uint8_t host, const char* name, const char* kind) {
        if (progress >= after) {
            LanDevice device;
            device.address         = {192, 0, 2, host};
            device.hardwareAddress = {static_cast<std::uint8_t>(host == 23 ? 0x02 : 0x00), 0, 0x5E, 0, 0x53, host};
            device.router          = host == 1;
            device.self            = host == 10;
            if (progress >= 80) {
                device.name = name;
                device.kind = kind;
            }
            devices.push_back(device);
        }
    };
    add(0, 10, "", "");
    add(5, 1, "gateway", "");
    add(20, 23, "", "");
    add(35, 31, "Living Room", "Cast");
    add(50, 40, "Office Printer", "Printer");
    // One more, never seen before.
    if (std::getenv("CHAIN_CAPTAIN_SIMU_LAN_NEW") != nullptr) {
        add(60, 77, "Camera", "");
    }
    return devices;
}
