/*
 * SPDX-FileCopyrightText: 2027 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <algorithm>
#include <apps/app_deep_dive/dive_rules.h>
#include <cmath>
#include <random>

using namespace deep_dive;

namespace {

constexpr float Step = 1.0F / 60.0F;
std::mt19937 generator(5);

// What a player knows: what the lamp lights and what the sonar showed. The walls that were seen are remembered.
struct Player {
    float pingEvery = 2.5F;
    bool takes      = true;
    bool runs       = true;

    float wait  = 0.0F;
    float known = 0.0F;
    float wrong = 0.0F;
    int ticks   = 0;
    bool pings  = false;

    Vector hand(const Rules& rules)
    {
        const Vector at = rules.place();
        if (ticks++ % 20 == 0) {
            wrong = static_cast<float>(generator() % 2001U) / 1000.0F - 1.0F;
        }
        wait -= Step;
        pings = pingEvery > 0.0F && wait <= 0.0F;
        if (pings) {
            wait = pingEvery;
        }
        known = std::max(known, at.y + LampRadius * 0.6F);
        for (const auto& ping : rules.pings()) {
            if (ping.age >= 0.0F) {
                known = std::max(known, ping.from.y + std::min(PingReach, ping.age * PingSpeed) * 0.8F);
            }
        }
        const float ahead = std::min(known, at.y + 45.0F);
        Vector goal       = {(rules.leftWall(ahead) + rules.rightWall(ahead)) / 2.0F, ahead + 30.0F};
        Vector away;
        for (const auto& thing : rules.things()) {
            const float far = std::max(1.0F, std::hypot(thing.place.x - at.x, thing.place.y - at.y));
            const bool seen = rules.shown(thing.place) > 0.1F || far < LampRadius;
            if (!seen || thing.kind == Kind::Nothing) {
                continue;
            }
            if (thing.kind == Kind::Fish) {
                if (runs && thing.full <= 0.0F && far < 60.0F) {
                    away.x += (at.x - thing.place.x) / far * 1.3F;
                    away.y += (at.y - thing.place.y) / far * 0.6F;
                }
            } else if (takes && thing.place.y > at.y - 20.0F && far < 110.0F) {
                goal = thing.place;
            }
        }
        const float across = goal.x - at.x;
        const float down   = goal.y - at.y;
        const float size   = std::max(1.0F, std::hypot(across, down));
        return {std::clamp(across / size * 1.3F + away.x + wrong * 0.25F, -1.0F, 1.0F),
                std::clamp(down / size + away.y, -1.0F, 1.0F)};
    }
};

int play(const char* name, Player first, int games = 150)
{
    long points = 0, metres = 0, pearls = 0, bites = 0, bumps = 0, bubbles = 0;
    double seconds = 0.0;
    int best       = 0;
    for (int game = 0; game < games; ++game) {
        Rules rules;
        rules.start(static_cast<std::uint32_t>(game) * 7919U + 3U);
        Player player = first;
        int steps     = 0;
        while (!rules.over() && steps < 60 * 1800) {
            const auto hand   = player.hand(rules);
            const auto events = rules.step(hand, player.pings, Step);
            bites += (events & Bitten) != 0 ? 1 : 0;
            bumps += (events & Bumped) != 0 ? 1 : 0;
            bubbles += (events & Air) != 0 ? 1 : 0;
            const auto at = rules.place();
            CHECK(std::isfinite(at.x) && at.x > rules.leftWall(at.y) && at.x < rules.rightWall(at.y));
            ++steps;
        }
        CHECK(rules.over());
        points += rules.score();
        metres += rules.metres();
        pearls += rules.pearls();
        best = std::max(best, rules.score());
        seconds += steps / 60.0;
    }
    std::printf("%-20s %5ld points (best %d), %4ld m, %4.1f pearls, %4.1f bubbles, %4.1f bites, %4.1f bumps, %4.0f s\n",
                name, points / games, best, metres / games, double(pearls) / games, double(bubbles) / games,
                double(bites) / games, double(bumps) / games, seconds / games);
    return static_cast<int>(points / games);
}

void testPing()
{
    Rules rules;
    rules.start(9);
    const Vector near = {0.0F, 60.0F}, far = {0.0F, PingReach + 20.0F};
    CHECK(rules.shown(near) == 0.0F);
    CHECK((rules.step({}, true, Step) & Pinged) != 0);
    // Not again at once.
    CHECK((rules.step({}, true, Step) & Pinged) == 0);
    for (int step = 0; step < 30; ++step) {
        rules.step({}, false, Step);
        CHECK(rules.shown(far) == 0.0F);
    }
    CHECK(rules.shown(near) > 0.5F);
    for (int step = 0; step < 60 * 4; ++step) {
        rules.step({}, false, Step);
    }
    CHECK(rules.shown(near) == 0.0F);
    CHECK(rules.pingReady() == 1.0F);
}

void testCave()
{
    for (std::uint32_t seed = 1; seed < 60; ++seed) {
        Rules rules;
        rules.start(seed);
        for (float y = 0.0F; y < 15000.0F; y += 3.0F) {
            CHECK(rules.rightWall(y) - rules.leftWall(y) > 3.5F * SubRadius);
            // No step that a submarine cannot follow.
            CHECK(std::abs(rules.leftWall(y + 3.0F) - rules.leftWall(y)) < 12.0F);
        }
    }
}

}  // namespace

int main()
{
    testPing();
    testCave();
    const int still   = play("still", {.pingEvery = 0.0F, .takes = false, .runs = false});
    const int blind   = play("no sonar", {.pingEvery = 0.0F});
    const int careful = play("sonar, 2.5 s", {});
    const int noisy   = play("sonar, always", {.pingEvery = 1.2F});
    play("sonar, 4 s", {.pingEvery = 4.0F});
    play("does not take", {.takes = false});
    (void)noisy;
    CHECK(still < careful && blind < careful);
    return finish();
}
