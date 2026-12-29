/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"

#include "../../main/hal/time_sync.h"

#include <cstdlib>
#include <mooncake_log.h>

namespace {

hal::TimeSync time_sync;
std::uint32_t asked_at = 0;
bool asked             = false;

}  // namespace

// CHAIN_CAPTAIN_SIMU_NTP is the time of the network, in seconds from 1970: it answers after a second of connection.
void Hal::updateTimeSync(std::uint32_t now)
{
    const char* answer = std::getenv("CHAIN_CAPTAIN_SIMU_NTP");
    const bool allowed = answer != nullptr && (_device_settings.autoTimeSync || time_sync.requested()) &&
                         hal::canSyncTime(_device_settings.timezone);
    const auto step = time_sync.update(now, allowed, isWifiConnected());
    if (step != hal::TimeSync::Step::None) {
        asked    = step == hal::TimeSync::Step::Start;
        asked_at = now;
    }
    if (asked && now - asked_at >= 1000) {
        asked = false;
        correctClock(static_cast<std::time_t>(std::atoll(answer)));
        time_sync.synced(now);
        mclog::tagInfo("HAL-TIME", "clock corrected");
    }
}

std::optional<std::uint32_t> Hal::timeSyncAge()
{
    return time_sync.age(millis());
}

void Hal::requestTimeSync(bool wanted)
{
    time_sync.request(wanted);
}

bool Hal::isTimeSyncRequested() const
{
    return time_sync.requested();
}

void Hal::noteOpenApp(const std::string&)
{
}

DeviceCheckup Hal::checkup()
{
    DeviceCheckup result;
    result.restart = "Turned on";
    // CHAIN_CAPTAIN_SIMU_CRASH is the text of the last crash.
    const char* crash    = std::getenv("CHAIN_CAPTAIN_SIMU_CRASH");
    result.lastCrash     = crash == nullptr ? "" : crash;
    result.memoryFree    = 86 * 1024;
    result.memoryLargest = 31 * 1024;
    result.memoryMinimum = 42 * 1024;
    result.externalFree  = 6 * 1024 * 1024;
    result.settingsUsed  = 48;
    return result;
}
