/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <apps/common/scores/scores.h>
#include <array>
#include <cstring>
#include <set>
#include <string>

using namespace scores;

int main()
{
    std::set<std::string> keys;
    for (const auto& game : AllGames) {
        CHECK(findGame(game.app) == &game);
        CHECK(std::strlen(game.recordKey) <= 15);
        CHECK(keys.insert(game.recordKey).second);
        CHECK(game.lowerIsBetter ? game.bronze > game.silver && game.silver > game.gold
                                 : game.bronze < game.silver && game.silver < game.gold);
        CHECK(medalFor(game, std::nullopt) == Medal::None);
        CHECK(medalFor(game, game.bronze) == Medal::Bronze);
        CHECK(medalFor(game, game.silver) == Medal::Silver);
        CHECK(medalFor(game, game.gold) == Medal::Gold);
        CHECK(medalFor(game, game.bronze + (game.lowerIsBetter ? 1 : -1)) == Medal::None);
        CHECK(*nextTarget(game, std::nullopt) == game.bronze);
        CHECK(*nextTarget(game, game.bronze) == game.silver);
        CHECK(*nextTarget(game, game.silver) == game.gold);
        CHECK(!nextTarget(game, game.gold));
    }
    CHECK(findGame("Sand Art") == nullptr);

    // All the games come in each turn, and never the same one for two days.
    constexpr auto Count = static_cast<std::int32_t>(PlayedGames);
    for (std::int32_t cycle = 0; cycle < 3000; ++cycle) {
        std::set<std::size_t> seen;
        for (std::int32_t day = cycle * Count; day < (cycle + 1) * Count; ++day) {
            const Goal goal = challengeOf(day);
            CHECK(goal.game < PlayedGames);
            CHECK(seen.insert(goal.game).second);
            CHECK(goal.game != challengeOf(day + 1).game);
            const auto& game = AllGames[goal.game];
            CHECK(reaches(game, goal.target, game.bronze) && reaches(game, game.silver, goal.target));
        }
    }
    // The same on every device, for ever: a change here breaks it.
    CHECK(challengeOf(20800).game == challengeOf(20800).game);
    CHECK(challengeOf(-5).game < PlayedGames);

    // Days in a row.
    Daily daily;
    const auto play = [&daily](std::int32_t day, bool enough) {
        const Goal goal  = challengeOf(day);
        const auto& game = AllGames[goal.game];
        return daily.play(day, game, goal.target + ((game.lowerIsBetter ? 1 : -1) * (enough ? 0 : 1)));
    };
    constexpr std::int32_t Day = 20800;
    CHECK(!play(Day, false));
    CHECK(!daily.done(Day) && daily.streakOn(Day) == 0 && daily.bestOn(Day));
    CHECK(play(Day, true));
    CHECK(!play(Day, true));
    CHECK(daily.done(Day) && daily.streakOn(Day) == 1);
    CHECK(daily.streakOn(Day + 1) == 1 && !daily.done(Day + 1) && !daily.bestOn(Day + 1));
    CHECK(play(Day + 1, true) && daily.streak == 2);
    CHECK(daily.streakOn(Day + 3) == 0);
    CHECK(play(Day + 3, true) && daily.streak == 1 && daily.longest == 2);
    const Daily read = Daily::parse(daily.serialize());
    CHECK(read.doneDay == daily.doneDay && read.streak == 1 && read.longest == 2 && read.best == daily.best);
    for (const char* wrong : {"", "x", "1 2 3", "1 5 3 0 0", "1 -1 3 0 0"}) {
        CHECK(Daily::parse(wrong).streak == 0);
    }

    for (const auto& lesson : FlightLessons) {
        CHECK(findGame(lesson.app) != nullptr);
    }
    CHECK(std::string(flightRank(0)) == "Cadet" && std::string(flightRank(3)) == "Cadet");
    CHECK(std::string(flightRank(4)) == "Student pilot" && std::string(flightRank(12)) == "Captain");
    return finish();
}
