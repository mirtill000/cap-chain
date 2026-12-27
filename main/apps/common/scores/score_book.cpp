/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "score_book.h"

#include <algorithm>
#include <apps/common/calendar/calendar.h>
#include <cstdlib>
#include <hal/hal.h>
#include <mooncake_log.h>

namespace {

constexpr char Tag[]       = "Scores";
constexpr char DailyKey[]  = "daily";
constexpr char StreakKey[] = "rec_daily";
constexpr char FlightKey[] = "flight_school";

void save(const char* key, const std::string& text)
{
    if (!GetHAL().saveAppText(key, text)) {
        mclog::tagWarn(Tag, "failed to save {}", key);
    }
}

}  // namespace

namespace scores {

std::optional<int> bestOf(const GameScore& game)
{
    const std::string saved = GetHAL().loadAppText(game.recordKey);
    return saved.empty() ? std::nullopt : std::optional<int>(std::atoi(saved.c_str()));
}

std::int32_t today()
{
    DateTime now;
    GetHAL().getDateTime(now);
    return common::daysSinceEpoch(now.year, now.month, now.day);
}

Daily loadDaily()
{
    return Daily::parse(GetHAL().loadAppText(DailyKey));
}

std::size_t loadFlightLessons()
{
    const int passed = std::atoi(GetHAL().loadAppText(FlightKey).c_str());
    return static_cast<std::size_t>(std::clamp(passed, 0, static_cast<int>(FlightLessons.size())));
}

std::string gameEnded(const char* app, int score)
{
    const GameScore* game = findGame(app);
    if (game == nullptr) {
        return {};
    }
    std::string news;
    const auto best  = bestOf(*game);
    const auto medal = medalFor(*game, score);
    if (medal > medalFor(*game, best)) {
        news = std::string(nameOf(medal)) + " medal!";
    }

    const std::int32_t day = today();
    const Goal goal        = challengeOf(day);
    if (&AllGames[goal.game] == game) {
        Daily daily = loadDaily();
        if (daily.play(day, *game, score)) {
            news = "Challenge done!";
            save(StreakKey, std::to_string(daily.longest));
        }
        save(DailyKey, daily.serialize());
    }

    const std::size_t passed = loadFlightLessons();
    if (passed < FlightLessons.size() && findGame(FlightLessons[passed].app) == game &&
        reaches(*game, score, FlightLessons[passed].target)) {
        save(FlightKey, std::to_string(passed + 1));
        news = (passed + 1) % 4 == 0 ? std::string(flightRank(passed + 1)) + "!" : "Lesson passed!";
    }
    return news;
}

}  // namespace scores
