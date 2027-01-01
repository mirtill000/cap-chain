/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "snake_game.h"

#include <M5GFX.h>
#include <apps/common/gfx/smooth_shapes.h>
#include <algorithm>
#include <apps/common/audio/audio.h>
#include <cmath>
#include <cstddef>

namespace {

constexpr int CellSize   = 16;
constexpr int FieldX     = (240 - snake::Columns * CellSize) / 2;
constexpr int FieldY     = 40;
constexpr int FieldInset = 4;
constexpr int BodyRadius = 6;

// Steps of 10 ms for each cell.
constexpr int SlowestMove = 22;
constexpr int FastestMove = 10;
constexpr int CrashSteps  = 60;
constexpr int QueuedTurns = 2;

constexpr std::uint32_t BodyColor  = 0x6BB86A;
constexpr std::uint32_t HeadColor  = 0x3F8F4C;
constexpr std::uint32_t CrashColor = 0xE98B7C;
constexpr std::uint32_t FoodColor  = 0xEE7F6E;
constexpr std::uint32_t LeafColor  = 0x3F8F4C;

constexpr snake::Cell Directions[] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}};

struct Point {
    float x;
    float y;
};

Point centerOf(const snake::Cell& cell)
{
    return {static_cast<float>(FieldX + cell.x * CellSize) + CellSize / 2.0F,
            static_cast<float>(FieldY + cell.y * CellSize) + CellSize / 2.0F};
}

Point between(const Point& from, const Point& to, float mix)
{
    return {from.x + (to.x - from.x) * mix, from.y + (to.y - from.y) * mix};
}

int rounded(float value)
{
    return static_cast<int>(std::lround(value));
}

}  // namespace

namespace snake {

void SnakeGame::start()
{
    _body      = {{5, 6}, {4, 6}, {3, 6}};
    _last_tail = _body.back();
    _direction = 1;
    _turns.clear();
    _eaten     = 0;
    _elapsed   = 0;
    _crash_for = 0;
    _crashed   = false;
    _over      = false;
    placeFood();
}

bool SnakeGame::input(input::KeyEvent event)
{
    if (event != input::KeyEvent::Previous && event != input::KeyEvent::Next) {
        return false;
    }
    if (!_crashed && _turns.size() < QueuedTurns) {
        _turns.push_back(event == input::KeyEvent::Next ? 1 : 3);
    }
    return true;
}

int SnakeGame::moveSteps() const
{
    return std::max(FastestMove, SlowestMove - _eaten / 2);
}

void SnakeGame::step()
{
    if (_crashed) {
        _over = ++_crash_for >= CrashSteps;
        return;
    }
    if (++_elapsed >= moveSteps()) {
        _elapsed = 0;
        advance();
    }
}

void SnakeGame::advance()
{
    if (!_turns.empty()) {
        _direction = (_direction + _turns.front()) % 4;
        _turns.pop_front();
    }
    const Cell head = {_body.front().x + Directions[_direction].x, _body.front().y + Directions[_direction].y};
    const bool eats = head == _food;
    // The tail leaves its cell in the same move, unless the snake grows.
    const auto body_end = eats ? _body.end() : _body.end() - 1;
    if (head.x < 0 || head.x >= Columns || head.y < 0 || head.y >= Rows ||
        std::find(_body.begin(), body_end, head) != body_end) {
        audio::play_tone(180, 0.18F);
        _crashed = true;
        // Stay where the last move ended.
        _elapsed = moveSteps();
        return;
    }

    _last_tail = _body.back();
    _body.push_front(head);
    if (!eats) {
        _body.pop_back();
        return;
    }
    ++_eaten;
    audio::play_tone(660 + std::min(_eaten, 20) * 20, 0.05F);
    if (_body.size() == static_cast<std::size_t>(Columns * Rows)) {
        _over = true;
        return;
    }
    placeFood();
}

bool SnakeGame::occupied(const Cell& cell) const
{
    return std::find(_body.begin(), _body.end(), cell) != _body.end();
}

void SnakeGame::placeFood()
{
    const auto free     = static_cast<std::uint32_t>(Columns * Rows) - static_cast<std::uint32_t>(_body.size());
    std::uint32_t index = game::random(free);
    for (int y = 0; y < Rows; ++y) {
        for (int x = 0; x < Columns; ++x) {
            if (!occupied({x, y}) && index-- == 0) {
                _food = {x, y};
                return;
            }
        }
    }
}

void SnakeGame::draw(lgfx::LGFX_Sprite& canvas, float progress)
{
    gfx::fillSmoothRoundRect(canvas, FieldX - FieldInset, FieldY - FieldInset, Columns * CellSize + FieldInset * 2,
                             Rows * CellSize + FieldInset * 2, 12, Theme.surface);

    const Point food = centerOf(_food);
    gfx::fillSmoothCircle(canvas, rounded(food.x), rounded(food.y) + 1, 6, FoodColor);
    gfx::fillSmoothRoundRect(canvas, rounded(food.x), rounded(food.y) - 8, 5, 4, 2, LeafColor);

    // The head enters its cell while the tail leaves the previous one.
    const float mix  = std::min(1.0F, (static_cast<float>(_elapsed) + progress) / static_cast<float>(moveSteps()));
    const bool blink = _crashed && (_crash_for / 10) % 2 == 0;
    const std::uint32_t color = blink ? CrashColor : BodyColor;

    const Point head = between(centerOf(_body[1]), centerOf(_body[0]), mix);
    const Point tail = between(centerOf(_last_tail), centerOf(_body.back()), mix);
    Point previous   = head;
    for (std::size_t index = 1; index <= _body.size(); ++index) {
        // The moving tail comes after the last cell.
        const Point next = index < _body.size() ? centerOf(_body[index]) : tail;
        const int left   = rounded(std::min(previous.x, next.x));
        const int top    = rounded(std::min(previous.y, next.y));
        const int right  = rounded(std::max(previous.x, next.x));
        const int bottom = rounded(std::max(previous.y, next.y));
        if (left != right || top != bottom) {
            const int wide = left == right ? BodyRadius : 0;
            const int high = top == bottom ? BodyRadius : 0;
            canvas.fillRect(left - wide, top - high, right - left + 1 + wide * 2, bottom - top + 1 + high * 2, color);
        }
        gfx::fillSmoothCircle(canvas, rounded(next.x), rounded(next.y), BodyRadius, color);
        previous = next;
    }

    gfx::fillSmoothCircle(canvas, rounded(head.x), rounded(head.y), BodyRadius + 1, blink ? CrashColor : HeadColor);
    const auto& forward = Directions[_direction];
    for (const int side : {-1, 1}) {
        gfx::fillSmoothCircle(canvas, rounded(head.x) + forward.x * 2 - forward.y * side * 3,
                              rounded(head.y) + forward.y * 2 + forward.x * side * 3, 1, 0xFFFFFF);
    }
}

}  // namespace snake
