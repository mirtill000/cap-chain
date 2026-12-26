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
    return finish();
}
