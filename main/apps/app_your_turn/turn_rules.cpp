/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "turn_rules.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <numeric>
#include <utility>

namespace your_turn {

std::string serialize(const Options& options)
{
    return std::to_string(options.players) + " " + std::to_string(options.teams) + " " + std::to_string(options.limit);
}

Options parse(std::string_view text)
{
    Options options;
    const std::string line(text);
    if (std::sscanf(line.c_str(), "%3d %3d %3d", &options.players, &options.teams, &options.limit) != 3 ||
        options.players < MinimumPlayers || options.players > MaximumPlayers || options.teams < MinimumTeams ||
        options.teams > std::min(MaximumTeams, options.players) || options.limit < 0 ||
        options.limit >= static_cast<int>(Limits.size())) {
        return {};
    }
    return options;
}

void changePlayers(Options& options, int change)
{
    options.players = std::clamp(options.players + change, MinimumPlayers, MaximumPlayers);
    options.teams   = std::min(options.teams, options.players);
}

void changeTeams(Options& options, int change)
{
    options.teams = std::clamp(options.teams + change, MinimumTeams, std::min(MaximumTeams, options.players));
}

void changeLimit(Options& options, int change)
{
    options.limit = std::clamp(options.limit + change, 0, static_cast<int>(Limits.size()) - 1);
}

std::string limitName(int seconds)
{
    if (seconds == 0) {
        return "No limit";
    }
    if (seconds < 60) {
        return std::to_string(seconds) + " s";
    }
    return std::to_string(seconds / 60) + " min" + (seconds % 60 == 0 ? "" : " " + std::to_string(seconds % 60) + " s");
}

std::vector<std::vector<int>> makeTeams(int players, int teams, const Random& random)
{
    std::vector<int> order(static_cast<std::size_t>(players));
    std::iota(order.begin(), order.end(), 0);
    for (std::size_t last = order.size() - 1; last > 0; --last) {
        std::swap(order[last], order[random(static_cast<std::uint32_t>(last) + 1U)]);
    }
    std::vector<std::vector<int>> result(static_cast<std::size_t>(teams));
    for (std::size_t index = 0; index < order.size(); ++index) {
        result[index % result.size()].push_back(order[index]);
    }
    for (auto& team : result) {
        std::sort(team.begin(), team.end());
    }
    return result;
}

void Draw::start(int players, std::uint32_t now, const Random& random)
{
    constexpr int MinimumSteps = 22;
    _first                     = player(now) % players;
    _players                   = players;
    _steps                     = MinimumSteps + static_cast<int>(random(static_cast<std::uint32_t>(players)));
    _from                      = now;
}

int Draw::player(std::uint32_t now) const
{
    int done = _steps;
    if (running(now)) {
        const float left = 1.0F - static_cast<float>(now - _from) / static_cast<float>(Milliseconds);
        done             = std::min(_steps, static_cast<int>(static_cast<float>(_steps) * (1.0F - left * left * left)));
    }
    return (_first + done) % _players;
}

void TurnClock::start(int players, int limit)
{
    *this  = TurnClock{};
    _limit = limit;
    _totals.assign(static_cast<std::size_t>(players), 0);
}

void TurnClock::tick(std::uint32_t milliseconds)
{
    if (_paused) {
        return;
    }
    const std::uint32_t step = std::min(milliseconds, LongestStep);
    _elapsed += step;
    _totals[static_cast<std::size_t>(_player)] += step;
}

void TurnClock::next()
{
    _before      = _elapsed;
    _can_go_back = true;
    _elapsed     = 0;
    _paused      = false;
    _player      = (_player + 1) % players();
}

bool TurnClock::back()
{
    if (!_can_go_back) {
        return false;
    }
    // What was counted by mistake goes to the player before.
    _totals[static_cast<std::size_t>(_player)] -= _elapsed;
    _player = (_player + players() - 1) % players();
    _totals[static_cast<std::size_t>(_player)] += _elapsed;
    _elapsed += _before;
    _can_go_back = false;
    _paused      = false;
    return true;
}

std::uint32_t TurnClock::left() const
{
    const std::uint32_t limit = static_cast<std::uint32_t>(_limit) * 1000U;
    return _elapsed >= limit ? 0 : limit - _elapsed;
}

}  // namespace your_turn
