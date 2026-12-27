/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <apps/common/screensaver/effects/aquarium_sky.h>
#include <apps/common/screensaver/effects/snow_globe.h>
#include <cmath>

using namespace snow_globe;

namespace {

constexpr float Step = 0.033F;

int resting(const SnowGlobe& globe)
{
    int count = 0;
    for (const auto& flake : globe.flakes()) {
        count += flake.resting ? 1 : 0;
        CHECK(std::hypot(flake.place.x, flake.place.y) <= Radius + 1.0F);
    }
    return count;
}

float meanX(const SnowGlobe& globe)
{
    float sum = 0.0F;
    for (const auto& flake : globe.flakes()) {
        sum += flake.place.x;
    }
    return sum / static_cast<float>(globe.flakes().size());
}

void run(SnowGlobe& globe, float seconds, const Motion& motion)
{
    for (float time = 0.0F; time < seconds; time += Step) {
        globe.step(Step, motion);
        resting(globe);
    }
}

void testSnow()
{
    SnowGlobe globe(5);
    run(globe, 20.0F, {});
    const int calm = resting(globe);
    // The others are in the air, as it always snows a little.
    CHECK(calm > 40);
    const float high = globe.ground(0.0F);
    // It never stops completely.
    int least = calm;
    for (int second = 0; second < 90; ++second) {
        run(globe, 1.0F, {});
        least = std::min(least, resting(globe));
    }
    CHECK(least < static_cast<int>(globe.flakes().size()));

    Motion shake;
    shake.force = 2.2F;
    run(globe, 1.0F, shake);
    CHECK(globe.whirl() > 0.8F);
    run(globe, 0.5F, {});
    CHECK(resting(globe) == 0);
    CHECK(globe.ground(0.0F) > high);
    // Carried around, it does not whirl.
    run(globe, 30.0F, {});
    Motion walk;
    walk.force = 1.15F;
    walk.turn  = 40.0F;
    run(globe, 5.0F, walk);
    CHECK(globe.whirl() < 0.05F);

    // On its side, the snow goes to the glass that is below.
    Motion side;
    side.down = {1.0F, 0.0F};
    run(globe, 15.0F, side);
    CHECK(meanX(globe) > 50.0F);
    // Upside down it is at the top.
    side.down = {0.0F, -1.0F};
    run(globe, 15.0F, side);
    CHECK(resting(globe) == 0);
}

void testSky()
{
    using aquarium::skyAt;
    // Without a clock and at noon it is as it was.
    CHECK(skyAt(-1).water == 0xA9DCEB && skyAt(12 * 60).water == 0xA9DCEB && skyAt(12 * 60).air == 0xF1F7FA);
    CHECK(skyAt(12 * 60).shade == 0.0F && skyAt(12 * 60).stars == 0.0F && skyAt(12 * 60).moon < 0.0F);
    CHECK(skyAt(23 * 60).stars == 1.0F && skyAt(23 * 60).sun < 0.0F && skyAt(23 * 60).moon > 0.0F);
    CHECK(skyAt(2 * 60).moon > skyAt(23 * 60).moon);
    for (int minute = 0; minute < aquarium::DayMinutes; ++minute) {
        const auto now  = skyAt(minute);
        const auto next = skyAt((minute + 1) % aquarium::DayMinutes);
        CHECK(now.sun <= 1.0F && now.moon <= 1.0F);
        // No jumps.
        CHECK(std::abs(now.shade - next.shade) < 0.01F);
        CHECK(std::abs(static_cast<int>(now.air >> 16) - static_cast<int>(next.air >> 16)) <= 3);
    }
}

}  // namespace

int main()
{
    testSnow();
    testSky();
    return finish();
}
