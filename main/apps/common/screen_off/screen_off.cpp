/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "screen_off.h"

#include "idle_timer.h"

#include <algorithm>
#include <apps/common/night/night.h>
#include <apps/common/power_save/power_save.h>
#include <hal/hal.h>
#include <mooncake_log.h>
#include <optional>
#include <utility>

namespace {

constexpr char Tag[]        = "Screen";
constexpr char PocketKey[]  = "pocket_lock";
constexpr int DimBrightness = 10;

screen_off::IdleTimer timer;
screen_off::IdleTimer soft_timer;
screen_off::Level shown = screen_off::Level::Full;
int full_brightness     = 0;
float fade_time         = 0.0F;
// On battery, without buttons, half of the light is enough. The next press gives it back and is used.
float softness           = 0.0F;
bool waiting_for_release = false;
bool uses_waking_press   = false;
bool used_waking_press   = false;
bool keeps_light         = false;
bool under_screensaver   = false;
std::optional<bool> pocket_lock;

// The light is the one that the apps and Settings chose.
bool isUsual()
{
    return shown == screen_off::Level::Full && fade_time <= 0.0F && softness <= 0.0F;
}

// The usual brightness is read when the light starts to change, because the apps and Settings choose it.
void apply(screen_off::Level level, float time, float soft)
{
    using screen_off::Level;
    if (level == shown && time == fade_time && soft == softness) {
        return;
    }
    auto& hal = GetHAL();
    if (isUsual()) {
        full_brightness = hal.getBackLightBrightness();
    }
    if (level != shown) {
        mclog::tagInfo(Tag, "{}", level == Level::Full ? "on" : (level == Level::Dim ? "dim" : "off"));
    }
    if ((level == Level::Off) != (shown == Level::Off)) {
        hal.setDisplayAsleep(level == Level::Off);
    }
    shown          = level;
    fade_time      = time;
    softness       = soft;
    const int half = std::max(full_brightness / 2, DimBrightness);
    int brightness = std::min(screen_off::fadedBrightness(full_brightness, DimBrightness, time),
                              screen_off::fadedBrightness(full_brightness, half, soft));
    if (level != Level::Full) {
        brightness = level == Level::Dim ? std::min(brightness, DimBrightness) : 0;
    }
    if (brightness != hal.getBackLightBrightness()) {
        hal.setBackLightBrightness(brightness);
    }
}

// Goes from the light of the day to the one of the night, and back.
void followNight()
{
    auto& hal          = GetHAL();
    const int usual    = hal.deviceSettings().backlightBrightness;
    const int wanted   = night::light(usual);
    const int previous = wanted == usual ? night::nightLight(usual) : usual;
    if (isUsual() && wanted != previous && hal.getBackLightBrightness() == previous) {
        hal.setBackLightBrightness(wanted);
    }
}

}  // namespace

namespace screen_off {

void stayOn()
{
    timer.active(GetHAL().millis());
    soft_timer.active(GetHAL().millis());
    apply(Level::Full, fade_time, 0.0F);
}

void stayReadable()
{
    timer.active(GetHAL().millis());
    apply(Level::Full, fade_time, softness);
}

bool isOff()
{
    return shown == Level::Off;
}

bool isAsleep()
{
    return shown != Level::Full || fade_time > 0.0F;
}

bool isWakingPressUsed()
{
    return used_waking_press;
}

int usualLight()
{
    return isUsual() ? GetHAL().getBackLightBrightness() : full_brightness;
}

void fade(float time)
{
    apply(shown, std::clamp(time, 0.0F, 1.0F), softness);
}

void endFade()
{
    apply(shown, 0.0F, softness);
}

void underScreensaver()
{
    under_screensaver = true;
}

bool isPocketLocked()
{
    if (!pocket_lock) {
        pocket_lock = GetHAL().loadAppText(PocketKey) != "off";
    }
    return *pocket_lock;
}

bool setPocketLocked(bool locked)
{
    if (!GetHAL().saveAppText(PocketKey, locked ? "" : "off")) {
        return false;
    }
    pocket_lock = locked;
    return true;
}

void useWakingPress()
{
    uses_waking_press = true;
}

void keepLight()
{
    keeps_light = true;
}

void waitForRelease()
{
    waiting_for_release = true;
    GetHAL().holdBackButtons(true);
}

void update(std::uint32_t now)
{
    auto& hal         = GetHAL();
    const bool press  = hal.anyButtonDown();
    const bool used   = std::exchange(uses_waking_press, false);
    used_waking_press = used;
    if (press) {
        // A dim display can still be read, but its first press only lights it too.
        waiting_for_release = waiting_for_release || (shown != Level::Full && !used);
        timer.active(now);
        soft_timer.active(now);
    } else {
        waiting_for_release = false;
    }
    apply(timer.level(now, static_cast<std::uint32_t>(hal.deviceSettings().screenOffSeconds) * 1000U), fade_time,
          power_save::active() ? soft_timer.softness(now) : 0.0F);
    // Held back before the press, so that the app never sees it.
    hal.holdBackButtons(waiting_for_release || (shown != Level::Full && !used));
    // Not for the apps that are used without looking.
    const bool asleep = std::exchange(under_screensaver, false) || shown == Level::Off;
    hal.guardButtons(asleep && !press && !used && isPocketLocked());
    night::update(now);
    if (!std::exchange(keeps_light, false)) {
        followNight();
    }
}

}  // namespace screen_off
