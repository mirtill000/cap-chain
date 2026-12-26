/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <algorithm>
#include <apps/app_final_approach/approach_rules.h>
#include <array>
#include <cmath>

using namespace final_approach;

namespace {

constexpr float Step = 1.0F / 60.0F;

struct Player {
    float reaction = 0.15F;
    bool flares    = true;
    bool still     = false;
};

struct Result {
    float score   = 0.0F;
    float seconds = 0.0F;
    std::array<int, 6> outcomes{};
};

Outcome play(std::uint32_t seed, const Player& player, float& score, float& seconds)
{
    Rules rules;
    rules.start(seed);
    Input input;
    float wait = 0.0F;
    seconds    = 0.0F;
    while (rules.phase() != Phase::Over && seconds < 200.0F) {
        input.moveFlaps   = false;
        input.powerChange = 0;
        wait -= Step;
        const auto& plane = rules.plane();
        if (!player.still && wait <= 0.0F && rules.phase() == Phase::Flying) {
            wait = player.reaction;
            // Fly to a line that ends in the middle of the runway.
            const float turned = plane.heading > 180.0F ? plane.heading - 360.0F : plane.heading;
            const float drift  = plane.speed * std::sin(turned / 57.3F) + rules.air().x;
            const float across = std::clamp(-plane.x * 0.12F, -8.0F, 8.0F);
            input.roll         = std::clamp((across - drift) * 0.11F, -0.7F, 0.7F);
            const float wanted = std::max(0.0F, (AimY - plane.y) * std::tan(GlideDegrees / 57.3F));
            float climb        = -1.9F + std::clamp((wanted - plane.height) * 0.25F, -2.5F, 2.5F);
            if (player.flares && plane.height < 7.0F) {
                climb = -0.7F;
            }
            input.noseUp = std::clamp((climb / plane.speed * 57.3F) / 13.0F, -1.0F, 1.0F);
            if (!rules.flaps() && plane.y > -1200.0F) {
                input.moveFlaps = true;
            }
            const int power   = plane.speed < 23.0F ? 4 : (plane.speed > 26.0F ? 1 : 3);
            input.powerChange = std::clamp(power - rules.power(), -1, 1);
        }
        rules.step(input, Step);
        seconds += Step;
        CHECK(plane.height >= 0.0F && plane.speed >= 0.0F);
        CHECK(rules.power() >= 0 && rules.power() <= PowerLevels);
    }
    CHECK(rules.phase() == Phase::Over && rules.outcome() != Outcome::None);
    CHECK((rules.score() > 0) == (rules.outcome() == Outcome::Landed));
    CHECK(rules.score() <= 120);
    score = static_cast<float>(rules.score());
    return rules.outcome();
}

Result average(const char* name, const Player& player)
{
    Result all;
    constexpr int Games = 300;
    for (int game = 1; game <= Games; ++game) {
        float score   = 0.0F;
        float seconds = 0.0F;
        ++all.outcomes[static_cast<std::size_t>(
            play(static_cast<std::uint32_t>(game) * 7919U, player, score, seconds))];
        all.score += score / Games;
        all.seconds += seconds / Games;
    }
    std::printf("%s: %.0f points, %.0f s, landed %d, hard %d, wing %d, off %d, missed %d\n", name, all.score,
                all.seconds, all.outcomes[1], all.outcomes[2], all.outcomes[3], all.outcomes[4], all.outcomes[5]);
    return all;
}

}  // namespace

int main()
{
    const auto good  = average("good", {0.15F, true, false});
    const auto slow  = average("slow", {0.6F, true, false});
    const auto flat  = average("no flare", {0.15F, false, false});
    const auto still = average("hands off", {0.15F, false, true});
    CHECK(good.outcomes[1] > 285 && slow.outcomes[1] > 180);
    CHECK(good.score > flat.score + 10.0F);
    CHECK(still.score == 0.0F);
    CHECK(good.seconds > 45.0F && good.seconds < 80.0F);
    return finish();
}
