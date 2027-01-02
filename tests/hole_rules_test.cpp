/*
 * SPDX-FileCopyrightText: 2027 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <algorithm>
#include <apps/app_black_hole/hole_rules.h>
#include <cmath>
#include <random>
#include <vector>

using namespace black_hole;

namespace {

constexpr float Step = 1.0F / 60.0F;

struct Player {
    // Seconds between one look around and the next.
    float thinks = 0.4F;
    // How far it looks, as many times the hole.
    float sees = 12.0F;
    // Takes the best for its distance, not the nearest.
    bool greedy = true;
    // Of the tilt, in radians.
    float error = 0.15F;
};

int play(const char* name, const Player& player)
{
    std::mt19937 generator(7);
    std::vector<int> scores;
    float radius = 0.0F;
    int cleared = 0, newest[Kinds] = {};
    constexpr int Games = 60;
    for (int game = 1; game <= Games; ++game) {
        Rules rules;
        rules.start(static_cast<std::uint32_t>(game) * 7919U);
        const Thing* goal = nullptr;
        float wait = 0.0F, slant = 0.0F, time = 0.0F;
        while (!rules.over()) {
            wait -= Step;
            time += Step;
            if (wait <= 0.0F) {
                wait        = player.thinks;
                float value = 0.0F, nearest = 1e9F;
                slant = std::normal_distribution<float>(0.0F, player.error)(generator);
                goal  = nullptr;
                for (const auto& thing : rules.things()) {
                    if (thing.gone || thing.fallen > 0.0F || !rules.fits(thing.kind)) {
                        continue;
                    }
                    const float away = std::hypot(thing.place.x - rules.place().x, thing.place.y - rules.place().y);
                    if (away > player.sees * (rules.radius() + 1.0F)) {
                        // It goes on until it finds something.
                        if (value == 0.0F && away < nearest) {
                            nearest = away;
                            goal    = &thing;
                        }
                        continue;
                    }
                    const float points = player.greedy ? static_cast<float>(shapeOf(thing.kind).points) : 1.0F;
                    if (const float good = points / (away + 1.0F); good > value) {
                        value = good;
                        goal  = &thing;
                    }
                }
            }
            const Vector to = goal != nullptr ? goal->place : Vector{};
            const float dx = to.x - rules.place().x, dy = to.y - rules.place().y;
            const float angle = std::atan2(dy, dx) + slant;
            const float force = std::min(1.0F, std::hypot(dx, dy) / (rules.radius() * 0.8F + 0.4F));
            const auto events = rules.step({std::cos(angle) * force, std::sin(angle) * force}, Step);
            cleared += (events & Cleared) != 0 ? 1 : 0;
            CHECK(std::abs(rules.place().x) <= CityHalf && std::abs(rules.place().y) <= CityHalf);
            CHECK(time < GameSeconds + 4 * ClockSeconds + 1.0F);
        }
        scores.push_back(rules.score());
        radius += rules.radius() / Games;
        ++newest[static_cast<int>(rules.newest())];
    }
    std::sort(scores.begin(), scores.end());
    std::printf("%-14s points %5d, from %d to %d, radius %.1f, %d cleared, largest", name, scores[Games / 2],
                scores.front(), scores.back(), radius, cleared);
    for (const int count : newest) {
        std::printf(" %d", count);
    }
    std::printf("\n");
    return scores[Games / 2];
}

void testCity()
{
    int all = 0;
    for (std::uint32_t seed = 1; seed < 100; ++seed) {
        Rules rules;
        rules.start(seed);
        int points = 0, clocks = 0;
        for (const auto& thing : rules.things()) {
            points += shapeOf(thing.kind).points;
            clocks += thing.kind == Kind::Clock ? 1 : 0;
            CHECK(std::abs(thing.place.x) <= CityHalf && std::abs(thing.place.y) <= CityHalf);
        }
        CHECK(clocks == 4 && rules.things().size() < 1290);
        all += points;
        // There is always something that fits at the start.
        CHECK(std::any_of(rules.things().begin(), rules.things().end(), [&rules](const Thing& thing) {
            return rules.fits(thing.kind) && std::hypot(thing.place.x, thing.place.y) < 14.0F;
        }));
    }
    std::printf("a city is worth %d points\n", all / 99);
    for (std::size_t kind = 1; kind < Kinds; ++kind) {
        CHECK(shapeOf(static_cast<Kind>(kind)).needs > shapeOf(static_cast<Kind>(kind - 1)).needs);
    }
}

void testStill()
{
    Rules rules;
    rules.start(3);
    while (!rules.over()) {
        rules.step({}, Step);
    }
    CHECK(rules.step({1.0F, 0.0F}, Step) == NoEvent);
    CHECK(rules.score() < 60);
}

}  // namespace

int main()
{
    testCity();
    testStill();
    const int first = play("beginner", {.thinks = 1.4F, .sees = 5.0F, .greedy = false, .error = 0.5F});
    const int usual = play("usual", {.thinks = 0.8F, .sees = 7.0F, .greedy = true, .error = 0.3F});
    const int good  = play("good", {.thinks = 0.4F, .sees = 10.0F, .greedy = true, .error = 0.15F});
    play("perfect", {.thinks = 0.1F, .sees = 30.0F, .greedy = true, .error = 0.0F});
    CHECK(first < usual && usual < good);
    return finish();
}
