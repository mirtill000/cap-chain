/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "marble_game.h"

#include <M5GFX.h>
#include <apps/common/gfx/smooth_shapes.h>
#include <algorithm>
#include <apps/common/audio/audio.h>
#include <apps/common/motion/motion_input.h>
#include <cmath>
#include <hal/hal.h>
#include <utility>

namespace {

constexpr int FieldSize     = 192;
constexpr int FieldX        = 24;
constexpr int FieldY        = 40;
constexpr float HalfWall    = 2.5F;
constexpr int FirstCells    = 4;
constexpr int StartTime     = 4500;
constexpr int TimePerMaze   = 1200;
constexpr int MaximumTime   = 9900;
constexpr float Gravity     = 1000.0F;
constexpr float Friction    = 1.1F;
constexpr float Bounce      = 0.32F;
constexpr float MaximumPace = 260.0F;
constexpr float DeadZone    = 0.015F;
constexpr float HitPace     = 70.0F;

constexpr std::uint32_t WallColor  = 0xD79B3A;
constexpr std::uint32_t BallColor  = 0x6C8FE0;
constexpr std::uint32_t ShineColor = 0xC5D5FA;
constexpr std::uint32_t HoleColor  = 0x7A5A12;
constexpr std::uint32_t RingColor  = 0x9AD08F;

}  // namespace

namespace marble {

void MarbleGame::start()
{
    _solved      = 0;
    _time_left   = StartTime;
    _level_known = false;
    _tilt_x      = 0.0F;
    _tilt_y      = 0.0F;
    buildMaze();
}

std::string MarbleGame::status() const
{
    return std::to_string((_time_left + 99) / 100) + " s";
}

void MarbleGame::buildMaze()
{
    _cells = std::min(MaximumCells, FirstCells + _solved);
    for (auto& row : _right_wall) {
        row.fill(true);
    }
    for (auto& row : _lower_wall) {
        row.fill(true);
    }

    // Depth-first carving: every cell can be reached in exactly one way.
    std::array<std::array<bool, MaximumCells>, MaximumCells> visited = {};
    std::vector<std::pair<int, int>> path                            = {{0, 0}};
    visited[0][0]                                                    = true;
    while (!path.empty()) {
        const auto [x, y] = path.back();
        std::array<std::pair<int, int>, 4> choices;
        std::uint32_t count = 0;
        for (const auto& [dx, dy] : {std::pair{1, 0}, std::pair{-1, 0}, std::pair{0, 1}, std::pair{0, -1}}) {
            const int next_x = x + dx;
            const int next_y = y + dy;
            if (next_x >= 0 && next_x < _cells && next_y >= 0 && next_y < _cells && !visited[next_y][next_x]) {
                choices[count++] = {next_x, next_y};
            }
        }
        if (count == 0) {
            path.pop_back();
            continue;
        }
        const auto [next_x, next_y] = choices[game::random(count)];
        if (next_x != x) {
            _right_wall[y][std::min(x, next_x)] = false;
        } else {
            _lower_wall[std::min(y, next_y)][x] = false;
        }
        visited[next_y][next_x] = true;
        path.emplace_back(next_x, next_y);
    }

    const float cell = static_cast<float>(FieldSize) / static_cast<float>(_cells);
    _walls.clear();
    const auto add = [this](float x1, float y1, float x2, float y2) {
        _walls.push_back({x1 - HalfWall, y1 - HalfWall, x2 + HalfWall, y2 + HalfWall});
    };
    add(0, 0, FieldSize, 0);
    add(0, FieldSize, FieldSize, FieldSize);
    add(0, 0, 0, FieldSize);
    add(FieldSize, 0, FieldSize, FieldSize);
    for (int y = 0; y < _cells; ++y) {
        for (int x = 0; x < _cells; ++x) {
            const float left = static_cast<float>(x) * cell;
            const float top  = static_cast<float>(y) * cell;
            if (x + 1 < _cells && _right_wall[y][x]) {
                add(left + cell, top, left + cell, top + cell);
            }
            if (y + 1 < _cells && _lower_wall[y][x]) {
                add(left, top + cell, left + cell, top + cell);
            }
        }
    }

    _radius  = std::min(10.0F, cell * 0.27F);
    _x       = cell / 2.0F;
    _y       = cell / 2.0F;
    _speed_x = 0.0F;
    _speed_y = 0.0F;
}

void MarbleGame::readTilt()
{
    if (!GetHAL().updateImuData()) {
        return;
    }
    // The support force points to the higher side: the marble rolls the other way.
    const auto& data = GetHAL().getImuData();
    const auto imu =
        motion::toPicture({{data.accelX, data.accelY, data.accelZ}, {}}, GetHAL().getDisplayRotation()).acceleration;
    if (!_level_known) {
        _level_known = true;
        _level_x     = imu.x;
        _level_y     = imu.y;
    }
    const auto shape = [](float tilt) { return std::abs(tilt) < DeadZone ? 0.0F : std::clamp(tilt, -0.7F, 0.7F); };
    _tilt_x          = shape(_level_x - imu.x);
    _tilt_y          = shape(_level_y - imu.y);
}

void MarbleGame::step()
{
    if (_time_left % 2 == 0) {
        readTilt();
    }
    --_time_left;

    const float drag = 1.0F - Friction * game::StepSeconds;
    _speed_x         = (_speed_x + _tilt_x * Gravity * game::StepSeconds) * drag;
    _speed_y         = (_speed_y + _tilt_y * Gravity * game::StepSeconds) * drag;
    const float pace = std::hypot(_speed_x, _speed_y);
    if (pace > MaximumPace) {
        _speed_x *= MaximumPace / pace;
        _speed_y *= MaximumPace / pace;
    }
    _x += _speed_x * game::StepSeconds;
    _y += _speed_y * game::StepSeconds;
    for (const auto& wall : _walls) {
        collide(wall);
    }

    const float cell = static_cast<float>(FieldSize) / static_cast<float>(_cells);
    const float goal = static_cast<float>(FieldSize) - cell / 2.0F;
    if (std::hypot(_x - goal, _y - goal) < _radius) {
        ++_solved;
        _time_left = std::min(MaximumTime, _time_left + TimePerMaze);
        audio::play_tone(880, 0.12F);
        buildMaze();
    }
}

void MarbleGame::collide(const Wall& wall)
{
    const float near_x   = std::clamp(_x, wall.left, wall.right);
    const float near_y   = std::clamp(_y, wall.top, wall.bottom);
    const float away_x   = _x - near_x;
    const float away_y   = _y - near_y;
    const float distance = std::hypot(away_x, away_y);
    // A step is shorter than the radius: the center never gets inside a wall.
    if (distance >= _radius || distance < 0.0001F) {
        return;
    }
    const float normal_x = away_x / distance;
    const float normal_y = away_y / distance;
    _x                   = near_x + normal_x * _radius;
    _y                   = near_y + normal_y * _radius;
    const float impact   = _speed_x * normal_x + _speed_y * normal_y;
    if (impact >= 0.0F) {
        return;
    }
    _speed_x -= (1.0F + Bounce) * impact * normal_x;
    _speed_y -= (1.0F + Bounce) * impact * normal_y;
    const std::uint32_t now = GetHAL().millis();
    if (impact < -HitPace && now - _last_hit > 80) {
        _last_hit = now;
        audio::play_tone(320, 0.02F, std::min(0.5F, -impact / MaximumPace));
    }
}

void MarbleGame::draw(lgfx::LGFX_Sprite& canvas, float progress)
{
    gfx::fillSmoothRoundRect(canvas, FieldX - 3, FieldY - 3, FieldSize + 6, FieldSize + 6, 6, Theme.surface);

    const float cell = static_cast<float>(FieldSize) / static_cast<float>(_cells);
    const int goal   = static_cast<int>(std::lround(static_cast<float>(FieldSize) - cell / 2.0F));
    const int hole   = static_cast<int>(std::lround(_radius)) + 1;
    gfx::fillSmoothCircle(canvas, FieldX + goal, FieldY + goal, hole + 3, RingColor);
    gfx::fillSmoothCircle(canvas, FieldX + goal, FieldY + goal, hole, HoleColor);

    for (const auto& wall : _walls) {
        const int left   = static_cast<int>(std::floor(wall.left + 0.5F));
        const int top    = static_cast<int>(std::floor(wall.top + 0.5F));
        const int right  = static_cast<int>(std::floor(wall.right + 0.5F));
        const int bottom = static_cast<int>(std::floor(wall.bottom + 0.5F));
        canvas.fillRoundRect(FieldX + left, FieldY + top, right - left, bottom - top, 2, WallColor);
    }

    const float ahead = progress * game::StepSeconds;
    const int x       = FieldX + static_cast<int>(std::lround(_x + _speed_x * ahead));
    const int y       = FieldY + static_cast<int>(std::lround(_y + _speed_y * ahead));
    const int radius  = static_cast<int>(std::lround(_radius));
    gfx::fillSmoothCircle(canvas, x, y, radius, BallColor);
    gfx::fillSmoothCircle(canvas, x - radius / 3, y - radius / 3, std::max(1, radius / 4), ShineColor);
}

}  // namespace marble
