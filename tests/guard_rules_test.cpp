/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <apps/app_motion_guard/guard_rules.h>
#include <apps/common/motion_game/random.h>
#include <cmath>

using namespace motion_guard;

namespace {

constexpr float Step = 0.02F;
constexpr motion::Vector Flat{0.01F, -0.02F, 0.99F};

Guard armed(Alertness alertness)
{
    Guard guard;
    guard.arm(alertness);
    CHECK(guard.secondsToArm() == 5);
    // Still in the hand for two seconds: that is not an alarm.
    for (int step = 0; step < 100; ++step) {
        guard.step({0.5F * std::sin(static_cast<float>(step)), 0.4F, 0.8F}, Step);
    }
    for (int step = 0; step < 160; ++step) {
        guard.step(Flat, Step);
    }
    CHECK(guard.state() == State::Armed && guard.alarms() == 0);
    return guard;
}

motion::Vector tilted(float degrees)
{
    const float angle = degrees / 57.29578F;
    return {Flat.x, std::sin(angle), std::cos(angle)};
}

}  // namespace

int main()
{
    motion_game::Random random(3);
    // Hours on a table, with the noise of the sensor and one wrong reading now and then. It gets warm meanwhile.
    for (const auto alertness : {Alertness::Low, Alertness::Normal, Alertness::High}) {
        Guard guard = armed(alertness);
        for (int step = 0; step < 400000; ++step) {
            const auto noise     = [&random]() { return random.between(-0.012F, 0.012F); };
            const float drift    = 0.06F * static_cast<float>(step) / 400000.0F;
            motion::Vector force = {Flat.x + noise() + drift, Flat.y + noise(), Flat.z + noise()};
            if (step % 5000 == 4999) {
                force = {2.0F, 2.0F, 2.0F};
            }
            guard.step(force, Step);
        }
        CHECK(guard.state() == State::Armed && guard.alarms() == 0);
        // Taken in the hand.
        for (int step = 0; step < 10; ++step) {
            guard.step(tilted(35.0F), Step);
        }
        CHECK(guard.state() == State::Alarm && guard.alarms() == 1);
        // Left alone it watches again, how it is now.
        for (int step = 0; step < 1700; ++step) {
            guard.step(tilted(35.0F), Step);
        }
        CHECK(guard.state() == State::Armed && guard.alarms() == 1);
        guard.disarm();
        CHECK(guard.state() == State::Off && guard.alarms() == 1);
    }

    // The same small movement with each level: ten degrees.
    const auto rings = [](Alertness alertness, float degrees) {
        Guard guard = armed(alertness);
        for (int step = 0; step < 20; ++step) {
            guard.step(tilted(degrees), Step);
        }
        return guard.state() == State::Alarm;
    };
    CHECK(!rings(Alertness::Low, 10.0F) && rings(Alertness::Normal, 10.0F) && rings(Alertness::High, 10.0F));
    CHECK(!rings(Alertness::Normal, 3.0F) && rings(Alertness::High, 5.0F));

    // With the slow readings of a dark display too.
    Guard slow = armed(Alertness::Normal);
    slow.step(tilted(30.0F), 0.2F);
    slow.step(tilted(30.0F), 0.2F);
    CHECK(slow.state() == State::Alarm);
    return finish();
}
