/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <algorithm>
#include <apps/app_tea_time/tea_rules.h>
#include <cmath>
#include <cstdio>

using namespace tea_time;

namespace {

constexpr float Step = 1.0F / 60.0F;

struct Result {
    int served = 0;
    int score  = 0;
    int empty  = 0;
};

// Tilts towards a point ahead, up to some tilt, turning the hand at some speed, after some time.
Result play(std::uint32_t seed, float most, float hand, std::size_t ahead)
{
    Rules rules;
    rules.start(seed);
    Result result;
    float x       = 0.0F;
    float y       = 0.0F;
    float seconds = 0.0F;
    // The hand is never still.
    const float phase = static_cast<float>(seed % 628) / 100.0F;
    while (rules.phase() != Phase::Over) {
        const Vector goal = rules.point(std::min(rules.pointCount() - 1, rules.nearest() + ahead));
        const Vector to   = {goal.x - rules.cup().x, goal.y - rules.cup().y};
        const float size  = std::max(1.0F, std::hypot(to.x, to.y));
        const bool carry  = rules.phase() == Phase::Carrying;
        x += std::clamp((carry ? to.x / size * most : 0.0F) - x, -hand * Step, hand * Step);
        y += std::clamp((carry ? to.y / size * most : 0.0F) - y, -hand * Step, hand * Step);
        const float tea   = rules.tea();
        const int score   = rules.score();
        const auto events = rules.step(x + most * 0.3F * std::sin(seconds * 6.0F + phase),
                                       y + most * 0.3F * std::sin(seconds * 7.3F), Step);
        seconds += Step;
        CHECK(rules.tea() >= 0.0F && rules.tea() <= 1.0F);
        CHECK(rules.tea() <= tea || (events & NewCup) != 0);
        CHECK((rules.score() != score) == ((events & Delivered) != 0));
        CHECK(std::isfinite(rules.cup().x) && std::isfinite(rules.slosh().x));
        // Never out of the path.
        float distance = 1.0e9F;
        for (std::size_t index = 0; index < rules.pointCount(); ++index) {
            distance = std::min(distance,
                                std::hypot(rules.point(index).x - rules.cup().x, rules.point(index).y - rules.cup().y));
        }
        CHECK(distance <= rules.halfWidth() - CupRadius + PathStep);
        result.empty += (events & Emptied) != 0 ? 1 : 0;
        CHECK(seconds < 300.0F);
    }
    result.served = rules.served();
    result.score  = rules.score();
    return result;
}

float average(const char* name, float most, float hand, std::size_t ahead)
{
    float served = 0.0F;
    float score  = 0.0F;
    float empty  = 0.0F;
    for (std::uint32_t seed = 1; seed <= 100; ++seed) {
        const auto result = play(seed * 7919U, most, hand, ahead);
        served += static_cast<float>(result.served) / 100.0F;
        score += static_cast<float>(result.score) / 100.0F;
        empty += static_cast<float>(result.empty) / 100.0F;
    }
    std::printf("%s: %.1f cups, %.0f points, %.1f empty\n", name, served, score, empty);
    return score;
}

void thePath()
{
    for (std::uint32_t seed = 1; seed <= 200; ++seed) {
        Rules rules;
        rules.start(seed);
        CHECK(rules.pointCount() <= Rules::MaxPoints);
        for (std::size_t index = 1; index < rules.pointCount(); ++index) {
            CHECK(rules.point(index).y < rules.point(index - 1).y);
        }
    }
}

// Tea left after one second of push.
float teaAfter(float tilt, bool shaking)
{
    Rules rules;
    rules.start(3);
    for (int step = 0; step < 60; ++step) {
        // The path starts with a straight part.
        const float now = shaking && step / 21 % 2 == 1 ? tilt : -tilt;
        rules.step(0.0F, now, Step);
    }
    return rules.tea();
}

void theTea()
{
    CHECK(teaAfter(0.0F, false) == 1.0F);
    CHECK(teaAfter(0.3F, false) == 1.0F);
    CHECK(teaAfter(1.0F, false) < 0.97F);
    CHECK(teaAfter(1.0F, true) < teaAfter(1.0F, false));
}

}  // namespace

int main()
{
    thePath();
    theTea();
    const float still   = average("still", 0.0F, 3.0F, 4);
    const float careful = average("careful", 0.3F, 1.5F, 4);
    const float normal  = average("normal", 0.55F, 2.5F, 4);
    const float hasty   = average("hasty", 1.0F, 8.0F, 4);
    CHECK(still == 0.0F);
    // Neither too slow nor too fast.
    CHECK(normal > careful);
    CHECK(normal > hasty);
    return finish();
}
