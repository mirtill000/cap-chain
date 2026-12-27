/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <algorithm>
#include <apps/app_ski_slalom/slalom_rules.h>
#include <cmath>
#include <cstdio>

using namespace ski_slalom;

namespace {

constexpr float Step = 1.0F / 60.0F;

struct Run {
    int score     = 0;
    int passed    = 0;
    bool finished = false;
    float seconds = 0.0F;
    int falls     = 0;
};

// Aims at the next gate. The hand is late and never exact.
Run play(std::uint32_t seed, float delay, float error, float rush)
{
    Rules rules;
    rules.start(seed);
    motion_game::Random random(seed * 7U + 1U);
    Run run;
    float hand  = 0.0F;
    float wrong = 0.0F;
    for (int step = 0; step < 60 * 200 && !rules.over(); ++step) {
        const auto& skier = rules.skier();
        const Gate* next  = nullptr;
        for (const auto& gate : rules.gates()) {
            if (!gate.done && gate.y > skier.y && (next == nullptr || gate.y < next->y)) {
                next = &gate;
            }
        }
        if (step % 30 == 0) {
            wrong = random.between(-error, error);
        }
        float wanted = 0.0F;
        if (next != nullptr) {
            const float away = std::max(20.0F, next->y - skier.y);
            wanted           = std::atan((next->x + wrong - skier.x) / away * 1.3F) * 57.29578F / LargestAngle;
        }
        hand += (std::clamp(wanted, -1.0F, 1.0F) - hand) * std::min(1.0F, Step / delay);
        const auto events = rules.step(hand, rush, Step);
        run.falls += (events & Fallen) != 0 ? 1 : 0;
        run.seconds += Step;
        CHECK(std::abs(skier.x) <= HalfSlope && skier.speed >= 0.0F && skier.speed < 300.0F);
        for (const auto& tree : rules.trees()) {
            CHECK(std::isfinite(tree.x) && std::abs(tree.x) < 130.0F);
        }
    }
    CHECK(rules.over());
    run.score    = rules.score();
    run.passed   = rules.passed();
    run.finished = rules.finished();
    return run;
}

Run mean(float delay, float error, float rush)
{
    Run sum;
    int finished = 0;
    for (std::uint32_t seed = 1; seed <= 100; ++seed) {
        const Run run = play(seed, delay, error, rush);
        sum.score += run.score;
        sum.passed += run.passed;
        sum.seconds += run.seconds;
        sum.falls += run.falls;
        finished += run.finished ? 1 : 0;
    }
    std::printf("delay %.2f error %.0f rush %.1f: score %d, gates %d, %.0f s, falls %d, finished %d of 100\n",
                static_cast<double>(delay), static_cast<double>(error), static_cast<double>(rush), sum.score / 100,
                sum.passed / 100, static_cast<double>(sum.seconds / 100.0F), sum.falls, finished);
    sum.score /= 100;
    sum.passed /= 100;
    sum.finished = finished > 50;
    sum.seconds /= 100.0F;
    return sum;
}

}  // namespace

int main()
{
    // A perfect one always arrives: every course can be done.
    for (std::uint32_t seed = 1; seed <= 300; ++seed) {
        const Run run = play(seed, 0.05F, 0.0F, 0.0F);
        CHECK(run.finished && run.passed >= CourseGates - 1);
        CHECK(run.seconds > 45.0F && run.seconds < 110.0F);
    }
    const Run good   = mean(0.12F, 14.0F, 0.0F);
    const Run normal = mean(0.18F, 26.0F, 0.0F);
    const Run poor   = mean(0.25F, 45.0F, 0.0F);
    const Run rushed = mean(0.18F, 26.0F, 1.0F);
    CHECK(good.score > normal.score && normal.score > poor.score && poor.passed >= 5);
    CHECK(rushed.seconds < 100.0F);

    // Nobody plays: straight down it ends soon.
    Rules still;
    still.start(11);
    for (int step = 0; step < 60 * 60 && !still.over(); ++step) {
        still.step(0.0F, 0.0F, Step);
    }
    CHECK(still.over());
    // Pushed against the edge and braking, it still ends.
    Rules edge;
    edge.start(12);
    int steps = 0;
    for (; steps < 60 * 160 && !edge.over(); ++steps) {
        edge.step(1.0F, -1.0F, Step);
    }
    CHECK(edge.over());
    return finish();
}
