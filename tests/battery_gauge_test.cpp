/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <hal/battery_gauge.h>

using hal::BatteryGauge;
using hal::batteryPercent;

namespace {

void testCurve()
{
    CHECK_NEAR(batteryPercent(0), 0, 0);
    CHECK_NEAR(batteryPercent(3300), 0, 0);
    CHECK_NEAR(batteryPercent(3840), 50, 0.01);
    CHECK_NEAR(batteryPercent(4200), 100, 0);
    for (int millivolts = 3200; millivolts < 4300; ++millivolts) {
        CHECK(batteryPercent(static_cast<float>(millivolts + 1)) >= batteryPercent(static_cast<float>(millivolts)));
    }
}

void testGauge()
{
    BatteryGauge gauge;
    CHECK(gauge.update(0, 1000) == 0);
    CHECK(gauge.update(3840, 2000) == 50);
    // A reading that failed.
    CHECK(gauge.update(0, 3000) == 50);
    // Noise.
    for (std::uint32_t second = 4; second < 60; ++second) {
        CHECK(std::abs(gauge.update(second % 2 == 0 ? 3835 : 3845, second * 1000) - 50) <= 3);
    }
    // One low reading, while the speaker plays.
    CHECK(gauge.update(3740, 60000) >= 43);
    // The voltage really changes.
    int level = 0;
    for (std::uint32_t second = 61; second < 120; ++second) {
        level = gauge.update(3730, second * 1000);
    }
    CHECK(std::abs(level - 20) <= 1);
    // After a long time nothing is left of the old reading.
    CHECK(gauge.update(4200, 400000) == 100);
}

}  // namespace

int main()
{
    testCurve();
    testGauge();
    return finish();
}
