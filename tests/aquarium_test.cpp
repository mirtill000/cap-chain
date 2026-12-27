/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <algorithm>
#include <apps/common/screensaver/effects/aquarium.h>
#include <cmath>

using namespace aquarium;

namespace {

constexpr float Step = 0.033F;

void checkLife(const Aquarium& tank)
{
    CHECK(std::abs(tank.angle()) <= 180.0F);
    for (const auto& fish : tank.fish()) {
        CHECK(std::abs(fish.place.x) <= 92.0F);
        CHECK(fish.place.y > Floor + fish.size && fish.place.y < Surface - fish.size);
        CHECK(std::abs(fish.facing) <= 1.0F);
    }
    for (const auto& bubble : tank.bubbles()) {
        CHECK(std::abs(bubble.place.x) < 200.0F && std::abs(bubble.place.y) < 220.0F);
    }
    CHECK(std::abs(tank.surface(0.0F) - Surface) < 10.0F);
    CHECK(std::abs(tank.surface(120.0F) - Surface) < 70.0F);
}

// Upright and turned clockwise by some degrees.
Motion held(float degrees, float turn = 0.0F)
{
    Motion motion;
    motion.up   = {-std::sin(degrees / 57.29578F), -std::cos(degrees / 57.29578F)};
    motion.turn = turn;
    return motion;
}

}  // namespace

int main()
{
    for (std::uint32_t seed = 1; seed <= 6; ++seed) {
        Aquarium tank(seed);
        float moved = 0.0F;
        for (int step = 0; step < 6000; ++step) {
            const float before = tank.fish()[0].place.x;
            tank.step(Step, {});
            moved += std::abs(tank.fish()[0].place.x - before);
            checkLife(tank);
            CHECK_NEAR(tank.angle(), 0.0, 0.01);
        }
        // It goes on swimming.
        CHECK(moved > 1500.0F);
    }

    // The water stays level at any angle.
    for (int degrees = -170; degrees <= 170; degrees += 20) {
        Aquarium tank(7);
        for (int step = 0; step < 90; ++step) {
            tank.step(Step, held(static_cast<float>(degrees)));
        }
        CHECK_NEAR(tank.angle(), -degrees, 0.5);
    }

    // Followed all around by the gyroscope, without delay.
    {
        Aquarium tank(3);
        for (int step = 0; step < 400; ++step) {
            const float degrees = 90.0F * Step * static_cast<float>(step + 1);
            tank.step(Step, held(degrees, 90.0F));
            const float error = tank.angle() + degrees;
            CHECK_NEAR(error - 360.0F * std::round(error / 360.0F), 0.0, 1.0);
            checkLife(tank);
        }
    }

    // On the table the world stays where it was, then comes back.
    {
        Aquarium tank(4);
        Motion motion;
        motion.up   = {0.0F, 0.0F};
        motion.turn = 180.0F;
        for (int step = 0; step < 15; ++step) {
            tank.step(Step, motion);
        }
        CHECK(tank.angle() < -65.0F);
        motion.turn = 0.0F;
        for (int step = 0; step < 300; ++step) {
            tank.step(Step, motion);
        }
        CHECK_NEAR(tank.angle(), 0.0, 1.0);
    }

    // The fish that were caught, with others until there are enough. Those too many are left out.
    for (const std::size_t count : {0U, 2U, 8U, 12U}) {
        std::vector<Guest> guests;
        for (std::size_t index = 0; index < count; ++index) {
            guests.push_back({static_cast<int>(20 + index), 14.0F});
        }
        Aquarium tank(9, guests);
        CHECK(tank.fish().size() == (count < 5 ? 5U : 8U));
        for (std::size_t index = 0; index < tank.fish().size(); ++index) {
            CHECK((tank.fish()[index].kind >= 20) == (index < count));
        }
        for (int step = 0; step < 3000; ++step) {
            tank.step(1.0F / 30.0F, {});
            checkLife(tank);
        }
    }

    // A shake frightens the fish and makes waves, which end.
    {
        Aquarium tank(5);
        Motion motion;
        for (int step = 0; step < 30; ++step) {
            motion.force = step % 2 == 0 ? 2.5F : 0.2F;
            motion.turn  = step % 6 < 3 ? 900.0F : -900.0F;
            tank.step(Step, motion);
            checkLife(tank);
        }
        CHECK(tank.fish()[0].fear > 0.3F);
        for (int step = 0; step < 400; ++step) {
            tank.step(Step, {});
            checkLife(tank);
        }
        CHECK(tank.fish()[0].fear == 0.0F);
        CHECK(std::abs(tank.surface(100.0F) - Surface) < 2.5F);
    }
    return finish();
}
