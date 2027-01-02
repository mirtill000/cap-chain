/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "power_save.h"

#include "standby.h"

#include <algorithm>
#include <apps/app_alarms/alarm_service.h>
#include <apps/app_pet/pet_steps.h>
#include <apps/app_launcher/next_app.h>
#include <apps/common/screen_off/screen_off.h>
#include <hal/hal.h>
#include <mooncake_log.h>
#include <optional>
#include <utility>

namespace {

constexpr char Tag[]                    = "Power";
constexpr char SavedKey[]               = "power_save";
constexpr char PowerOffKey[]            = "power_off";
constexpr char StandbyKey[]             = "standby";
constexpr int DefaultPowerOff           = 3;
constexpr std::uint32_t CheckMs         = 3000;
constexpr std::uint32_t HourMs          = 60 * 60 * 1000;
constexpr std::uint32_t MinuteMs        = 60 * 1000;
constexpr std::uint32_t ShortestStandby = 30 * MinuteMs;

std::optional<bool> current;
std::optional<int> power_off;
power_save::Standby standby;
bool on_battery          = false;
bool checked             = false;
std::uint32_t checked_at = 0;
bool kept                = false;
// Of the standby that is going on.
bool dark                = false;
bool measured            = false;
std::uint32_t dark_since = 0;
int level_before         = 0;

void check(std::uint32_t now)
{
    if (checked && now - checked_at < CheckMs) {
        return;
    }
    checked    = true;
    checked_at = now;
    on_battery = GetHAL().getPowerSource() == PowerSource::Battery;
    if (dark && !on_battery) {
        // It was charging: the level tells nothing.
        measured = false;
    }
    if (dark && power_save::enabled()) {
        GetHAL().releaseWifi();
    }
}

void measure(std::uint32_t now, bool off)
{
    if (off == dark) {
        return;
    }
    dark = off;
    if (off) {
        dark_since   = now;
        level_before = GetHAL().getBatteryLevel();
        measured     = on_battery;
        return;
    }
    const std::uint32_t elapsed = now - dark_since;
    if (!measured || elapsed < ShortestStandby || GetHAL().getPowerSource() != PowerSource::Battery) {
        return;
    }
    const std::uint32_t minutes = elapsed / MinuteMs;
    const int used              = std::max(0, level_before - GetHAL().getBatteryLevel());
    const std::string text =
        std::to_string(minutes / 60) + "h " + std::to_string(minutes % 60) + "m, " + std::to_string(used) + "% used";
    mclog::tagInfo(Tag, "standby: {}", text);
    GetHAL().saveAppText(StandbyKey, text);
}

}  // namespace

namespace power_save {

bool enabled()
{
    if (!current) {
        current = GetHAL().loadAppText(SavedKey) != "off";
    }
    return *current;
}

bool setEnabled(bool enabled)
{
    if (!GetHAL().saveAppText(SavedKey, enabled ? "" : "off")) {
        return false;
    }
    current = enabled;
    return true;
}

int powerOffTime()
{
    if (!power_off) {
        const std::string saved = GetHAL().loadAppText(PowerOffKey);
        power_off               = DefaultPowerOff;
        for (std::size_t index = 0; index < PowerOffTimes.size(); ++index) {
            if (saved == std::to_string(PowerOffTimes[index].hours)) {
                power_off = static_cast<int>(index);
            }
        }
    }
    return *power_off;
}

bool setPowerOffTime(int index)
{
    if (!GetHAL().saveAppText(PowerOffKey, std::to_string(PowerOffTimes[static_cast<std::size_t>(index)].hours))) {
        return false;
    }
    power_off = index;
    return true;
}

bool active()
{
    check(GetHAL().millis());
    return on_battery && enabled();
}

void keepRunning()
{
    kept = true;
}

std::string lastStandby()
{
    return GetHAL().loadAppText(StandbyKey);
}

void update(std::uint32_t now)
{
    const bool off = screen_off::isOff();
    check(now);
    measure(now, off);
    Standby::State state;
    state.dark       = off;
    state.onBattery  = on_battery;
    state.kept       = std::exchange(kept, false);
    state.appOpen    = launcher::isAppOpen();
    state.radioOn    = off && state.appOpen && enabled() && GetHAL().radioIsOn();
    state.awaited    = alarms::service().awaited();
    state.powerOffMs = PowerOffTimes[static_cast<std::size_t>(powerOffTime())].hours * HourMs;
    switch (standby.update(now, state)) {
        case Step::LeaveApp:
            launcher::leaveInTheDark();
            break;
        case Step::PowerOff:
            mclog::tagInfo(Tag, "turning off");
            pet::countSteps();
            if (!GetHAL().powerOff()) {
                mclog::tagWarn(Tag, "the device stays on");
            }
            // Again later, if it is still on.
            standby.restart(now);
            break;
        case Step::None:
            break;
    }
    GetHAL().rest(off && enabled());
}

}  // namespace power_save
