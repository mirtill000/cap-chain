/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "bricks_game.h"

#include <M5GFX.h>
#include <apps/common/gfx/smooth_shapes.h>
#include <algorithm>
#include <apps/common/audio/audio.h>
#include <cmath>
#include <hal/hal.h>

namespace {

constexpr float ScreenSize   = 240.0F;
constexpr float Top          = 38.0F;
constexpr float Radius       = 5.0F;
constexpr float PaddleWidth  = 50.0F;
constexpr float PaddleHeight = 10.0F;
constexpr float PaddleY      = 218.0F;
constexpr float PaddlePace   = 260.0F;
constexpr float PaddleGain   = 1800.0F;

constexpr int BrickWidth  = 28;
constexpr int BrickHeight = 13;
constexpr int BrickGap    = 5;
constexpr int BrickX      = (240 - bricks::Columns * (BrickWidth + BrickGap) + BrickGap) / 2;
constexpr int BrickY      = 50;

constexpr int StartingBalls  = 3;
constexpr float StartingPace = 135.0F;
constexpr float LevelPace    = 15.0F;
constexpr float MaximumPace  = 240.0F;
// Bounces on the paddle leave at up to 60 degrees from the vertical.
constexpr float MaximumAngle = 1.05F;

constexpr std::uint32_t RowColors[bricks::Rows] = {0xE58FA3, 0xF2B077, 0xF4D27A, 0x9FD3A0, 0x93BCE8};

int rounded(float value)
{
    return static_cast<int>(std::lround(value));
}

}  // namespace

namespace bricks {

void BricksGame::start()
{
    _level        = 1;
    _balls        = StartingBalls;
    _score        = 0;
    _paddle       = ScreenSize / 2.0F;
    _paddle_speed = 0.0F;
    buildLevel();
}

void BricksGame::buildLevel()
{
    _left = 0;
    for (int row = 0; row < Rows; ++row) {
        for (int column = 0; column < Columns; ++column) {
            // Three patterns in turn: full, chequered, pillars.
            const int pattern    = (_level - 1) % 3;
            const bool brick     = pattern == 0 || (pattern == 1 ? (row + column) % 2 == 0 : column % 2 == 0);
            _bricks[row][column] = brick;
            _left += brick ? 1 : 0;
        }
    }
    placeBall();
}

void BricksGame::placeBall()
{
    _flying  = false;
    _ball_x  = _paddle;
    _ball_y  = PaddleY - Radius;
    _speed_x = 0.0F;
    _speed_y = 0.0F;
}

float BricksGame::pace() const
{
    return std::min(MaximumPace, StartingPace + LevelPace * static_cast<float>(_level - 1));
}

int BricksGame::direction() const
{
    const bool left  = GetHAL().btnB.isPressed();
    const bool right = GetHAL().btnC.isPressed();
    return left == right ? 0 : (left ? -1 : 1);
}

std::string BricksGame::status() const
{
    return "Level " + std::to_string(_level);
}

bool BricksGame::input(input::KeyEvent event)
{
    if (event == input::KeyEvent::OkPressed && !_flying) {
        _flying           = true;
        const float angle = game::random(2) == 0 ? -0.45F : 0.45F;
        _speed_x          = std::sin(angle) * pace();
        _speed_y          = -std::cos(angle) * pace();
        audio::play_tone(520, 0.04F);
        return true;
    }
    return event != input::KeyEvent::OkPressed;
}

void BricksGame::movePaddle()
{
    const float wanted = static_cast<float>(direction()) * PaddlePace;
    const float change = PaddleGain * game::StepSeconds;
    _paddle_speed += std::clamp(wanted - _paddle_speed, -change, change);
    const float next = _paddle + _paddle_speed * game::StepSeconds;
    _paddle          = std::clamp(next, PaddleWidth / 2.0F + 4.0F, ScreenSize - PaddleWidth / 2.0F - 4.0F);
    if (_paddle != next) {
        _paddle_speed = 0.0F;
    }
}

void BricksGame::step()
{
    movePaddle();
    if (!_flying) {
        _ball_x = _paddle;
        return;
    }

    // One axis at a time: a step is shorter than the radius and than a brick.
    _ball_x += _speed_x * game::StepSeconds;
    if (_ball_x < Radius || _ball_x > ScreenSize - Radius) {
        _ball_x  = std::clamp(_ball_x, Radius, ScreenSize - Radius);
        _speed_x = -_speed_x;
        audio::play_tone(300, 0.02F, 0.3F);
    }
    hitBricks(false);
    _ball_y += _speed_y * game::StepSeconds;
    if (_ball_y < Top + Radius) {
        _ball_y  = Top + Radius;
        _speed_y = std::abs(_speed_y);
        audio::play_tone(300, 0.02F, 0.3F);
    }
    hitBricks(true);
    hitPaddle();

    if (_left == 0) {
        audio::play_tone(990, 0.15F);
        ++_level;
        buildLevel();
    } else if (_ball_y > ScreenSize + Radius) {
        audio::play_tone(180, 0.18F);
        --_balls;
        placeBall();
    }
}

void BricksGame::hitBricks(bool vertical)
{
    for (int row = 0; row < Rows; ++row) {
        for (int column = 0; column < Columns; ++column) {
            if (!_bricks[row][column]) {
                continue;
            }
            const float left   = static_cast<float>(BrickX + column * (BrickWidth + BrickGap));
            const float top    = static_cast<float>(BrickY + row * (BrickHeight + BrickGap));
            const float near_x = std::clamp(_ball_x, left, left + BrickWidth);
            const float near_y = std::clamp(_ball_y, top, top + BrickHeight);
            if (std::hypot(_ball_x - near_x, _ball_y - near_y) >= Radius) {
                continue;
            }
            // Always away from the brick, so that two bricks hit together do not cancel out.
            if (vertical) {
                _speed_y = std::copysign(_speed_y, _ball_y - (top + BrickHeight / 2.0F));
            } else {
                _speed_x = std::copysign(_speed_x, _ball_x - (left + BrickWidth / 2.0F));
            }
            _bricks[row][column] = false;
            --_left;
            ++_score;
            audio::play_tone(560 + (Rows - row) * 60, 0.04F);
        }
    }
}

void BricksGame::hitPaddle()
{
    const float half = PaddleWidth / 2.0F + Radius;
    if (_speed_y <= 0.0F || _ball_y < PaddleY - Radius || _ball_y > PaddleY + PaddleHeight ||
        std::abs(_ball_x - _paddle) > half) {
        return;
    }
    const float angle = (_ball_x - _paddle) / half * MaximumAngle;
    _ball_y           = PaddleY - Radius;
    _speed_x          = std::sin(angle) * pace();
    _speed_y          = -std::cos(angle) * pace();
    audio::play_tone(420, 0.03F);
}

void BricksGame::draw(lgfx::LGFX_Sprite& canvas, float progress)
{
    for (int row = 0; row < Rows; ++row) {
        for (int column = 0; column < Columns; ++column) {
            if (_bricks[row][column]) {
                gfx::fillSmoothRoundRect(canvas, BrickX + column * (BrickWidth + BrickGap),
                                         BrickY + row * (BrickHeight + BrickGap), BrickWidth, BrickHeight, 5,
                                         RowColors[row]);
            }
        }
    }
    // Spare balls below the paddle.
    for (int ball = 0; ball < _balls - 1; ++ball) {
        gfx::fillSmoothCircle(canvas, 12 + ball * 12, 234, 3, Theme.accent);
    }
    gfx::fillSmoothRoundRect(canvas, rounded(_paddle - PaddleWidth / 2.0F), rounded(PaddleY), rounded(PaddleWidth),
                             rounded(PaddleHeight), 5, Theme.text);
    const float ahead = _flying ? progress * game::StepSeconds : 0.0F;
    gfx::fillSmoothCircle(canvas, rounded(_ball_x + _speed_x * ahead), rounded(_ball_y + _speed_y * ahead),
                          rounded(Radius), Theme.text);
}

}  // namespace bricks
