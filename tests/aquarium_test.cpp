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
    for (float x = -170.0F; x <= 170.0F; x += 10.0F) {
        CHECK(std::abs(tank.surface(x) - Surface) < 46.0F);
    }
    for (const auto& drop : tank.drops()) {
        CHECK(drop.radius >= 0.0F && std::abs(drop.place.x) < 220.0F && drop.place.y < 220.0F);
    }
}

// Upright and turned clockwise by some degrees.
Motion held(float degrees, float turn = 0.0F)
{
    Motion motion;
    motion.up   = {-std::sin(degrees / 57.29578F), -std::cos(degrees / 57.29578F)};
    motion.turn = turn;
    return motion;
}

float volume(const Water& water)
{
    float sum = 0.0F;
    for (int x = -120; x < 120; ++x) {
        sum += water.height(static_cast<float>(x) + 0.5F);
    }
    return sum;
}

void testWater()
{
    // Still until something moves it.
    Water water;
    water.step(1.0F, 0.0F);
    CHECK(water.height(30.0F) == 0.0F);

    // Pushed for long, it lies on a slope and stays so. The same water, whatever happens.
    for (int step = 0; step < 900; ++step) {
        water.step(Step, 0.2F);
        CHECK(std::abs(volume(water)) < 2.0F);
    }
    CHECK_NEAR(water.height(90.0F), 18.0, 1.0);
    CHECK_NEAR(water.height(-90.0F), -18.0, 1.0);

    // Let go, it swings to the other side in half a period of the longest wave, 1.1 seconds, then calms down.
    int crossing = 0;
    for (int step = 1; step <= 60 && crossing == 0; ++step) {
        water.step(0.01F, 0.0F);
        crossing = water.height(100.0F) < 0.0F ? step : 0;
    }
    CHECK(crossing > 20 && crossing < 36);
    for (int step = 0; step < 900; ++step) {
        water.step(Step, 0.0F);
    }
    CHECK(std::abs(water.height(100.0F)) < 0.1F);

    // The length of the steps does not matter.
    Water fine;
    Water coarse;
    fine.disturb(-60.0F, 40.0F, 6.0F);
    coarse.disturb(-60.0F, 40.0F, 6.0F);
    for (int step = 0; step < 100; ++step) {
        fine.step(0.005F, 0.0F);
    }
    for (int step = 0; step < 5; ++step) {
        coarse.step(0.1F, 0.0F);
    }
    for (float x = -110.0F; x <= 110.0F; x += 20.0F) {
        CHECK_NEAR(fine.height(x), coarse.height(x), 0.05);
    }

    // A ring arrives far away later.
    Water ring;
    ring.disturb(-100.0F, 60.0F, 6.0F);
    ring.step(0.02F, 0.0F);
    CHECK(ring.height(-100.0F) > 0.4F && std::abs(ring.height(90.0F)) < 0.15F);
    float arrived = 0.0F;
    for (int step = 0; step < 50; ++step) {
        ring.step(0.02F, 0.0F);
        arrived = std::max(arrived, std::abs(ring.height(90.0F)));
    }
    CHECK(arrived > 0.15F);

    // Water goes neither through the glass nor through the bottom, and moves less below.
    Water swing;
    swing.step(0.2F, 0.3F);
    CHECK_NEAR(swing.current(-120.0F, 100.0F).x, 0.0, 0.01);
    CHECK_NEAR(swing.current(120.0F, 100.0F).x, 0.0, 0.01);
    CHECK_NEAR(swing.current(50.0F, 0.0F).y, 0.0, 0.01);
    CHECK(swing.current(0.0F, 144.0F).x > 1.3F * swing.current(0.0F, 10.0F).x && swing.current(0.0F, 10.0F).x > 0.0F);
    CHECK(swing.current(80.0F, 100.0F).y > 0.0F && swing.current(-80.0F, 100.0F).y < 0.0F);
}

void testLevel()
{
    // Counted on the pixels of a turned square.
    for (int degrees = -180; degrees <= 180; degrees += 9) {
        const float level   = levelAt(static_cast<float>(degrees), Surface);
        const float radians = static_cast<float>(degrees) / 57.29578F;
        int air             = 0;
        for (int row = -120; row < 120; ++row) {
            for (int column = -120; column < 120; ++column) {
                air += (static_cast<float>(column) + 0.5F) * std::sin(radians) -
                                   (static_cast<float>(row) + 0.5F) * std::cos(radians) >
                               level
                           ? 1
                           : 0;
            }
        }
        CHECK_NEAR(air, 240.0 * 54.0, 260.0);
    }
}

// The hand moves to the right: the water climbs on the left, throws drops when it is strong, and is still after a
// while.
void testPush()
{
    for (const float strength : {0.06F, 0.8F}) {
        Aquarium tank(11);
        Motion motion;
        motion.push = {strength, 0.0F};
        int drops   = 0;
        for (int step = 0; step < 10; ++step) {
            tank.step(Step, motion);
        }
        CHECK(tank.surface(-110.0F) > tank.surface(110.0F) + 80.0F * std::min(strength, 0.3F));
        for (int step = 0; step < 120; ++step) {
            motion.push.x = step < 40 && step % 16 < 8 ? strength : (step < 40 ? -strength : 0.0F);
            tank.step(Step, motion);
            checkLife(tank);
            for (const auto& drop : tank.drops()) {
                drops += drop.radius > 0.0F ? 1 : 0;
            }
        }
        CHECK(strength > 0.5F ? drops > 5 : drops == 0);
        for (int step = 0; step < 300; ++step) {
            tank.step(Step, {});
        }
        CHECK(std::abs(tank.surface(-110.0F) - tank.surface(110.0F)) < 5.0F);
    }
    // On a table that is not quite level it still looks level.
    Aquarium table(13);
    for (int step = 0; step < 300; ++step) {
        table.step(Step, {{0.1F, 0.0F}, 0.0F, {}, 1.0F});
    }
    CHECK(std::abs(table.surface(-110.0F) - table.surface(110.0F)) < 5.0F);
    // It never stops moving, but only a little.
    Aquarium calm(12);
    float highest = 0.0F;
    double sum    = 0.0;
    for (int step = 0; step < 3000; ++step) {
        calm.step(Step, {});
        highest = std::max(highest, std::abs(calm.surface(40.0F) - Surface));
        sum += std::pow(calm.surface(40.0F) - Surface, 2.0);
    }
    std::printf("calm: highest %.2f, usual %.2f\n", static_cast<double>(highest), std::sqrt(sum / 3000.0));
    CHECK(highest > 1.0F && highest < 5.0F);
}

// Shaken by hand, everything can still be followed with the eyes. It used to jump by more than 90 pixels.
void testShake()
{
    for (const float hertz : {3.0F, 5.0F, 7.0F}) {
        for (const float degrees : {30.0F, 60.0F, 90.0F}) {
            Aquarium tank(3);
            std::vector<Vector> places(tank.fish().size());
            double way          = 0.0;
            float longest       = 0.0F;
            bool foam           = false;
            bool sand           = false;
            constexpr int Steps = 200;
            for (int step = 0; step < Steps; ++step) {
                const float phase = 6.2831853F * hertz * Step * static_cast<float>(step);
                // The gyroscope measures no more than 1000.
                const float rate = 6.2831853F * hertz * degrees * std::cos(phase);
                Motion motion    = held(degrees * std::sin(phase), std::clamp(rate, -1000.0F, 1000.0F));
                motion.push      = {2.5F * std::sin(phase + 1.0F), 0.0F};
                motion.force     = 1.0F + 2.0F * std::abs(std::sin(phase + 1.0F));
                tank.step(Step, motion);
                checkLife(tank);
                const float sine   = std::sin(tank.angle() / 57.29578F);
                const float cosine = std::cos(tank.angle() / 57.29578F);
                for (std::size_t index = 0; index < places.size(); ++index) {
                    const Vector& place = tank.fish()[index].place;
                    const Vector screen = {place.x * cosine + place.y * sine, place.x * sine - place.y * cosine};
                    CHECK(std::abs(screen.x) < 105.0F && std::abs(screen.y) < 105.0F);
                    CHECK(std::abs(tank.fish()[index].roll) <= 1.0F);
                    if (step > 0) {
                        const float jump = std::hypot(screen.x - places[index].x, screen.y - places[index].y);
                        longest          = std::max(longest, jump);
                        way += static_cast<double>(jump);
                    }
                    places[index] = screen;
                }
                foam = foam || std::any_of(tank.fizz().begin(), tank.fizz().end(),
                                           [](const Fizz& fizz) { return fizz.radius > 0.0F; });
                sand = sand || std::any_of(tank.grains().begin(), tank.grains().end(),
                                           [](const Grain& grain) { return grain.afloat; });
            }
            CHECK(longest < 24.0F);
            CHECK(way / (Steps * static_cast<double>(places.size())) < 6.0);
            CHECK(foam && sand);
            // Then all is quiet again.
            for (int step = 0; step < 900; ++step) {
                tank.step(Step, {});
            }
            CHECK_NEAR(tank.angle(), 0.0, 1.0);
            for (const auto& fish : tank.fish()) {
                CHECK(fish.fear == 0.0F && std::abs(fish.roll) < 0.1F);
            }
            CHECK(std::none_of(tank.grains().begin(), tank.grains().end(),
                               [](const Grain& grain) { return grain.afloat; }));
        }
    }
}

}  // namespace

int main()
{
    testWater();
    testLevel();
    testPush();
    testShake();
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
        CHECK(std::abs(tank.surface(100.0F) - Surface) < 4.0F);
    }
    return finish();
}
