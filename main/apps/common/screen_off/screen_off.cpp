/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "screen_off.h"

#include "idle_timer.h"

#include <algorithm>
#include <hal/hal.h>
#include <mooncake_log.h>
#include <utility>

namespace {

constexpr char Tag[]        = "Screen";
constexpr int DimBrightness = 10;

screen_off::IdleTimer timer;
screen_off::Level shown  = screen_off::Level::Full;
int full_brightness      = 0;
bool waiting_for_release = false;
bool uses_waking_press   = false;

void show(screen_off::Level level)
{
    using screen_off::Level;
    if (level == shown) {
        return;
    }
    auto& hal = GetHAL();
    if (shown == Level::Full) {
        full_brightness = hal.getBackLightBrightness();
    }
    shown = level;
    hal.setBackLightBrightness(level == Level::Full  ? full_brightness
                               : level == Level::Dim ? std::min(full_brightness, DimBrightness)
                                                     : 0);
    mclog::tagInfo(Tag, "{}", level == Level::Full ? "on" : (level == Level::Dim ? "dim" : "off"));
}

}  // namespace

namespace screen_off {

void stayOn()
{
    timer.active(GetHAL().millis());
    show(Level::Full);
}

bool isOff()
{
    return shown == Level::Off;
}

void useWakingPress()
{
    uses_waking_press = true;
}

void waitForRelease()
{
    waiting_for_release = true;
    GetHAL().holdBackButtons(true);
}

void update(std::uint32_t now)
{
    auto& hal        = GetHAL();
    const bool press = hal.anyButtonDown();
    const bool used  = std::exchange(uses_waking_press, false);
    if (press) {
        // A dim display can still be read, but its first press only lights it too.
        waiting_for_release = waiting_for_release || (shown != Level::Full && !used);
        timer.active(now);
    } else {
        waiting_for_release = false;
    }
    show(timer.level(now, static_cast<std::uint32_t>(hal.deviceSettings().screenOffSeconds) * 1000U));
    // Held back before the press, so that the app never sees it.
    hal.holdBackButtons(waiting_for_release || (shown != Level::Full && !used));
}

}  // namespace screen_off
