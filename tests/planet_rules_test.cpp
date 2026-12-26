/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <algorithm>
#include <apps/app_tiny_planet/planet_rules.h>
#include <cmath>
#include <cstdio>

using namespace tiny_planet;

namespace {

constexpr float Step = 1.0F / 60.0F;

struct Player {
    // Towards the nearest small one, and away from the large ones.
    float hunger = 0.0F;
    float fear   = 0.0F;
    bool pulls   = false;
    // Seconds between two decisions.
    float reaction = 0.2F;
};

struct Result {
    float score   = 0.0F;
    float eaten   = 0.0F;
    float hits    = 0.0F;
    float seconds = 0.0F;
};

Result play(std::uint32_t seed, const Player& player)
{
    Rules rules;
    rules.start(seed);
    Result result;
    float x    = 0.0F;
    float y    = 0.0F;
    float wait = 0.0F;
    while (!rules.over()) {
        wait -= Step;
        if (wait <= 0.0F) {
            wait            = player.reaction;
            x               = 0.0F;
            y               = 0.0F;
            float best      = 1.0e9F;
            const float own = rules.radius();
            for (const auto& body : rules.bodies()) {
                const float distance = std::hypot(body.place.x, body.place.y);
                if (rules.edible(body) && distance < best && distance < own * 7.0F) {
                    best = distance;
                    x    = body.place.x / distance * player.hunger;
                    y    = body.place.y / distance * player.hunger;
                }
            }
            for (const auto& body : rules.bodies()) {
                const float distance = std::hypot(body.place.x, body.place.y);
                const float gap      = distance - body.radius - own;
                if (!rules.edible(body) && gap < own * 2.0F) {
                    x -= body.place.x / distance * player.fear * (1.0F - gap / own / 2.0F);
                    y -= body.place.y / distance * player.fear * (1.0F - gap / own / 2.0F);
                }
            }
        }
        const float before = rules.radius();
        const auto events  = rules.step(std::clamp(x, -1.0F, 1.0F), std::clamp(y, -1.0F, 1.0F), player.pulls, Step);
        result.seconds += Step;
        result.hits += (events & Hit) != 0 ? 1.0F : 0.0F;
        CHECK((events & Grown) == 0 || (events & Hit) != 0 || rules.radius() > before);
        CHECK((events & Hit) == 0 || (events & Grown) != 0 || rules.radius() < before);
        CHECK(std::isfinite(rules.radius()) && std::isfinite(rules.speed().x));
        CHECK(result.seconds < GameSeconds + 1.0F);
        for (const auto& body : rules.bodies()) {
            CHECK(body.radius > 0.0F && std::isfinite(body.place.x) && std::isfinite(body.place.y));
        }
    }
    CHECK(rules.score() > 0);
    result.score = static_cast<float>(rules.score());
    result.eaten = static_cast<float>(rules.eaten());
    return result;
}

Result average(const char* name, const Player& player)
{
    Result all;
    constexpr int Games = 60;
    for (int game = 1; game <= Games; ++game) {
        const auto result = play(static_cast<std::uint32_t>(game) * 7919U, player);
        all.score += result.score / Games;
        all.eaten += result.eaten / Games;
        all.hits += result.hits / Games;
        all.seconds += result.seconds / Games;
    }
    std::printf("%s: %.0f km, %.0f eaten, %.1f hits, %.0f s\n", name, all.score, all.eaten, all.hits, all.seconds);
    return all;
}

}  // namespace

int main()
{
    const auto still   = average("still", {});
    const auto greedy  = average("greedy", {1.0F, 0.0F, false, 0.2F});
    const auto slow    = average("slow", {0.7F, 1.5F, false, 0.6F});
    const auto careful = average("careful", {0.9F, 2.0F, false, 0.2F});
    const auto best    = average("careful, with pull", {0.9F, 2.0F, true, 0.2F});
    CHECK(careful.score > greedy.score && slow.score > still.score);
    CHECK(best.score > careful.score && careful.score > slow.score);
    CHECK(careful.hits < greedy.hits);
    return finish();
}
