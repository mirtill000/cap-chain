/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "scores.h"

#include <algorithm>
#include <cstdio>
#include <utility>

namespace scores {

namespace {

std::uint32_t mix(std::uint32_t value)
{
    value ^= value >> 16U;
    value *= 0x7FEB352DU;
    value ^= value >> 15U;
    value *= 0x846CA68BU;
    return value ^ value >> 16U;
}

using Order = std::array<std::uint8_t, PlayedGames>;

Order shuffled(std::int32_t cycle)
{
    Order order{};
    for (std::size_t index = 0; index < order.size(); ++index) {
        order[index] = static_cast<std::uint8_t>(index);
    }
    for (std::size_t index = order.size() - 1; index > 0; --index) {
        const auto seed = mix(static_cast<std::uint32_t>(cycle) * 977U + static_cast<std::uint32_t>(index) * 31U + 7U);
        std::swap(order[index], order[seed % (index + 1)]);
    }
    return order;
}

}  // namespace

const GameScore* findGame(std::string_view app)
{
    const auto game =
        std::find_if(AllGames.begin(), AllGames.end(), [app](const auto& other) { return other.app == app; });
    return game == AllGames.end() ? nullptr : &*game;
}

bool reaches(const GameScore& game, int score, int target)
{
    return game.lowerIsBetter ? score <= target : score >= target;
}

Medal medalFor(const GameScore& game, std::optional<int> best)
{
    if (!best || !reaches(game, *best, game.bronze)) {
        return Medal::None;
    }
    if (reaches(game, *best, game.gold)) {
        return Medal::Gold;
    }
    return reaches(game, *best, game.silver) ? Medal::Silver : Medal::Bronze;
}

std::optional<int> nextTarget(const GameScore& game, std::optional<int> best)
{
    switch (medalFor(game, best)) {
        case Medal::None:
            return game.bronze;
        case Medal::Bronze:
            return game.silver;
        case Medal::Silver:
            return game.gold;
        default:
            return std::nullopt;
    }
}

const char* nameOf(Medal medal)
{
    switch (medal) {
        case Medal::Bronze:
            return "Bronze";
        case Medal::Silver:
            return "Silver";
        case Medal::Gold:
            return "Gold";
        default:
            return "No medal";
    }
}

std::string scoreText(const GameScore& game, int score)
{
    return std::to_string(score) + game.unit;
}

std::string goalText(const GameScore& game, int target)
{
    return (game.lowerIsBetter ? "Stay under " : "Reach ") + scoreText(game, target);
}

Goal challengeOf(std::int32_t day)
{
    constexpr auto Count      = static_cast<std::int32_t>(PlayedGames);
    const std::int32_t cycle  = day >= 0 ? day / Count : (day - Count + 1) / Count;
    const std::int32_t inside = day - cycle * Count;
    Order order               = shuffled(cycle);
    // Not the same game for two days.
    if (order.front() == shuffled(cycle - 1).back()) {
        std::swap(order[0], order[1]);
    }
    // The last one moves only with a table of two games.
    Goal goal;
    goal.game        = order[static_cast<std::size_t>(inside)];
    const auto& game = AllGames[goal.game];
    // Three easy days, three harder ones and one for the brave.
    const std::int32_t weekday = ((day % 7) + 7) % 7;
    goal.target = weekday < 3 ? game.bronze : (weekday < 6 ? (game.bronze + game.silver) / 2 : game.silver);
    return goal;
}

bool Daily::play(std::int32_t today, const GameScore& game, int score)
{
    if (playedDay != today || !best || (game.lowerIsBetter ? score < *best : score > *best)) {
        best = score;
    }
    playedDay = today;
    if (done(today) || !reaches(game, score, challengeOf(today).target)) {
        return false;
    }
    streak  = streakOn(today) + 1;
    longest = std::max(longest, streak);
    doneDay = today;
    return true;
}

std::string Daily::serialize() const
{
    return std::to_string(doneDay) + " " + std::to_string(streak) + " " + std::to_string(longest) + " " +
           std::to_string(playedDay) + " " + std::to_string(best.value_or(-1));
}

Daily Daily::parse(const std::string& text)
{
    int done    = 0;
    int row     = 0;
    int most    = 0;
    int played  = 0;
    int highest = -1;
    Daily daily;
    if (std::sscanf(text.c_str(), "%d %d %d %d %d", &done, &row, &most, &played, &highest) != 5 || row < 0 ||
        most < row) {
        return daily;
    }
    daily.doneDay   = done;
    daily.streak    = row;
    daily.longest   = most;
    daily.playedDay = played;
    if (highest >= 0) {
        daily.best = highest;
    }
    return daily;
}

const char* flightRank(std::size_t passed)
{
    constexpr std::array<const char*, 4> Ranks = {"Cadet", "Student pilot", "Pilot", "Captain"};
    return Ranks[std::min(passed / 4, Ranks.size() - 1)];
}

}  // namespace scores
