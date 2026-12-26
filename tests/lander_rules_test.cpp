/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <algorithm>
#include <apps/app_moon_lander/lander_rules.h>
#include <array>
#include <cmath>
#include <cstdio>

using namespace moon_lander;

namespace {

constexpr float Step = 1.0F / 60.0F;

struct Player {
    // Seconds between two decisions.
    float reaction = 0.15F;
    // The pad it prefers.
    int times  = 1;
    bool still = false;
    bool burns = false;
};

struct Result {
    float score    = 0.0F;
    float landings = 0.0F;
    float seconds  = 0.0F;
    std::array<float, 4> faults{};
    int shortest = 99;
};

Result play(std::uint32_t seed, const Player& player)
{
    Rules rules;
    rules.start(seed);
    Result result;
    float tilt  = 0.0F;
    bool engine = false;
    float wait  = 0.0F;
    while (rules.phase() != Phase::Over) {
        wait -= Step;
        if (wait <= 0.0F) {
            wait           = player.reaction;
            const Pad* pad = &rules.pads()[0];
            for (const auto& other : rules.pads()) {
                pad = other.times == player.times ? &other : pad;
            }
            const float away   = pad->x + pad->width / 2.0F - rules.x();
            const float height = pad->y - rules.y() - FootY;
            // Above the pad first, then down.
            const float across = std::clamp(away * 0.45F, -26.0F, 26.0F);
            const bool low     = std::abs(away) < pad->width * 0.35F;
            const float down   = low ? std::clamp(height * 0.35F, 9.0F, 34.0F) : (height > 60.0F ? 9.0F : -6.0F);
            tilt               = std::clamp((across - rules.speedX()) * 0.05F, -0.6F, 0.6F);
            if (low && height < 22.0F) {
                tilt = std::clamp(-rules.speedX() * 0.03F, -0.15F, 0.15F);
            }
            engine = rules.speedY() > down || (std::abs(tilt) > 0.3F && rules.speedY() > -8.0F);
        }
        const int score   = rules.score();
        const auto events = rules.step(player.still ? 0.0F : tilt, player.still ? player.burns : engine, Step);
        result.seconds += Step;
        CHECK((rules.score() != score) == ((events & Touchdown) != 0));
        CHECK(rules.fuel() >= 0.0F && rules.fuel() <= 1.0F);
        CHECK(rules.x() >= 0.0F && rules.x() <= WorldWidth && rules.y() > 0.0F && rules.y() < WorldHeight);
        if ((events & Crash) != 0) {
            result.faults[static_cast<std::size_t>(rules.fault())] += 1.0F;
        }
        CHECK(result.seconds < 300.0F);
        if (result.seconds > 400.0F) {
            break;
        }
    }
    result.score    = static_cast<float>(rules.score());
    result.landings = static_cast<float>(rules.landings());
    return result;
}

Result average(const char* name, const Player& player)
{
    Result all;
    constexpr int Games = 100;
    for (int game = 1; game <= Games; ++game) {
        const auto result = play(static_cast<std::uint32_t>(game) * 7919U, player);
        all.score += result.score / Games;
        all.landings += result.landings / Games;
        all.seconds += result.seconds / Games;
        for (std::size_t index = 0; index < all.faults.size(); ++index) {
            all.faults[index] += result.faults[index] / Games;
        }
    }
    std::printf("%s: %.0f points, %.1f landings, %.1f fast %.1f tilted %.1f no pad, %.0f s\n", name, all.score,
                all.landings, all.faults[1], all.faults[2], all.faults[3], all.seconds);
    return all;
}

void theGround()
{
    for (std::uint32_t seed = 1; seed <= 500; ++seed) {
        Rules rules;
        rules.start(seed * 31U);
        int times = 0;
        for (const auto& pad : rules.pads()) {
            times += pad.times;
            CHECK(pad.x > 0.0F && pad.x + pad.width < WorldWidth);
            CHECK(pad.width >= FootX * 2.0F + 6.0F);
            CHECK_NEAR(rules.ground(pad.x + 0.1F), pad.y, 0.01);
            CHECK_NEAR(rules.ground(pad.x + pad.width - 0.1F), pad.y, 0.01);
        }
        CHECK(times == 6);
        for (std::size_t index = 0; index < Rules::PointCount; ++index) {
            CHECK(rules.groundPoint(index) >= 100.0F && rules.groundPoint(index) < WorldHeight);
        }
    }
}

}  // namespace

int main()
{
    theGround();
    const auto falling = average("falling", {0.15F, 1, true, false});
    const auto burning = average("burning", {0.15F, 1, true, true});
    const auto easy    = average("wide pad", {0.15F, 1, false, false});
    const auto brave   = average("narrow pad", {0.15F, 3, false, false});
    const auto slow    = average("slow", {0.5F, 1, false, false});
    CHECK(falling.score < 100.0F && burning.score < 100.0F);
    CHECK(easy.landings > 4.0F && easy.landings > slow.landings);
    CHECK(brave.score > easy.score);
    return finish();
}
