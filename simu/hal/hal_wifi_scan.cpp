/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"

#include <cstdlib>
#include <random>
#include <string_view>

// Invented networks. CHAIN_CAPTAIN_SIMU_WIFI_SCAN=empty finds none, =failed cannot start.

namespace {

constexpr std::uint32_t SweepMs = 2100;

bool scanning             = false;
std::uint32_t next_result = 0;
unsigned sweep            = 0;

std::string_view scenario()
{
    const char* value = std::getenv("CHAIN_CAPTAIN_SIMU_WIFI_SCAN");
    return value == nullptr ? "" : value;
}

}  // namespace

bool Hal::startWifiScan()
{
    if (scenario() == "failed") {
        return false;
    }
    scanning    = true;
    sweep       = 0;
    next_result = millis() + SweepMs;
    return true;
}

void Hal::stopWifiScan()
{
    scanning = false;
}

bool Hal::takeWifiScan(std::vector<WifiNetwork>& networks)
{
    if (!scanning || static_cast<std::int32_t>(millis() - next_result) < 0) {
        return false;
    }
    next_result = millis() + SweepMs;
    networks.clear();
    if (scenario() == "empty") {
        return true;
    }
    static std::minstd_rand generator(7);
    const auto add = [&networks](const char* ssid, std::uint8_t id, int rssi, int channel, WifiSecurity security) {
        const int noise = static_cast<int>(generator() % 7U) - 3;
        networks.push_back({ssid, {0x02, 0x00, 0x00, 0x00, 0x00, id}, rssi + noise, channel, security});
    };
    add("Workshop", 1, -47, 6, WifiSecurity::Wpa2);
    add("Workshop", 2, -71, 11, WifiSecurity::Wpa2);
    add("Garden", 3, -58, 1, WifiSecurity::Wpa3);
    add("Library guests", 4, -66, 11, WifiSecurity::Open);
    add("", 5, -74, 6, WifiSecurity::Wpa2);
    add("A very long network name 2.4 GHz", 6, -80, 3, WifiSecurity::Wpa2);
    add("Office", 7, -84, 13, WifiSecurity::Enterprise);
    if (++sweep >= 3) {
        add("Caf\xC3\xA9", 8, -62, 9, WifiSecurity::Wep);
    }
    return true;
}

// Two saved networks. From the third sweep an unknown access point uses the name of the first one,
// unless CHAIN_CAPTAIN_SIMU_GUARD=quiet. CHAIN_CAPTAIN_SIMU_GUARD=flood also adds disconnections.
bool Hal::startWifiGuard()
{
    return startWifiScan();
}

bool Hal::takeWifiGuard(WifiGuardReport& report)
{
    if (!takeWifiScan(report.networks)) {
        return false;
    }
    const char* value               = std::getenv("CHAIN_CAPTAIN_SIMU_GUARD");
    const std::string_view scenario = value == nullptr ? "" : value;
    if (sweep >= 3 && scenario != "quiet") {
        report.networks.push_back({"Workshop", {0x02, 0x00, 0x00, 0x00, 0x00, 0x66}, -40, 3, WifiSecurity::Open});
    }
    report.disconnections = sweep >= 3 && scenario == "flood" ? 14 : 0;
    report.busiestChannel = 6;
    return true;
}

std::vector<std::string> Hal::savedWifiNames() const
{
    if (std::getenv("CHAIN_CAPTAIN_SIMU_NO_WIFI") != nullptr) {
        return {};
    }
    return {"Workshop", "Garden", "Cabin"};
}
