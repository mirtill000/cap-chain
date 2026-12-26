/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"

#include <cstdlib>
#include <mooncake_log.h>
#include <string_view>

// A phone connects two seconds after the start. CHAIN_CAPTAIN_SIMU_BLE_REMOTE=waiting never connects,
// =memory cannot start.

namespace {

bool active              = false;
bool pairing             = false;
std::uint32_t started_at = 0;

std::string_view scenario()
{
    const char* value = std::getenv("CHAIN_CAPTAIN_SIMU_BLE_REMOTE");
    return value == nullptr ? "" : value;
}

}  // namespace

BleStart Hal::startBleRemote()
{
    if (scenario() == "memory") {
        return BleStart::NoMemory;
    }
    active     = true;
    pairing    = true;
    started_at = millis();
    return BleStart::Started;
}

void Hal::stopBleRemote()
{
    active = false;
}

bool Hal::isBleRemoteConnected() const
{
    return active && scenario() != "waiting" && GetHAL().millis() - started_at >= 2000;
}

void Hal::setBleRemotePairing(bool allowed)
{
    pairing    = allowed;
    started_at = millis();
}

bool Hal::isBleRemotePairing() const
{
    return pairing && !isBleRemoteConnected();
}

bool Hal::sendBleKey(BleKey key)
{
    if (!isBleRemoteConnected()) {
        return false;
    }
    mclog::tagInfo("HAL-BLE-REMOTE", "key {}", static_cast<int>(key));
    return true;
}

bool Hal::forgetBleRemotes()
{
    setBleRemotePairing(true);
    return active;
}
