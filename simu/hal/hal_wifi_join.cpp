/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"

#include <algorithm>
#include <cstdlib>
#include <string_view>

// Every password is right after two seconds. CHAIN_CAPTAIN_SIMU_JOIN=wrong, =missing or =failed. The list lasts until
// the simulator is closed, and starts empty with CHAIN_CAPTAIN_SIMU_NO_WIFI.

namespace {

constexpr std::uint32_t JoinMs = 2000;

WifiJoin state           = WifiJoin::Off;
std::uint32_t started_at = 0;
std::string join_name;

std::vector<std::string>& savedNames()
{
    static std::vector<std::string> names = std::getenv("CHAIN_CAPTAIN_SIMU_NO_WIFI") != nullptr
                                                ? std::vector<std::string>{}
                                                : std::vector<std::string>{"Workshop", "Garden", "Cabin"};
    return names;
}

}  // namespace

std::vector<std::string> Hal::savedWifiNames() const
{
    return savedNames();
}

bool Hal::removeSavedWifi(const std::string& name)
{
    auto& names     = savedNames();
    const auto item = std::find(names.begin(), names.end(), name);
    if (item == names.end()) {
        return false;
    }
    names.erase(item);
    return true;
}

bool Hal::startWifiJoin(const std::string& name, const std::string&)
{
    if (state == WifiJoin::Trying) {
        return false;
    }
    join_name  = name;
    started_at = millis();
    state      = WifiJoin::Trying;
    return true;
}

WifiJoin Hal::wifiJoin()
{
    if (state != WifiJoin::Trying || millis() - started_at < JoinMs) {
        return state;
    }
    const char* value               = std::getenv("CHAIN_CAPTAIN_SIMU_JOIN");
    const std::string_view scenario = value == nullptr ? "" : value;
    if (scenario == "wrong") {
        state = WifiJoin::WrongPassword;
    } else if (scenario == "missing") {
        state = WifiJoin::NotFound;
    } else if (scenario == "failed") {
        state = WifiJoin::Failed;
    } else {
        state       = WifiJoin::Saved;
        auto& names = savedNames();
        if (std::find(names.begin(), names.end(), join_name) == names.end()) {
            names.insert(names.begin(), join_name);
        }
    }
    return state;
}

void Hal::stopWifiJoin()
{
    state = WifiJoin::Off;
}
