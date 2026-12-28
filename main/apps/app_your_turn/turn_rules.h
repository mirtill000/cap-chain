/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

// Who goes first, who plays with whom and whose turn it is.
namespace your_turn {

inline constexpr int MinimumPlayers = 2;
inline constexpr int MaximumPlayers = 8;
inline constexpr int MinimumTeams   = 2;
inline constexpr int MaximumTeams   = 4;
// Seconds for a turn. 0 is without a limit.
inline constexpr std::array<int, 9> Limits = {0, 15, 30, 45, 60, 90, 120, 180, 300};

struct Options {
    int players = 4;
    int teams   = 2;
    // Index of Limits.
    int limit = 4;

    bool operator==(const Options& other) const
    {
        return players == other.players && teams == other.teams && limit == other.limit;
    }
};

std::string serialize(const Options& options);
// The usual ones when the text is damaged.
Options parse(std::string_view text);

// Never less than two, nor more than the players: the teams go down with them.
void changePlayers(Options& options, int change);
void changeTeams(Options& options, int change);
void changeLimit(Options& options, int change);
std::string limitName(int seconds);

// From 0 to the limit, not included, all equally likely.
using Random = std::function<std::uint32_t(std::uint32_t limit)>;

// The players of each team, from 0. The sizes differ by one at most.
std::vector<std::vector<int>> makeTeams(int players, int teams, const Random& random);

// A light that runs around the players, slows down and stops on one.
class Draw {
public:
    static constexpr std::uint32_t Milliseconds = 2600;

    // Everybody is equally likely, wherever the light is.
    void start(int players, std::uint32_t now, const Random& random);
    // The player under the light.
    int player(std::uint32_t now) const;
    bool running(std::uint32_t now) const
    {
        return _steps > 0 && now - _from < Milliseconds;
    }
    // Forgets who came out.
    void reset()
    {
        *this = Draw{};
    }

private:
    int _players        = 1;
    int _first          = 0;
    int _steps          = 0;
    std::uint32_t _from = 0;
};

// The time of each turn, and what each player has used.
class TurnClock {
public:
    void start(int players, int limit);
    // The time while the alarm rings, or another long wait, does not count.
    static constexpr std::uint32_t LongestStep = 1000;
    void tick(std::uint32_t milliseconds);
    void next();
    // After a wrong press: gives back the time of the turn before too. False at the first turn.
    bool back();
    void togglePause()
    {
        _paused = !_paused;
    }

    bool paused() const
    {
        return _paused;
    }
    int players() const
    {
        return static_cast<int>(_totals.size());
    }
    int player() const
    {
        return _player;
    }
    int limit() const
    {
        return _limit;
    }
    // Of this turn.
    std::uint32_t elapsed() const
    {
        return _elapsed;
    }
    std::uint32_t left() const;
    bool over() const
    {
        return _limit > 0 && left() == 0;
    }
    // With this turn.
    std::uint32_t total(int player) const
    {
        return _totals[static_cast<std::size_t>(player)];
    }

private:
    std::vector<std::uint32_t> _totals;
    int _limit             = 0;
    int _player            = 0;
    std::uint32_t _elapsed = 0;
    std::uint32_t _before  = 0;
    bool _can_go_back      = false;
    bool _paused           = false;
};

}  // namespace your_turn
