/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <apps/common/night/night_rules.h>

using namespace night;

int main()
{
    CHECK(!isNight(Mode::Evening, 20));
    CHECK(isNight(Mode::Evening, 21));
    CHECK(isNight(Mode::Evening, 0));
    CHECK(isNight(Mode::Evening, 6));
    CHECK(!isNight(Mode::Evening, 7));
    // Without a clock it stays as it is by day.
    CHECK(!isNight(Mode::Evening, -1));
    CHECK(isNight(Mode::Always, -1));
    CHECK(!isNight(Mode::Off, 23));
    for (const auto mode : {Mode::Evening, Mode::Off, Mode::Always}) {
        CHECK(parseMode(serializeMode(mode)) == mode);
    }
    CHECK(parseMode("?") == Mode::Evening);
    for (int usual = 0; usual <= 100; ++usual) {
        CHECK(nightLight(usual) <= usual);
        CHECK(nightLight(usual) >= (usual < LowestLight ? usual : LowestLight));
    }
    CHECK(nightLight(60) == 24);
    return finish();
}
