/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <algorithm>
#include <apps/app_gyro_pong/pong_rules.h>
#include <cmath>

using namespace gyro_pong;

namespace {

constexpr float Step = 1.0F / 60.0F;

struct Result {
    int hits      = 0;
    int stars     = 0;
    int score     = 0;
    float seconds = 0.0F;
    // Farthest angle asked to the player.
    float reach = 0.0F;
    bool time   = false;
};

// Follows the ball at some degrees per second, after some time, with the paddle off by part of its width.
Result play(std::uint32_t seed, float pace, float delay, float off)
{
    Rules rules;
    rules.start(seed);
    Result result;
    float angle  = 0.0F;
    float waited = 0.0F;
    int walls    = 0;
    while (rules.phase() != Phase::Over) {
        if (rules.approaching() || rules.phase() == Phase::Serving) {
            waited += Step;
            if (waited >= delay) {
                const float goal = rules.landing() + off * rules.paddleDegrees();
                angle += std::clamp(goal - angle, -pace * Step, pace * Step);
            }
        }
        const auto events = rules.step(angle, Step);
        result.seconds += Step;
        if ((events & (Hit | WallHit | Served)) != 0) {
            waited = 0.0F;
        }
        if ((events & WallHit) != 0) {
            ++walls;
            // The wall is only at the top.
            const Vector ball = rules.ball();
            CHECK(std::abs(std::atan2(ball.x, -ball.y)) * 57.29578F <= WallDegrees);
        }
        if (rules.approaching()) {
            result.reach = std::max(result.reach, std::abs(rules.landing()));
        }
        result.stars += (events & Star) != 0 ? 1 : 0;
        result.time = (events & TimeOver) != 0;
        if (rules.phase() == Phase::Flying) {
            CHECK(std::hypot(rules.ball().x, rules.ball().y) <= FieldRadius);
            CHECK_NEAR(std::hypot(rules.direction().x, rules.direction().y), 1.0F, 0.001F);
        }
        CHECK(std::hypot(rules.star().x, rules.star().y) <= HitRadius - StarRadius);
        CHECK(result.seconds <= GameSeconds + 1.0F);
    }
    CHECK(std::abs(walls - rules.hits()) <= 1);
    result.hits  = rules.hits();
    result.score = rules.score();
    CHECK(result.score == result.hits * HitPoints + result.stars * StarPoints);
    CHECK(rules.step(angle, Step) == NoEvent);
    return result;
}

void testStill()
{
    // Holding still is not enough.
    int most = 0;
    for (std::uint32_t seed = 1; seed <= 200; ++seed) {
        const auto result = play(seed, 0.0F, 0.0F, 0.0F);
        CHECK(!result.time);
        most = std::max(most, result.hits);
    }
    CHECK(most <= 25);
}

void testGood()
{
    // Always possible for quick hands, within the reach of the wrists.
    int finished = 0;
    int stars    = 0;
    for (std::uint32_t seed = 1; seed <= 100; ++seed) {
        const auto result = play(seed, 260.0F, 0.12F, 0.0F);
        CHECK(result.reach <= 100.1F);
        CHECK(result.hits >= 40);
        finished += result.time ? 1 : 0;
        stars += result.stars;
    }
    CHECK(finished >= 90);
    CHECK(stars > 300);
}

void testAverage()
{
    double seconds = 0.0;
    double hits    = 0.0;
    for (std::uint32_t seed = 1; seed <= 200; ++seed) {
        const auto result = play(seed, 110.0F, 0.32F, 0.4F);
        seconds += static_cast<double>(result.seconds) / 200.0;
        hits += result.hits / 200.0;
    }
    std::printf("average player: %.0f seconds, %.0f hits\n", seconds, hits);
    CHECK(seconds >= 45.0 && seconds <= 170.0);
}

void testSpin()
{
    // The two sides of the paddle send the ball to different places.
    float left  = 0.0F;
    float right = 0.0F;
    for (const float off : {-0.8F, 0.8F}) {
        Rules rules;
        rules.start(9);
        const float angle   = rules.landing() + off * rules.paddleDegrees();
        std::uint8_t events = NoEvent;
        while ((events & Hit) == 0 && rules.phase() != Phase::Lost) {
            events = rules.step(angle, Step);
        }
        CHECK(events & Hit);
        while ((events & WallHit) == 0) {
            events = rules.step(angle, Step);
        }
        (off < 0.0F ? left : right) = rules.ball().x;
    }
    CHECK(std::abs(left - right) > 40.0F);
}

void testWholeTurns()
{
    // The paddle is the same after a whole turn.
    Rules rules;
    rules.start(4);
    std::uint8_t events = NoEvent;
    while ((events & (Hit | Missed)) == 0) {
        events = rules.step(rules.landing() + 720.0F, Step);
    }
    CHECK(events & Hit);
    while ((events & (WallHit)) == 0) {
        events = rules.step(720.0F, Step);
    }
    CHECK(std::abs(rules.landing()) <= 100.1F);
}

}  // namespace

int main()
{
    testStill();
    testGood();
    testAverage();
    testSpin();
    testWholeTurns();
    return finish();
}
