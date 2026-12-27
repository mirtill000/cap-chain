/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"

#include <apps/common/audio/audio.h>
#include <cstdlib>
#include <mooncake_log.h>

int Hal::getBatteryLevel()
{
    return _battery_level;
}

std::uint16_t Hal::getBatteryVoltage()
{
    return _battery_voltage;
}

std::uint16_t Hal::getInputVoltage()
{
    return _input_voltage;
}

PowerSource Hal::getPowerSource()
{
    static const bool battery = std::getenv("CHAIN_CAPTAIN_SIMU_REST") != nullptr;
    return battery ? PowerSource::Battery : _power_source;
}

bool Hal::isBatteryCharging()
{
    return _battery_charging;
}

bool Hal::setBatteryChargingEnabled(bool enabled)
{
    _battery_charging_enabled = enabled;
    if (!enabled) {
        _battery_charging = false;
    }
    return true;
}

bool Hal::isBatteryChargingEnabled()
{
    return _battery_charging_enabled;
}

bool Hal::setPortPowerEnabled(bool enabled)
{
    _port_power_enabled = enabled;
    return true;
}

// There is nothing to turn on: the log tells what the power chip would do.
bool Hal::setWakeTimer(std::uint32_t seconds)
{
    if (std::getenv("CHAIN_CAPTAIN_SIMU_WAKE_LOG") != nullptr) {
        mclog::tagInfo("HAL", "wake timer: {} s", seconds);
    }
    return true;
}

void Hal::releaseWifi()
{
}

bool Hal::powerOff()
{
    mclog::tagInfo("HAL", "power off");
    return false;
}

// CHAIN_CAPTAIN_SIMU_REST=1 is a battery: the log tells when the processor would begin and stop to rest.
void Hal::rest(bool allowed)
{
    static bool resting = false;
    allowed             = allowed && getPowerSource() == PowerSource::Battery && !_any_button_down && audio::quiet() &&
              !_ir_power_enabled;
    if (allowed != resting) {
        resting = allowed;
        mclog::tagInfo("HAL", "{}", resting ? "resting" : "awake");
    }
    if (resting) {
        delay(250);
    }
}

bool Hal::setPowerButtonDoubleClickEnabled(bool enabled)
{
    if (_power_button_double_click_enabled == enabled) {
        return true;
    }

    _power_button_double_click_enabled = enabled;
    return true;
}

bool Hal::setIrPowerEnabled(bool enabled)
{
    if (!enabled) {
        endIrRaw();
    }
    _ir_power_enabled = enabled;
    return true;
}
