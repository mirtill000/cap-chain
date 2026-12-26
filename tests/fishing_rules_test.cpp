/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <apps/app_gone_fishing/fishing_rules.h>
#include <array>
#include <cmath>
#include <cstdio>

using namespace gone_fishing;

namespace {

constexpr float Step = 1.0F / 60.0F;

struct Player {
    float flick    = 500.0F;
    float reaction = 0.35F;
    // Stops to reel when the fish pulls, after the reaction.
    bool careful = true;
    bool reels   = true;
};

struct Result {
    float score  = 0.0F;
    float caught = 0.0F;
    std::array<float, 4> lost{};
    float seconds = 0.0F;
};

std::array<int, AllFish.size()> seen{};

Result play(std::uint32_t seed, const Player& player)
{
    Rules rules;
    rules.start(seed);
    Result result;
    float since = 0.0F;
    while (rules.phase() != Phase::Over) {
        Input input;
        if (rules.phase() == Phase::Ready && rules.phaseSeconds() > 0.8F) {
            input.flick = player.flick;
        } else if (rules.phase() == Phase::Bite && rules.phaseSeconds() > player.reaction) {
            input.flick = player.flick;
        } else if (rules.phase() == Phase::Reeling) {
            since      = rules.pulling() ? since + Step : 0.0F;
            input.reel = player.reels && (!player.careful || since < player.reaction);
        }
        const int score   = rules.score();
        const auto events = rules.step(input, Step);
        result.seconds += Step;
        CHECK(rules.tension() >= 0.0F && rules.tension() <= 1.0F);
        CHECK(rules.distance() >= 0.0F && rules.distance() <= LongestLine + 0.1F);
        CHECK((rules.score() != score) == ((events & Landed) != 0));
        if ((events & Landed) != 0) {
            const auto& fish = AllFish[rules.fish()];
            CHECK(rules.size() >= fish.smallest && rules.size() <= fish.largest);
            ++seen[rules.fish()];
        }
        if ((events & Escaped) != 0) {
            result.lost[static_cast<std::size_t>(rules.loss())] += 1.0F;
        }
        CHECK(result.seconds < 260.0F);
        if (result.seconds > 300.0F) {
            break;
        }
    }
    result.score  = static_cast<float>(rules.score());
    result.caught = static_cast<float>(rules.caught());
    return result;
}

Result average(const char* name, const Player& player)
{
    Result all;
    constexpr int Games = 200;
    seen                = {};
    for (int game = 1; game <= Games; ++game) {
        const auto result = play(static_cast<std::uint32_t>(game) * 7919U, player);
        all.score += result.score / Games;
        all.caught += result.caught / Games;
        all.seconds += result.seconds / Games;
        for (std::size_t index = 0; index < all.lost.size(); ++index) {
            all.lost[index] += result.lost[index] / Games;
        }
    }
    std::printf("%s: %.0f points, %.1f caught, lost %.1f early %.1f late %.1f broken %.1f away, %.0f s, fish", name,
                all.score, all.caught, all.lost[0], all.lost[1], all.lost[2], all.lost[3], all.seconds);
    for (const int count : seen) {
        std::printf(" %d", count);
    }
    std::printf("\n");
    return all;
}

void theAlbum()
{
    Album album;
    CHECK(album.count() == 0);
    CHECK(album.add(2, 30));
    CHECK(!album.add(2, 30) && !album.add(2, 20) && album.add(2, 34));
    CHECK(album.add(7, 140) && !album.add(8, 10));
    const auto same = Album::parse(album.serialize());
    CHECK(same.count() == 2 && same.size(2) == 34 && same.size(7) == 140 && same.size(0) == 0);
    CHECK(Album::parse("").count() == 0);
    CHECK(Album::parse("-3 9999999999999 x 30").count() == 1);
    CHECK(Album::parse("10 20 30 40 50 60 70 100 10 10 10").count() == 8);
}

}  // namespace

int main()
{
    theAlbum();
    const auto idle    = average("idle", {500.0F, 9.0F, true, true});
    const auto near    = average("near", {300.0F, 0.35F, true, true});
    const auto middle  = average("middle", {550.0F, 0.35F, true, true});
    const auto far     = average("far", {900.0F, 0.35F, true, true});
    const auto slow    = average("far, slow", {900.0F, 0.65F, true, true});
    const auto forcing = average("far, forcing", {900.0F, 0.35F, false, true});
    const auto letting = average("never reels", {900.0F, 0.35F, true, false});
    CHECK(idle.score == 0.0F && letting.score == 0.0F);
    CHECK(far.score > middle.score && middle.score > near.score);
    CHECK(near.caught > far.caught);
    CHECK(far.score > slow.score && far.score > forcing.score * 2.0F);
    return finish();
}
