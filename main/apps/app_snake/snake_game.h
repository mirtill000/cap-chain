/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <apps/common/game/game.h>
#include <deque>

namespace snake {

inline constexpr game::Theme Theme = {
    .background = 0xCDEBC5,
    .surface    = 0xF3FBEF,
    .text       = 0x2F6B3A,
    .secondary  = 0x6A9A6C,
    .accent     = 0x7CC578,
};

inline constexpr int Columns = 13;
inline constexpr int Rows    = 12;

struct Cell {
    int x = 0;
    int y = 0;

    bool operator==(const Cell& other) const
    {
        return x == other.x && y == other.y;
    }
};

// PREV turns the snake to its left, NEXT to its right.
class SnakeGame : public game::Game {
public:
    void start() override;
    bool input(input::KeyEvent event) override;
    void step() override;
    void draw(lgfx::LGFX_Sprite& canvas, float progress) override;
    bool over() const override
    {
        return _over;
    }
    int score() const override
    {
        return _eaten;
    }

private:
    int moveSteps() const;
    void advance();
    void placeFood();
    bool occupied(const Cell& cell) const;

    // Head first.
    std::deque<Cell> _body;
    Cell _food;
    // Cell left by the tail in the last move.
    Cell _last_tail;
    // Quarter turns, clockwise from up.
    int _direction = 1;
    std::deque<int> _turns;
    int _eaten     = 0;
    int _elapsed   = 0;
    int _crash_for = 0;
    bool _crashed  = false;
    bool _over     = false;
};

}  // namespace snake
