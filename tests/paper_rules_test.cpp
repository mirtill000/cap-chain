/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <algorithm>
#include <apps/app_paper_pilot/paper_rules.h>
#include <cmath>

using namespace paper_pilot;

namespace {

constexpr float Step = 1.0F / 60.0F;

enum class Style { Still, Steady, Clever, Diving, Up };

float play(std::uint32_t seed, Style style, float flick, float& seconds)
{
    Rules rules;
    rules.start(seed);
    CHECK(rules.phase() == Phase::Ready);
    seconds = 0.0F;
    while (rules.phase() != Phase::Over && seconds < 250.0F) {
        const auto& plane = rules.plane();
        float wanted      = 11.0F;
        if (style == Style::Clever) {
            // Slow where the air goes up, fast where it goes down.
            const float air = rules.lift(rules.x() + 4.0F, rules.height());
            wanted          = air > 0.5F ? 8.3F : (air < -0.5F ? 14.0F : 10.0F);
        }
        float nose = std::clamp((plane.speed - wanted) * 0.2F - 0.12F, -1.0F, 1.0F);
        if (style == Style::Still) {
            nose = 0.0F;
        } else if (style == Style::Diving) {
            nose = -1.0F;
        } else if (style == Style::Up) {
            nose = 1.0F;
        }
        const auto events = rules.step(nose, flick, Step);
        seconds += Step;
        CHECK(rules.height() >= rules.ground(rules.x()) - 0.01F || rules.phase() != Phase::Flying);
        CHECK(rules.height() < HighestThermal + 25.0F);
        CHECK(events == NoEvent || rules.phase() != Phase::Ready);
    }
    CHECK(rules.phase() == Phase::Over);
    return static_cast<float>(rules.score());
}

float average(const char* name, Style style, float flick = 600.0F)
{
    float score         = 0.0F;
    float time          = 0.0F;
    float best          = 0.0F;
    constexpr int Games = 200;
    for (int game = 1; game <= Games; ++game) {
        float seconds    = 0.0F;
        const float last = play(static_cast<std::uint32_t>(game) * 7919U, style, flick, seconds);
        score += last / Games;
        time += seconds / Games;
        best = std::max(best, last);
    }
    std::printf("%s: %.0f m, best %.0f m, %.0f s\n", name, score, best, time);
    return score;
}

}  // namespace

int main()
{
    const float still  = average("still", Style::Still);
    const float steady = average("steady", Style::Steady);
    const float clever = average("clever", Style::Clever);
    const float diving = average("diving", Style::Diving);
    const float up     = average("nose up", Style::Up);
    const float weak   = average("clever, weak throw", Style::Clever, 300.0F);
    CHECK(clever > steady * 1.2F && steady > diving * 3.0F && steady > up);
    CHECK(clever > still * 1.5F);
    CHECK(weak > clever * 0.5F);
    CHECK(clever > 600.0F && clever < 2200.0F);
    return finish();
}
