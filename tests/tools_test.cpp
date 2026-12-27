/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <apps/app_imu_bubble_level/view/angle.h>
#include <apps/app_light/sos.h>
#include <apps/app_stopwatch/stopwatch.h>
#include <apps/app_tiny_planet/planet_look.h>
#include <cmath>
#include <string>

namespace {

void checkStopwatch()
{
    stopwatch::Stopwatch watch;
    // Around the end of the counter of the device.
    const std::uint32_t start = UINT32_MAX - 500;
    CHECK(!watch.lap(start));
    watch.toggle(start);
    CHECK(watch.elapsed(start + 1000) == 1000);
    CHECK(!watch.reset());
    CHECK(watch.lap(start + 1000));
    CHECK(watch.lap(start + 1700));
    CHECK(watch.currentLap(start + 2000) == 300);
    watch.toggle(start + 2000);
    CHECK(watch.elapsed(start + 90000) == 2000);
    CHECK(!watch.lap(start + 90000));
    watch.toggle(start + 90000);
    CHECK(watch.elapsed(start + 90500) == 2500);
    CHECK(watch.lap(start + 90500));
    CHECK(watch.laps() == 3 && watch.lapTime(0) == 1000 && watch.lapTime(1) == 700 && watch.lapTime(2) == 800);
    CHECK(watch.shortest() == 1 && watch.longest() == 0);
    for (std::uint32_t lap = 0; lap < 100; ++lap) {
        watch.lap(start + 91000 + lap * 10);
    }
    CHECK(watch.laps() == stopwatch::Stopwatch::MaximumLaps);
    watch.toggle(start + 95000);
    CHECK(watch.reset() && watch.elapsed(0) == 0 && watch.laps() == 0);
}

void checkSos()
{
    std::string signal;
    for (std::uint32_t unit = 0; unit < light::SosUnits; ++unit) {
        signal += light::sosLit(unit * light::SosUnitMs) ? '#' : '.';
    }
    CHECK(signal == "#.#.#...###.###.###...#.#.#.......");
    CHECK(light::sosLit(light::SosUnits * light::SosUnitMs));
}

void checkAngle()
{
    using view::degreesBetween;
    CHECK(degreesBetween({0, 0, 1}, {0, 0, 1}) == 0.0F);
    CHECK(std::abs(degreesBetween({0, 0, 1}, {0, 2, 0}) - 90.0F) < 0.01F);
    CHECK(std::abs(degreesBetween({0, 0, 1}, {0, 0, -1}) - 180.0F) < 0.01F);
    for (float degrees = 0.1F; degrees < 180.0F; degrees += 0.7F) {
        const float radians = degrees / 57.29578F;
        CHECK(std::abs(degreesBetween({0, 1, 0}, {std::sin(radians), std::cos(radians), 0}) - degrees) < 0.02F);
    }
    view::AngleMeter meter;
    const auto hold = [&meter](const view::Direction& force) {
        for (int step = 0; step < 120; ++step) {
            meter.update(force);
        }
    };
    hold({0, 0, 1});
    CHECK(meter.degrees() < 0.01F);
    hold({0, 1, 0});
    CHECK(std::abs(meter.degrees() - 90.0F) < 0.05F);
    meter.setZero();
    CHECK(meter.degrees() < 0.05F);
    // Falling, there is nothing to measure.
    hold({0, 0, 0});
    CHECK(meter.degrees() < 0.05F);
}

void checkLooks()
{
    using namespace tiny_planet;
    CHECK(unlocked(0, 0) && !unlocked(1, 499) && unlocked(1, 500) && !unlocked(Looks.size(), 9999));
    for (std::size_t index = 1; index < Looks.size(); ++index) {
        CHECK(Looks[index].record > Looks[index - 1].record);
    }
}

}  // namespace

int main()
{
    checkStopwatch();
    checkSos();
    checkAngle();
    checkLooks();
    return finish();
}
