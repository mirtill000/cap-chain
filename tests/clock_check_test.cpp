/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <apps/app_launcher/clock_check.h>
#include <apps/app_settings/pages/checkup.h>
#include <apps/common/screen_off/screen_off.h>
#include <hal/hal.h>

// When the menu turns Wi-Fi on to ask for the time, and when it does not.
namespace {

constexpr std::uint32_t Step = 100;
constexpr std::uint32_t Hour = 60 * 60 * 1000;

Hal hal;
bool zone = true;
bool dark = false;

struct Menu {
    launcher::ClockCheck check;
    bool weather = false;
    // The network answers a second after the connection.
    bool answers               = true;
    std::uint32_t connected_ms = 0;

    Menu()
    {
        hal  = Hal{};
        zone = true;
        dark = false;
    }
    void run(std::uint32_t milliseconds, std::uint32_t step = Step)
    {
        for (std::uint32_t passed = 0; passed < milliseconds; passed += step) {
            hal.now += step;
            connected_ms = hal.isWifiConnected() ? connected_ms + step : 0;
            if (answers && connected_ms >= 1000) {
                hal.syncedAt = hal.now;
            }
            check.update(hal.now, weather);
        }
    }
};

void testStart()
{
    Menu menu;
    menu.run(3900);
    CHECK(hal.starts == 0);
    menu.run(400);
    CHECK(hal.starts == 1 && hal.stationOn);
    menu.run(2000);
    CHECK(hal.syncedAt && !hal.stationOn);
    // Once a day.
    menu.run(23 * Hour, 1000);
    CHECK(hal.starts == 1);
    menu.run(Hour + 10000, 1000);
    CHECK(hal.starts == 2 && !hal.stationOn);
}

void testFailures()
{
    {
        Menu menu;
        hal.reachable = false;
        menu.run(36000);
        CHECK(hal.starts == 1 && !hal.stationOn);
        menu.run(6 * Hour - 60000, 1000);
        CHECK(hal.starts == 1);
        menu.run(60000);
        CHECK(hal.starts == 2);
    }
    // Connected, but nobody tells the time: 45 seconds at most.
    Menu menu;
    menu.answers = false;
    menu.run(48000);
    CHECK(hal.stationOn);
    menu.run(2000);
    CHECK(hal.starts == 1 && !hal.stationOn);
}

void testNotWanted()
{
    for (int reason = 0; reason < 4; ++reason) {
        Menu menu;
        zone                      = reason != 0;
        hal.settings.autoTimeSync = reason != 1;
        dark                      = reason == 3;
        if (reason == 2) {
            hal.networks.clear();
        }
        menu.run(30 * Hour, 1000);
        CHECK(hal.starts == 0);
        // Soon after it can.
        zone                      = true;
        hal.settings.autoTimeSync = true;
        dark                      = false;
        hal.networks              = {"Home"};
        menu.run(4200);
        CHECK(hal.starts == 1);
    }
}

void testOthers()
{
    {
        // An app opens: Wi-Fi is off at once, and it is tried again in the menu.
        Menu menu;
        hal.reachable = false;
        menu.run(5000);
        CHECK(hal.stationOn);
        menu.check.stop();
        CHECK(!hal.stationOn);
        hal.reachable = true;
        menu.run(4200);
        CHECK(hal.starts == 2);
    }
    {
        // The weather has Wi-Fi already.
        Menu menu;
        menu.weather = true;
        menu.run(20000);
        CHECK(hal.starts == 0);
    }
    // It comes while the time is asked: its Wi-Fi stays on, also when an app opens later.
    Menu menu;
    menu.answers = false;
    menu.run(5000);
    CHECK(hal.stationOn);
    menu.weather = true;
    menu.run(20000);
    CHECK(hal.starts == 1 && hal.stationOn);
    menu.check.stop();
    CHECK(hal.stationOn);
}

}  // namespace

Hal& GetHAL()
{
    return hal;
}

namespace settings {

bool hasTimeZone()
{
    return zone;
}

}  // namespace settings

namespace screen_off {

bool isOff()
{
    return dark;
}

}  // namespace screen_off

int main()
{
    testStart();
    testFailures();
    testNotWanted();
    testOthers();
    return finish();
}
