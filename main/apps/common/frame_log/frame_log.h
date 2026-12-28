/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace frame_log {

struct Game {
    std::string name;
    int framesPerSecond = 0;
    int slowestMs       = 0;
};

inline constexpr std::size_t MaximumGames = 5;

// The last games played since the start, the newest first. For Check-up.
inline std::vector<Game>& games()
{
    static std::vector<Game> list;
    return list;
}

// Too short a game tells nothing.
inline void add(const char* name, std::uint32_t frames, std::uint32_t milliseconds, std::uint32_t slowest)
{
    if (milliseconds < 3000) {
        return;
    }
    auto& list = games();
    list.erase(std::remove_if(list.begin(), list.end(), [name](const Game& game) { return game.name == name; }),
               list.end());
    list.insert(list.begin(), {name, static_cast<int>(frames * 1000U / milliseconds), static_cast<int>(slowest)});
    if (list.size() > MaximumGames) {
        list.pop_back();
    }
}

}  // namespace frame_log
