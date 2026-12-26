/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <algorithm>
#include <apps/app_safe_cracker/safe_rules.h>
#include <cmath>
#include <initializer_list>
#include <vector>

using namespace safe_cracker;

namespace {

constexpr float Step = 1.0F / 60.0F;

// Turns at a steady speed to an angle.
struct Player {
    Rules rules;
    float angle         = 0.0F;
    std::uint8_t events = NoEvent;

    void turnTo(float goal, float speed)
    {
        while (angle != goal && rules.phase() != Phase::Over) {
            const float change = std::clamp(goal - angle, -speed * Step, speed * Step);
            angle += change;
            events |= rules.step(angle, change / Step, std::nullopt, Step);
        }
    }
    std::uint8_t press()
    {
        return rules.step(angle, 0.0F, angle, Step);
    }
    void rest(float seconds)
    {
        for (int step = 0; step < static_cast<int>(seconds / Step); ++step) {
            events |= rules.step(angle, 0.0F, std::nullopt, Step);
        }
    }
};

void testNumbers()
{
    CHECK(Rules::numberAt(0.0F) == 0);
    CHECK(Rules::numberAt(-6.0F) == 1);
    CHECK(Rules::numberAt(6.0F) == 59);
    CHECK(Rules::numberAt(-360.0F) == 0);
    CHECK(Rules::numberAt(725.0F) == 59);
    CHECK(Rules::numberAt(2.0F) == 0);
}

void testTargets()
{
    for (std::uint32_t seed = 0; seed < 3000; ++seed) {
        Player player;
        player.angle = 720.0F;
        player.rules.start(seed, player.angle);
        float before = player.angle;
        int turned   = 0;
        for (int number = 0; number < NumbersPerSafe; ++number) {
            const float target = player.rules.target();
            CHECK(std::abs(target - 720.0F) <= 108.1F);
            CHECK(std::abs(target - before) >= 35.9F);
            // Right and left in turn.
            CHECK((target > before) == (player.rules.direction() > 0));
            CHECK(player.rules.direction() != turned);
            turned       = player.rules.direction();
            before       = target;
            player.angle = target;
            CHECK(player.press() & Found);
        }
        CHECK(player.rules.phase() == Phase::Opening);
        CHECK(player.rules.opened() == 1);
    }
}

void testClue()
{
    Player player;
    player.rules.start(7, 0.0F);
    const auto direction = static_cast<float>(player.rules.direction());
    const float target   = player.rules.target();
    float last           = 0.0F;
    while (std::abs(target - player.angle) > 0.5F) {
        player.turnTo(player.angle + direction, 40.0F);
        CHECK(player.rules.closeness() >= last);
        last = player.rules.closeness();
    }
    CHECK(player.rules.onNumber());
    CHECK_NEAR(last, 1.0F, 0.01F);
    player.turnTo(target + direction * 14.0F, 40.0F);
    CHECK(!player.rules.onNumber());
    CHECK(player.rules.closeness() < 1.0F);
    // Nothing to hear on the way back.
    player.turnTo(target, 40.0F);
    CHECK(!player.rules.onNumber());
    CHECK(player.rules.closeness() == 0.0F);
    CHECK(player.rules.alarm() == 0.0F);
}

void testClicks()
{
    Player player;
    player.rules.start(3, 0.0F);
    int clicks = 0;
    for (int count = 0; count < 100; ++count) {
        // A hand that trembles between two numbers.
        clicks += (player.rules.step(count % 2 == 0 ? 2.8F : 3.2F, 0.0F, std::nullopt, Step) & Tick) != 0 ? 1 : 0;
    }
    CHECK(clicks == 0);
    for (int count = 0; count <= 60; ++count) {
        clicks += (player.rules.step(static_cast<float>(count), 0.0F, std::nullopt, Step) & Tick) != 0 ? 1 : 0;
    }
    CHECK(clicks == 10);
}

void testAlarm()
{
    Player player;
    player.rules.start(5, 0.0F);
    const float direction = static_cast<float>(player.rules.direction());
    player.turnTo(direction * 60.0F, player.rules.speedLimit() * 0.95F);
    CHECK(player.rules.alarm() == 0.0F);
    player.turnTo(-direction * 60.0F, player.rules.speedLimit() * 1.5F);
    CHECK(player.rules.tooFast());
    const float raised = player.rules.alarm();
    CHECK(raised > 0.3F && raised < 1.0F);
    player.rest(3.0F);
    CHECK(!player.rules.tooFast());
    CHECK(player.rules.alarm() < raised);
    // Guessing does not pay.
    player.rules.start(5, player.angle = 0.0F);
    std::uint8_t last = NoEvent;
    int presses       = 0;
    while (player.rules.phase() == Phase::Dialing && presses < 10) {
        last = player.press();
        CHECK(last & Wrong);
        ++presses;
    }
    CHECK(presses == 4);
    CHECK(last & Caught);
    CHECK(player.rules.score() == 0);
    CHECK(player.rules.step(0.0F, 0.0F, 0.0F, Step) == NoEvent);
}

// Safes opened by someone who turns at this part of the limit and needs this long to press.
int playWholeGame(std::uint32_t seed, float pace, float reaction)
{
    Player player;
    player.rules.start(seed, 0.0F);
    float tolerance = 100.0F;
    float seconds   = 0.0F;
    int score       = 0;
    while (player.rules.phase() != Phase::Over) {
        CHECK(player.rules.tolerance() <= tolerance);
        tolerance = player.rules.tolerance();
        for (int number = 0; number < NumbersPerSafe && player.rules.phase() == Phase::Dialing; ++number) {
            player.turnTo(player.rules.target(), player.rules.speedLimit() * pace);
            player.rest(reaction);
            player.press();
        }
        CHECK(player.rules.score() >= score);
        score = player.rules.score();
        player.rest(1.5F);
        player.turnTo(5.0F, 90.0F);
        player.rest(0.1F);
        seconds += 1.0F;
        CHECK(seconds < 200.0F);
    }
    CHECK(player.events & TimeOver);
    CHECK(player.rules.secondsLeft() == 0.0F);
    return player.rules.opened();
}

void testGame()
{
    for (std::uint32_t seed = 1; seed < 20; ++seed) {
        const int slow = playWholeGame(seed, 0.4F, 1.5F);
        const int fast = playWholeGame(seed, 0.9F, 0.4F);
        CHECK(slow >= 5 && slow <= 14);
        CHECK(fast > slow && fast <= 35);
    }
}

}  // namespace

int main()
{
    testNumbers();
    testTargets();
    testClue();
    testClicks();
    testAlarm();
    testGame();
    return finish();
}
