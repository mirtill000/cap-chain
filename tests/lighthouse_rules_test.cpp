/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <algorithm>
#include <apps/app_lighthouse/lighthouse_rules.h>
#include <cmath>
#include <cstdio>

using namespace lighthouse;

namespace {

constexpr float Step = 1.0F / 60.0F;

struct Result {
    int saved     = 0;
    int score     = 0;
    float seconds = 0.0F;
};

// Turns to the boat nearest to the rocks, at some degrees per second, choosing a new one only after some time.
Result play(std::uint32_t seed, float pace, float delay, bool change_beam)
{
    Rules rules;
    rules.start(seed);
    Result result;
    float angle  = 0.0F;
    float waited = 0.0F;
    int target   = -1;
    int wrecks   = 0;
    while (!rules.over()) {
        const auto& boats = rules.boats();
        if (target < 0 || boats[static_cast<std::size_t>(target)].state != BoatState::Coming) {
            waited += Step;
            target = -1;
            if (waited >= delay) {
                float nearest = 1000.0F;
                for (std::size_t index = 0; index < boats.size(); ++index) {
                    if (boats[index].state == BoatState::Coming && boats[index].distance < nearest) {
                        nearest = boats[index].distance;
                        target  = static_cast<int>(index);
                    }
                }
                waited = 0.0F;
            }
        }
        if (target >= 0) {
            const Boat& boat = boats[static_cast<std::size_t>(target)];
            angle += std::clamp(boat.angle - angle, -pace * Step, pace * Step);
            if (change_beam && rules.wide() != (boat.distance < Wide.reach - 5.0F)) {
                rules.toggleBeam();
            }
        }
        const int score   = rules.score();
        const auto events = rules.step(angle, Step);
        result.seconds += Step;
        CHECK((rules.score() > score) == ((events & Saved) != 0));
        for (const auto& boat : rules.boats()) {
            wrecks += boat.state == BoatState::Sinking && boat.seconds == 0.0F ? 1 : 0;
            if (boat.state == BoatState::Coming) {
                CHECK(std::abs(boat.angle) <= SeaDegrees);
                CHECK(boat.distance > RocksRadius);
                CHECK(!boat.lit || boat.distance <= rules.beam().reach);
            }
        }
        CHECK(result.seconds < GameSeconds + 1.0F);
    }
    CHECK(rules.lives() == std::max(0, Lives - wrecks));
    CHECK(rules.lives() == 0 || rules.secondsLeft() == 0.0F);
    result.saved = rules.saved();
    result.score = rules.score();
    return result;
}

void average(const char* name, float pace, float delay, bool beam, float least, float most)
{
    float seconds = 0.0F;
    float saved   = 0.0F;
    float score   = 0.0F;
    for (std::uint32_t seed = 1; seed <= 200; ++seed) {
        const auto result = play(seed * 7919U, pace, delay, beam);
        seconds += result.seconds / 200.0F;
        saved += static_cast<float>(result.saved) / 200.0F;
        score += static_cast<float>(result.score) / 200.0F;
    }
    std::printf("%s: %.0f s, %.1f boats, %.0f points\n", name, seconds, saved, score);
    CHECK(seconds >= least && seconds <= most);
}

void theBeams()
{
    // Narrow reaches the farthest boats, wide does not.
    for (const bool wide : {false, true}) {
        Rules rules;
        rules.start(5);
        if (wide) {
            rules.toggleBeam();
        }
        float saved_at = 0.0F;
        for (int step = 0; step < 60 * 60 && saved_at == 0.0F; ++step) {
            const Boat first = rules.boats()[0];
            if ((rules.step(first.angle, Step) & Saved) != 0) {
                saved_at = first.distance;
            }
        }
        CHECK(wide ? saved_at > RocksRadius && saved_at < Wide.reach : saved_at > Wide.reach);
    }
}

void sameSeedSameGame()
{
    const auto first  = play(42, 120.0F, 0.3F, true);
    const auto second = play(42, 120.0F, 0.3F, true);
    CHECK(first.score == second.score && first.seconds == second.seconds);
}

}  // namespace

int main()
{
    theBeams();
    sameSeedSameGame();
    average("nobody plays", 0.0F, 0.3F, false, 5.0F, 45.0F);
    average("slow", 60.0F, 0.9F, false, 50.0F, 112.0F);
    average("normal", 110.0F, 0.6F, false, 85.0F, 119.0F);
    average("good", 200.0F, 0.25F, true, 110.0F, 121.0F);
    return finish();
}
