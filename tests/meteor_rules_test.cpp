/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <algorithm>
#include <apps/app_meteor_field/meteor_rules.h>
#include <cmath>
#include <cstdio>

using namespace meteor_field;

namespace {

constexpr float Step = 1.0F / 60.0F;

struct Run {
    int score     = 0;
    int wave      = 0;
    int ships     = 0;
    int stars     = 0;
    float seconds = 0.0F;
};

// Turns to the rock that is nearest, a little ahead of it, and moves only to run away. The hand is late and not exact.
Run play(std::uint32_t seed, float delay, float error)
{
    Rules rules;
    rules.start(seed);
    motion_game::Random random(seed * 7U + 1U);
    Run run;
    float hand_x = 0.0F;
    float hand_y = 0.0F;
    float wrong  = 0.0F;
    for (int step = 0; step < 60 * 200 && !rules.over(); ++step) {
        const auto& ship = rules.ship();
        float nearest    = 1.0e9F;
        float aim_x      = 0.0F;
        float aim_y      = 0.0F;
        int alive        = 0;
        for (const auto& rock : rules.rocks()) {
            if (!rock.alive()) {
                continue;
            }
            ++alive;
            CHECK(rock.x >= 0.0F && rock.x <= FieldSize && rock.y >= 0.0F && rock.y <= FieldSize);
            const float x    = shortWay(ship.x, rock.x);
            const float y    = shortWay(ship.y, rock.y);
            const float away = std::hypot(x, y) - rockRadius(rock.size);
            if (away < nearest) {
                nearest          = away;
                const float late = std::hypot(x, y) / 235.0F;
                aim_x            = x + rock.speedX * late;
                aim_y            = y + rock.speedY * late;
            }
        }
        CHECK(alive <= static_cast<int>(Rules::RockCount));
        if (step % 30 == 0) {
            wrong = random.between(-error, error);
        }
        float wanted_x = 0.0F;
        float wanted_y = 0.0F;
        if (alive > 0) {
            const float angle = std::atan2(aim_y, aim_x) + wrong / 57.29578F + (nearest < 22.0F ? 2.6F : 0.0F);
            const float much  = nearest < 22.0F ? 1.0F : 0.16F;
            wanted_x          = std::cos(angle) * much;
            wanted_y          = std::sin(angle) * much;
        }
        const float part = std::min(1.0F, Step / delay);
        hand_x += (wanted_x - hand_x) * part;
        hand_y += (wanted_y - hand_y) * part;
        const int before  = rules.ships();
        const auto events = rules.step(hand_x, hand_y, true, Step);
        CHECK(((events & Crashed) != 0) == (rules.ships() < before));
        run.stars += (events & Caught) != 0 ? 1 : 0;
        run.seconds += Step;
        CHECK(std::isfinite(ship.x) && ship.x >= 0.0F && ship.x <= FieldSize);
        CHECK(std::hypot(ship.speedX, ship.speedY) < 151.0F);
    }
    CHECK(rules.over());
    run.score = rules.score();
    run.wave  = rules.wave();
    run.ships = rules.ships();
    return run;
}

Run mean(float delay, float error)
{
    Run sum;
    int alive = 0;
    for (std::uint32_t seed = 1; seed <= 100; ++seed) {
        const Run run = play(seed, delay, error);
        sum.score += run.score;
        sum.wave += run.wave;
        sum.stars += run.stars;
        sum.seconds += run.seconds;
        alive += run.ships > 0 ? 1 : 0;
    }
    std::printf("delay %.2f error %.0f: score %d, wave %.1f, %.0f s, stars %.1f, alive at the end %d of 100\n",
                static_cast<double>(delay), static_cast<double>(error), sum.score / 100, sum.wave / 100.0,
                static_cast<double>(sum.seconds / 100.0F), sum.stars / 100.0, alive);
    sum.score /= 100;
    return sum;
}

void testStart()
{
    CHECK(std::abs(shortWay(230.0F, 10.0F) - 20.0F) < 0.001F && std::abs(shortWay(10.0F, 230.0F) + 20.0F) < 0.001F);
    for (std::uint32_t seed = 1; seed < 500; ++seed) {
        Rules rules;
        rules.start(seed);
        for (const auto& rock : rules.rocks()) {
            CHECK(!rock.alive() || std::hypot(shortWay(120.0F, rock.x), shortWay(120.0F, rock.y)) > 60.0F);
        }
        // The shield holds, then someone who does nothing loses all the ships or the time ends.
        for (float time = 0.0F; time < ShieldSeconds - 0.1F; time += Step) {
            CHECK((rules.step(0.0F, 0.0F, false, Step) & Crashed) == 0);
        }
    }
}

void testShip()
{
    // The right side down: it looks to the right and goes there. Level: it keeps looking there.
    Rules rules;
    rules.start(3);
    for (int step = 0; step < 40; ++step) {
        rules.step(1.0F, 0.0F, false, Step);
    }
    CHECK(std::abs(rules.ship().heading - 90.0F) < 1.0F && rules.ship().speedX > 40.0F);
    CHECK(std::abs(rules.ship().speedY) < 25.0F && rules.ship().thrust > 0.9F);
    rules.step(0.0F, 0.0F, false, Step);
    CHECK(std::abs(rules.ship().heading - 90.0F) < 1.0F && rules.ship().thrust == 0.0F);
    // Towards the player: down on the screen.
    for (int step = 0; step < 60; ++step) {
        rules.step(0.0F, 1.0F, false, Step);
    }
    CHECK(std::abs(std::abs(rules.ship().heading) - 180.0F) < 1.0F && rules.ship().speedY > 40.0F);
}

}  // namespace

int main()
{
    testStart();
    testShip();
    const Run beginner = mean(0.30F, 28.0F);
    const Run usual    = mean(0.18F, 14.0F);
    const Run good     = mean(0.10F, 5.0F);
    CHECK(beginner.score < usual.score && usual.score < good.score);
    return finish();
}
