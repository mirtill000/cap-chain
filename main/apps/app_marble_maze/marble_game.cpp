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
#include <apps/common/duo_game/feel.h>
#include <apps/common/motion/motion_input.h>
#include <apps/common/motion_game/drawing.h>
#include <assets/assets.h>
#include <cmath>
#include <hal/hal.h>
#include <string>

using audio::EffectShape;
using motion_game::drawDot;
using motion_game::write;

namespace {

constexpr int FieldX = 16;
constexpr int FieldY = 29;
// Smaller than that of the other games, because the maze is as large as it can be.
constexpr int HeaderY    = 13;
constexpr float DeadZone = 0.015F;
constexpr char HardKey[] = "marble_hard";
// In the dark, from the middle of the marble.
constexpr float LampRadius = 46.0F;

constexpr std::uint32_t WallColor  = 0xD79B3A;
constexpr std::uint32_t HardWall   = 0xC4694B;
constexpr std::uint32_t BallColor  = 0x6C8FE0;
constexpr std::uint32_t ShineColor = 0xC5D5FA;
constexpr std::uint32_t HoleColor  = 0x7A5A12;
constexpr std::uint32_t RingColor  = 0x9AD08F;
constexpr std::uint32_t Closed     = 0xC9BFA6;
constexpr std::uint32_t TrapRing   = 0xE8C4A6;
constexpr std::uint32_t Trap       = 0x4A3526;
constexpr std::uint32_t KeyColor   = 0xF2A33C;
constexpr std::uint32_t KeyDark    = 0x9A6412;
constexpr std::uint32_t Night      = 0x3A3226;
constexpr std::uint32_t Dusk       = 0xE9DDBE;
constexpr std::uint32_t GoalColor  = 0x4E9E55;

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont HeaderFont{&font_noto_sans_semibold_20};

void drawKey(lgfx::LGFX_Sprite& canvas, float x, float y, float size)
{
    const auto part = [&](float extra, std::uint32_t color) {
        drawDot(canvas, x, y - size * 0.35F, size * 0.42F + extra, color);
        for (int step = 0; step < 5; ++step) {
            drawDot(canvas, x, y + size * 0.16F * static_cast<float>(step), size * 0.14F + extra, color);
        }
        drawDot(canvas, x + size * 0.26F, y + size * 0.62F, size * 0.13F + extra, color);
        drawDot(canvas, x + size * 0.26F, y + size * 0.3F, size * 0.13F + extra, color);
    };
    part(1.3F, KeyDark);
    part(0.0F, KeyColor);
    drawDot(canvas, x, y - size * 0.35F, size * 0.16F, KeyDark);
}

}  // namespace

namespace marble {

MarbleGame::MarbleGame()
{
    _level = GetHAL().loadAppText(HardKey) == "1" ? Level::Hard : Level::Normal;
}

void MarbleGame::start()
{
    _rules.start(GetHAL().randomU32(), _level);
    _level_known = false;
    _tilt_x      = 0.0F;
    _tilt_y      = 0.0F;
}

void MarbleGame::choose(int)
{
    _level = _level == Level::Hard ? Level::Normal : Level::Hard;
    GetHAL().saveAppText(HardKey, _level == Level::Hard ? "1" : "0");
}

std::string MarbleGame::status() const
{
    return std::to_string((_rules.timeLeft() + 99) / 100) + " s";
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
    if (_rules.timeLeft() % 2 == 0) {
        readTilt();
    }
    const auto events = _rules.step(_tilt_x, _tilt_y);
    if ((events & Solved) != 0) {
        audio::play_tone(880, 0.12F);
        duo::feel::pulse(0.4F);
    }
    if ((events & GotKey) != 0) {
        audio::play_effect({EffectShape::Triangle, 1047.0F, 1568.0F, 0.16F, 0.3F, 0.0F});
        duo::feel::pulse(0.4F);
    }
    if ((events & Fell) != 0) {
        audio::play_effect({EffectShape::Sine, 520.0F, 110.0F, 0.4F, 0.35F, 0.0F});
        duo::feel::pulse(1.0F);
    }
    const std::uint32_t now = GetHAL().millis();
    if ((events & Hit) != 0 && now - _last_hit > 80) {
        _last_hit = now;
        audio::play_tone(320, 0.02F, std::min(0.5F, _rules.lastHit()));
    }
}

/* --------------------------------- Drawing -------------------------------- */

// Only those that are so near to the marble.
void MarbleGame::drawWalls(lgfx::LGFX_Sprite& canvas, float seen) const
{
    const std::uint32_t color = _rules.level() == Level::Hard ? HardWall : WallColor;
    const auto& marble        = _rules.marble();
    for (const auto& wall : _rules.walls()) {
        // In the dark, no more than the piece under the lamp.
        const float l = std::max(wall.left, marble.x - seen);
        const float r = std::min(wall.right, marble.x + seen);
        const float t = std::max(wall.top, marble.y - seen);
        const float b = std::min(wall.bottom, marble.y + seen);
        if (l >= r || t >= b) {
            continue;
        }
        const int left   = static_cast<int>(std::floor(l + 0.5F));
        const int top    = static_cast<int>(std::floor(t + 0.5F));
        const int right  = static_cast<int>(std::floor(r + 0.5F));
        const int bottom = static_cast<int>(std::floor(b + 0.5F));
        canvas.fillRoundRect(FieldX + left, FieldY + top, right - left, bottom - top, 2, color);
    }
}

void MarbleGame::draw(lgfx::LGFX_Sprite& canvas, float progress)
{
    constexpr int Side = static_cast<int>(FieldSize);
    const auto& marble = _rules.marble();
    write(canvas, scoreText(score()).c_str(), 18, HeaderY, HeaderFont, Theme.text, Theme.background,
          lgfx::textdatum_t::middle_left);
    write(canvas, status().c_str(), 222, HeaderY, SmallFont, Theme.secondary, Theme.background,
          lgfx::textdatum_t::middle_right);
    const float ahead = _rules.fallen() > 0.0F ? 0.0F : progress * StepSeconds;
    const float x     = FieldX + marble.x + _rules.speed().x * ahead;
    const float y     = FieldY + marble.y + _rules.speed().y * ahead;
    const bool dark   = _rules.dark();
    const float lamp  = dark ? LampRadius : 2.0F * FieldSize;
    const auto lit    = [&](const Point& place) {
        return std::hypot(place.x - marble.x, place.y - marble.y) < lamp - _rules.radius();
    };
    gfx::fillSmoothRoundRect(canvas, FieldX - 3, FieldY - 3, Side + 6, Side + 6, 6, dark ? Night : Theme.surface);
    if (dark) {
        // The light stays in the maze.
        canvas.setClipRect(FieldX - 3, FieldY - 3, Side + 6, Side + 6);
        drawDot(canvas, x, y, LampRadius, Dusk);
        drawDot(canvas, x, y, LampRadius * 0.72F, Theme.surface);
    }

    const float trap = _rules.holeRadius();
    for (const auto& hole : _rules.holes()) {
        if (lit(hole)) {
            drawDot(canvas, FieldX + hole.x, FieldY + hole.y, trap + 2.0F, TrapRing);
            drawDot(canvas, FieldX + hole.x, FieldY + hole.y, trap, Trap);
        }
    }
    // The goal shines in the dark too.
    const Point goal = _rules.goal();
    const float hole = _rules.radius() + 1.0F;
    const bool open  = _rules.keyTaken();
    drawDot(canvas, FieldX + goal.x, FieldY + goal.y, hole + 3.0F, open ? RingColor : Closed);
    if (open) {
        // Green among the other holes, that are to be avoided.
        drawDot(canvas, FieldX + goal.x, FieldY + goal.y, hole, _rules.holes().empty() ? HoleColor : GoalColor);
    } else {
        // A keyhole.
        drawDot(canvas, FieldX + goal.x, FieldY + goal.y - hole * 0.25F, hole * 0.35F, HoleColor);
        drawDot(canvas, FieldX + goal.x, FieldY + goal.y + hole * 0.15F, hole * 0.2F, HoleColor);
        drawDot(canvas, FieldX + goal.x, FieldY + goal.y + hole * 0.45F, hole * 0.2F, HoleColor);
        drawKey(canvas, FieldX + _rules.key().x, FieldY + _rules.key().y, _rules.radius() * 1.7F);
    }
    drawWalls(canvas, dark ? LampRadius * 0.78F : lamp);

    const float radius = _rules.radius() * (1.0F - 0.8F * _rules.fallen());
    drawDot(canvas, x, y, radius, BallColor);
    drawDot(canvas, x - radius / 3.0F, y - radius / 3.0F, std::max(1.0F, radius / 4.0F), ShineColor);
    if (dark) {
        canvas.clearClipRect();
    }
}

}  // namespace marble
