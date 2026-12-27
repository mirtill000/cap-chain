/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <apps/app_beat_tap/beat_rules.h>
#include <cmath>
#include <cstdio>

using namespace beat_tap;

namespace {

constexpr float Step = 0.01F;

struct Player {
    const char* name;
    // Largest error in seconds, and how often a note is forgotten.
    float error;
    float forgets;
    bool plays = true;
};

void play(const Player& player)
{
    constexpr int Games = 200;
    double score        = 0.0;
    double seconds      = 0.0;
    double notes        = 0.0;
    for (std::uint32_t seed = 1; seed <= Games; ++seed) {
        Rules rules;
        rules.start(seed);
        motion_game::Random random(seed + 1000);
        std::vector<float> presses;
        for (const auto& note : rules.notes()) {
            presses.push_back(random.part() < player.forgets ? -1.0F
                                                             : note.time + random.between(-player.error, player.error));
        }
        std::size_t next = 0;
        for (int step = 0; !rules.over(); ++step) {
            CHECK(step < 12000);
            while (player.plays && next < presses.size() && rules.time() >= presses[next]) {
                if (presses[next] >= 0.0F) {
                    rules.press(rules.notes()[next].lane);
                }
                ++next;
            }
            rules.step(Step);
            CHECK(rules.life() >= 0 && rules.life() <= FullLife);
            CHECK(rules.score() >= 0 && rules.score() <= BestScore);
        }
        score += rules.score();
        seconds += static_cast<double>(rules.time());
        notes += static_cast<double>(rules.notes().size());
    }
    std::printf("%s: %.0f points, %.0f s, %.0f notes\n", player.name, score / Games, seconds / Games, notes / Games);
}

void checkSongs()
{
    for (std::uint32_t seed = 1; seed <= 500; ++seed) {
        Rules rules;
        rules.start(seed);
        int same = 0;
        for (std::size_t index = 1; index < rules.notes().size(); ++index) {
            const auto& note = rules.notes()[index];
            const auto& last = rules.notes()[index - 1];
            // Never two together, and never one button for long.
            CHECK(note.time - last.time > 2.0F * GoodSeconds);
            CHECK(note.lane < Lanes);
            same = note.lane == last.lane ? same + 1 : 0;
            CHECK(same < 4);
        }
        CHECK(rules.notes().front().time >= LeadSeconds - 0.01F);
    }
}

void checkPress()
{
    Rules rules;
    rules.start(3);
    const Note first = rules.notes().front();
    while (rules.time() < first.time - 0.005F) {
        rules.step(Step);
    }
    CHECK(rules.press((first.lane + 1) % Lanes) == nullptr);
    CHECK(rules.life() < FullLife);
    const Note* note = rules.press(first.lane);
    CHECK(note != nullptr && note->mark == Mark::Perfect && rules.combo() == 1);
    // Only once.
    CHECK(rules.press(first.lane) == nullptr && rules.combo() == 0);
}

}  // namespace

int main()
{
    checkSongs();
    checkPress();
    play({"nobody", 0.0F, 0.0F, false});
    play({"beginner", 0.16F, 0.12F});
    play({"normal", 0.10F, 0.04F});
    play({"good", 0.07F, 0.01F});
    play({"perfect", 0.03F, 0.0F});
    return finish();
}
