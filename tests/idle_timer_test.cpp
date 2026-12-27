/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <apps/common/screen_off/idle_timer.h>

int main()
{
    using screen_off::IdleTimer;
    using screen_off::Level;

    IdleTimer timer;
    timer.active(1000);
    CHECK(timer.level(1000, 60000) == Level::Full);
    CHECK(timer.level(30999, 60000) == Level::Full);
    CHECK(timer.level(31000, 60000) == Level::Dim);
    CHECK(timer.level(60999, 60000) == Level::Dim);
    CHECK(timer.level(61000, 60000) == Level::Off);
    CHECK(timer.level(1000000000, 0) == Level::Full);
    timer.active(61000);
    CHECK(timer.level(61000, 60000) == Level::Full);

    // The clock goes back to zero after 49 days.
    timer.active(0xFFFFFF00U);
    CHECK(timer.level(0x00000100U, 60000) == Level::Full);
    CHECK(timer.level(60000, 60000) == Level::Off);
    // The softer light on battery.
    timer.active(1000);
    CHECK(timer.softness(1000) <= 0.0F && timer.softness(16000) <= 0.0F);
    CHECK(timer.softness(16500) > 0.4F && timer.softness(16500) < 0.6F);
    CHECK(timer.softness(17000) >= 1.0F && timer.softness(1000000) >= 1.0F);
    timer.active(20000);
    CHECK(timer.softness(20000) <= 0.0F);
    // The light of the screensaver.
    using screen_off::fadedBrightness;
    CHECK(fadedBrightness(80, 10, 0.0F) == 80 && fadedBrightness(80, 10, 1.0F) == 10 &&
          fadedBrightness(80, 10, 9.0F) == 10);
    CHECK(fadedBrightness(80, 10, 0.5F) == 28);
    // Never brighter than usual.
    CHECK(fadedBrightness(5, 10, 0.5F) == 5 && fadedBrightness(0, 10, 1.0F) == 0);
    for (int step = 0; step < 100; ++step) {
        const float time = static_cast<float>(step) / 100.0F;
        CHECK(fadedBrightness(100, 10, time) >= fadedBrightness(100, 10, time + 0.01F));
        CHECK(fadedBrightness(100, 10, time) - fadedBrightness(100, 10, time + 0.01F) <= 3);
    }
    return finish();
}
