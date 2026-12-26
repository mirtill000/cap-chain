/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <algorithm>
#include <apps/app_sky_glider/glider_rules.h>
#include <cmath>

using namespace sky_glider;

namespace {

constexpr float Step = 1.0F / 60.0F;

struct Player {
    float reaction = 0.12F;
    bool boosts    = false;
    bool windy     = true;
    bool still     = false;
};

struct Result {
    float score   = 0.0F;
    float passed  = 0.0F;
    float lost    = 0.0F;
    float seconds = 0.0F;
};

float turned(float degrees)
{
    return degrees - 360.0F * std::floor((degrees + 180.0F) / 360.0F);
}

Result play(std::uint32_t seed, const Player& player)
{
    Rules rules;
    rules.start(seed);
    Result result;
    float wait = 0.0F;
    float roll = 0.0F;
    bool ready = false;
    float nose = 0.0F;
    while (!rules.over() && result.seconds < 250.0F) {
        wait -= Step;
        const auto& plane = rules.plane();
        if (!player.still && wait <= 0.0F) {
            wait                 = player.reaction;
            const auto& ring     = rules.rings()[0];
            const float distance = std::max(4.0F, std::hypot(ring.x - plane.x, ring.y - plane.y));
            ready                = distance > 60.0F && std::abs(roll) < 0.2F && std::abs(nose) < 0.4F;
            const float time     = distance / plane.speed;
            const float x        = ring.x - plane.x - (player.windy ? rules.wind().x * time : 0.0F);
            const float y        = ring.y - plane.y - (player.windy ? rules.wind().y * time : 0.0F);
            roll                 = std::clamp(turned(std::atan2(x, y) * 57.3F - plane.heading) * 0.05F, -1.0F, 1.0F);
            nose = std::clamp(std::atan2(ring.height - plane.height, distance) * 57.3F / 24.0F, -1.0F, 1.0F);
        }
        const int score   = rules.score();
        const auto events = rules.step(roll, nose, player.boosts && ready, Step);
        result.seconds += Step;
        CHECK((rules.score() != score) == ((events & Through) != 0));
        CHECK((events & Perfect) == 0 || (events & Through) != 0);
        CHECK(plane.height > 0.0F && plane.height < 170.0F);
        CHECK(rules.boostReady() >= 0.0F && rules.boostReady() <= 1.0F);
        result.lost += (events & Lost) != 0 ? 1.0F : 0.0F;
    }
    CHECK(rules.over());
    result.score  = static_cast<float>(rules.score());
    result.passed = static_cast<float>(rules.passed());
    return result;
}

Result average(const char* name, const Player& player)
{
    Result all;
    constexpr int Games = 200;
    for (int game = 1; game <= Games; ++game) {
        const auto result = play(static_cast<std::uint32_t>(game) * 7919U, player);
        all.score += result.score / Games;
        all.passed += result.passed / Games;
        all.lost += result.lost / Games;
        all.seconds += result.seconds / Games;
    }
    std::printf("%s: %.0f points, %.1f rings, %.1f lost, %.0f s\n", name, all.score, all.passed, all.lost, all.seconds);
    return all;
}

}  // namespace

int main()
{
    const auto good  = average("good", {0.12F, false, true, false});
    const auto fast  = average("good, boosts", {0.12F, true, true, false});
    const auto blind = average("ignores the wind", {0.12F, false, false, false});
    const auto slow  = average("slow", {0.5F, false, true, false});
    const auto still = average("hands off", {0.12F, false, true, true});
    CHECK(good.score > still.score * 4.0F && good.score > slow.score);
    CHECK(fast.score > good.score && good.score >= blind.score);
    CHECK(good.passed > 15.0F && good.seconds > 60.0F && fast.seconds < 181.0F);
    return finish();
}
