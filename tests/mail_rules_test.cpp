/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <algorithm>
#include <apps/app_mail_plane/mail_rules.h>
#include <cmath>

using namespace mail_plane;

namespace {

constexpr float Step = 1.0F / 60.0F;

struct Player {
    float reaction = 0.12F;
    // Tilt for each degree.
    float strength = 0.05F;
    // Thinks of the wind.
    bool windy = true;
    // Drops all the time, without looking.
    bool blind = false;
};

struct Result {
    float score     = 0.0F;
    float delivered = 0.0F;
    float late      = 0.0F;
    float wasted    = 0.0F;
};

float away(const Vector& a, const Vector& b)
{
    return std::hypot(a.x - b.x, a.y - b.y);
}

Result play(std::uint32_t seed, const Player& player)
{
    Rules rules;
    rules.start(seed);
    Result result;
    float wait  = 0.0F;
    float turn  = 0.0F;
    float quiet = 0.0F;
    while (!rules.over()) {
        wait -= Step;
        quiet -= Step;
        bool drop = false;
        if (wait <= 0.0F) {
            wait          = player.reaction;
            Vector target = {IslandX, IslandY};
            float nearest = 1000.0F;
            Vector spot   = rules.landing();
            if (!player.windy) {
                spot.x -= rules.wind().x * FallSeconds;
                spot.y -= rules.wind().y * FallSeconds;
            }
            for (const auto& house : rules.houses()) {
                if (house.waiting > 0.0F && away(house.place, spot) < nearest) {
                    nearest = away(house.place, spot);
                    target  = house.place;
                }
            }
            float side = std::atan2(target.x - spot.x, -(target.y - spot.y)) * 57.3F - rules.heading();
            side -= 360.0F * std::floor((side + 180.0F) / 360.0F);
            // Too near to turn: first away from it.
            turn = std::abs(side) > 60.0F && nearest < 40.0F ? 0.0F : std::clamp(side * player.strength, -1.0F, 1.0F);
            if (nearest < 7.0F && quiet <= 0.0F) {
                drop  = true;
                quiet = 1.5F;
            }
        }
        if (player.blind) {
            turn = 0.4F;
            drop = true;
        }
        const int score   = rules.score();
        const auto events = rules.step(turn, 0.0F, drop, Step);
        CHECK((rules.score() != score) == ((events & (OnRoof | InGarden)) != 0));
        CHECK(rules.plane().x > -30.0F && rules.plane().x < 270.0F);
        CHECK(rules.plane().y > -30.0F && rules.plane().y < 270.0F);
        result.late += (events & Late) != 0 ? 1.0F : 0.0F;
        result.wasted += (events & Wasted) != 0 ? 1.0F : 0.0F;
    }
    result.score     = static_cast<float>(rules.score());
    result.delivered = static_cast<float>(rules.delivered());
    return result;
}

Result average(const char* name, const Player& player)
{
    Result all;
    constexpr int Games = 200;
    for (int game = 1; game <= Games; ++game) {
        const auto result = play(static_cast<std::uint32_t>(game) * 7919U, player);
        all.score += result.score / Games;
        all.delivered += result.delivered / Games;
        all.late += result.late / Games;
        all.wasted += result.wasted / Games;
    }
    std::printf("%s: %.0f points, %.1f delivered, %.1f late, %.1f wasted\n", name, all.score, all.delivered, all.late,
                all.wasted);
    return all;
}

void theIsland()
{
    for (std::uint32_t seed = 1; seed <= 1000; ++seed) {
        Rules rules;
        rules.start(seed * 31U);
        const auto& houses = rules.houses();
        for (std::size_t index = 0; index < houses.size(); ++index) {
            CHECK(away(houses[index].place, {IslandX, IslandY}) <= IslandRadius - RoofRadius);
            for (std::size_t other = 0; other < index; ++other) {
                CHECK(away(houses[index].place, houses[other].place) > RoofRadius * 2.0F + 8.0F);
            }
        }
    }
}

}  // namespace

int main()
{
    theIsland();
    const auto good   = average("good", {0.12F, 0.05F, true, false});
    const auto slow   = average("slow", {0.3F, 0.018F, true, false});
    const auto simple = average("ignores the wind", {0.12F, 0.05F, false, false});
    const auto blind  = average("blind", {0.12F, 0.05F, true, true});
    CHECK(good.score > slow.score && good.score > simple.score && simple.score > blind.score);
    CHECK(good.delivered > 12.0F && good.late < 6.0F);
    return finish();
}
