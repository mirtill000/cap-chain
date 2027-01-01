/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "pong_game.h"

#include <M5GFX.h>
#include <apps/common/gfx/smooth_shapes.h>
#include <algorithm>
#include <apps/common/audio/audio.h>
#include <apps/common/motion_game/drawing.h>
#include <assets/assets.h>
#include <cmath>
#include <cstring>
#include <hal/hal.h>

using motion_game::around;
using motion_game::Point;
using motion_game::write;

namespace {

constexpr int ScreenSize     = 240;
constexpr int Middle         = ScreenSize / 2;
constexpr int TrackOuter     = 112;
constexpr int TrackInner     = 98;
constexpr int NumberWidth    = 96;
constexpr int NumberHeight   = 40;
constexpr float Radians      = 3.14159265F / 180.0F;
constexpr float PulseSeconds = 0.18F;
// Then the player finds the place alone.
constexpr int HitsWithHelp      = 6;
constexpr int StepsPerTrailDot  = 2;
constexpr float LastSeconds     = 10.0F;
constexpr float SparkGravity    = 0.0F;
constexpr float SparkDrag       = 2.0F;
constexpr std::uint32_t Track   = 0xF9CDA3;
constexpr std::uint32_t Faint   = 0xEBCBAA;
constexpr std::uint32_t Paddle  = 0x5B8FDC;
constexpr std::uint32_t Pressed = 0x86B2F2;
constexpr std::uint32_t Ball    = 0xE5636B;
constexpr std::uint32_t Gold    = 0xF4BE45;
// From the color of the field to that of the ball.
constexpr std::array<std::uint32_t, 3> TrailColors = {0xFCEBE4, 0xF9D6D1, 0xF4B9B8};

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont NumberFont{&font_noto_sans_semibold_32};

// From the place in the field to the one on the screen.
Point onScreen(float x, float y, float angle)
{
    const float sine   = std::sin(angle * Radians);
    const float cosine = std::cos(angle * Radians);
    return {Middle + static_cast<int>(std::lround(x * cosine + y * sine)),
            Middle + static_cast<int>(std::lround(y * cosine - x * sine))};
}

// Part of a ring with round ends. The center is in degrees clockwise from the top.
void drawBand(lgfx::LGFX_Sprite& canvas, int x, int y, float outer, float inner, float center, float half,
              std::uint32_t color)
{
    // Angles of fillArc start from the right side.
    gfx::fillArc(canvas, x, y, static_cast<int>(outer), static_cast<int>(inner), center - half - 90.0F,
                 center + half - 90.0F, color);
    for (const float end : {center - half, center + half}) {
        const Point place = around(end, (outer + inner) / 2.0F, x, y);
        gfx::fillSmoothCircle(canvas, place.x, place.y, static_cast<int>((outer - inner) / 2.0F), color);
    }
}

void drawStar(lgfx::LGFX_Sprite& canvas, const Point& place, float degrees, float size)
{
    for (int index = 0; index < 5; ++index) {
        const Point tip = around(degrees + 72.0F * static_cast<float>(index), size, place.x, place.y);
        gfx::drawWedgeLine(canvas, place.x, place.y, tip.x, tip.y, size * 0.5F, 1.5F, Gold);
    }
}

}  // namespace

namespace gyro_pong {

PongGame::PongGame()
    : _field(motion_game::createSprite(ScreenSize, ScreenSize)),
      _number(motion_game::createSprite(NumberWidth, NumberHeight))
{
    if (_field != nullptr) {
        drawField(*_field);
    }
}

PongGame::~PongGame() = default;

void PongGame::start()
{
    _angle      = 0.0F;
    _time       = 0.0F;
    _pulse_left = 0.0F;
    _steps      = 0;
    _trail      = {};
    _sparks.clear();
    _rules.start(GetHAL().randomU32());
}

void PongGame::step(const motion_game::Controls& controls)
{
    constexpr float Seconds = motion_game::StepSeconds;
    _angle                  = controls.motion.angle();
    _time += Seconds;
    _pulse_left = std::max(0.0F, _pulse_left - Seconds);
    _sparks.step(Seconds, SparkGravity, SparkDrag);

    const Vector star   = _rules.star();
    const Vector before = _rules.ball();
    const auto events   = _rules.step(_angle, Seconds);
    const Vector ball   = _rules.ball();
    if (_rules.phase() == Phase::Serving) {
        _trail = {};
    } else if (++_steps % StepsPerTrailDot == 0) {
        std::move_backward(_trail.begin(), _trail.end() - 1, _trail.end());
        _trail[0] = before;
    }
    if ((events & Hit) != 0) {
        _pulse_left = PulseSeconds;
        _sparks.burst(ball.x, ball.y, 8, 120.0F, 0.35F, 4.0F, Paddle, GetHAL().randomU32());
    }
    if ((events & Star) != 0) {
        _sparks.burst(star.x, star.y, 14, 130.0F, 0.6F, 5.0F, Gold, GetHAL().randomU32());
    }
    if ((events & Missed) != 0) {
        _sparks.burst(ball.x, ball.y, 16, 150.0F, 0.6F, 6.0F, Ball, GetHAL().randomU32());
    }
    playSounds(events);
}

void PongGame::playSounds(std::uint8_t events) const
{
    using audio::EffectShape;
    if ((events & Served) != 0) {
        audio::play_effect({EffectShape::Triangle, 440.0F, 660.0F, 0.08F, 0.25F, 0.0F});
    }
    if ((events & Hit) != 0) {
        // Higher as the ball gets faster.
        const float tone = 360.0F + _rules.speed() * 1.4F;
        audio::play_effect({EffectShape::Triangle, tone, tone * 1.2F, 0.07F, 0.4F, 0.0F});
    }
    if ((events & WallHit) != 0) {
        audio::play_effect({EffectShape::Triangle, 300.0F, 220.0F, 0.05F, 0.3F, 0.0F});
    }
    if ((events & Star) != 0) {
        audio::play_effect({EffectShape::Sine, 1319.0F, 1319.0F, 0.07F, 0.3F, 0.0F});
        audio::play_effect({EffectShape::Sine, 1976.0F, 1976.0F, 0.14F, 0.3F, 0.07F});
    }
    if ((events & Missed) != 0) {
        audio::play_effect({EffectShape::Triangle, 392.0F, 130.0F, 0.4F, 0.35F, 0.0F});
    }
}

std::string PongGame::summary() const
{
    if (_rules.secondsLeft() <= 0.0F) {
        return "Time is up!";
    }
    return std::to_string(_rules.hits()) + (_rules.hits() == 1 ? " hit" : " hits");
}

/* --------------------------------- Drawing -------------------------------- */

void PongGame::drawField(lgfx::LGFX_Sprite& canvas) const
{
    canvas.fillScreen(Theme.background);
    gfx::fillSmoothCircle(canvas, Middle, Middle, TrackOuter, Track);
    gfx::fillSmoothCircle(canvas, Middle, Middle, TrackInner, Theme.surface);
}

void PongGame::drawScore(lgfx::LGFX_Sprite& canvas)
{
    if (_number == nullptr) {
        return;
    }
    _number->fillScreen(Theme.surface);
    write(*_number, std::to_string(_rules.score()).c_str(), NumberWidth / 2, NumberHeight / 2, NumberFont, Faint,
          Theme.surface);
    rotated_picture::draw(motion_game::pictureOf(*_number), motion_game::pictureOf(canvas), static_cast<float>(Middle),
                          static_cast<float>(Middle), -_angle);
}

void PongGame::drawBall(lgfx::LGFX_Sprite& canvas) const
{
    const Vector ball = _rules.ball();
    const Point place = onScreen(ball.x, ball.y, _angle);
    if (_rules.phase() == Phase::Serving) {
        // It grows, and dots show where it will go.
        const float progress   = _rules.serveProgress();
        const Vector direction = _rules.direction();
        for (int index = 1; index <= 3; ++index) {
            const float reach = 14.0F + static_cast<float>(index) * 10.0F;
            const Point dot   = onScreen(direction.x * reach, direction.y * reach, _angle);
            gfx::fillSmoothCircle(canvas, dot.x, dot.y, progress * 4.0F >= static_cast<float>(index) ? 3 : 1, Ball);
        }
        gfx::fillSmoothCircle(canvas, place.x, place.y,
                              1 + static_cast<int>(std::lround(progress * (BallRadius - 1.0F))), Ball);
        return;
    }
    if (_rules.phase() == Phase::Lost) {
        return;
    }
    for (std::size_t index = TrailLength; index-- > 0;) {
        const Vector& old = _trail[index];
        if (old.x != 0.0F || old.y != 0.0F) {
            const Point dot = onScreen(old.x, old.y, _angle);
            const auto part = static_cast<int>(index);
            gfx::fillSmoothCircle(canvas, dot.x, dot.y, 6 - part * 2 / 3, TrailColors[(TrailLength - 1 - index) / 2]);
        }
    }
    gfx::fillSmoothCircle(canvas, place.x, place.y, static_cast<int>(BallRadius), Ball);
}

void PongGame::draw(lgfx::LGFX_Sprite& canvas)
{
    if (_field != nullptr) {
        std::memcpy(canvas.getBuffer(), _field->getBuffer(), _field->bufferLength());
    } else {
        drawField(canvas);
    }
    drawScore(canvas);
    drawBand(canvas, Middle, Middle, TrackOuter, TrackInner, -_angle, WallDegrees, Theme.accent);

    const Vector star = _rules.star();
    drawStar(canvas, onScreen(star.x, star.y, _angle), -_angle, StarRadius + 1.0F + std::sin(_time * 5.0F));
    drawBall(canvas);

    if (_rules.approaching() && _rules.hits() < HitsWithHelp) {
        const Point goal = around(180.0F + _rules.landing() - _angle,
                                  static_cast<float>(TrackOuter + TrackInner) / 2.0F, Middle, Middle);
        gfx::fillSmoothCircle(canvas, goal.x, goal.y, 4, Theme.surface);
    }
    const bool pulse = _pulse_left > 0.0F;
    // A little further in while it hits.
    const float push = pulse ? 3.0F : 0.0F;
    drawBand(canvas, Middle, Middle, static_cast<float>(TrackOuter) - push, static_cast<float>(TrackInner) - push,
             180.0F, _rules.paddleDegrees() - 3.0F, pulse ? Pressed : Paddle);

    for (const auto& spark : _sparks.items()) {
        if (spark.alive()) {
            const Point place = onScreen(spark.x, spark.y, _angle);
            gfx::fillSmoothCircle(canvas, place.x, place.y, std::max(1, static_cast<int>(spark.currentRadius())),
                                  spark.color);
        }
    }

    for (int index = 0; index < Lives; ++index) {
        gfx::fillSmoothCircle(canvas, 14 + index * 14, 14, 5, index < _rules.lives() ? Ball : Track);
    }
    const float left = _rules.secondsLeft();
    write(canvas, std::to_string(static_cast<int>(std::ceil(left))).c_str(), ScreenSize - 8, 15, SmallFont,
          left <= LastSeconds ? Ball : Theme.text, Theme.background, lgfx::textdatum_t::middle_right);
}

void PongGame::drawHint(lgfx::LGFX_Sprite& canvas, float seconds)
{
    constexpr int Y     = 94;
    constexpr float Arc = 45.0F;
    // The ball goes from the top to the paddle, that follows from side to side.
    const float phase = std::fmod(seconds / 1.2F, 2.0F);
    const float side  = phase < 1.0F ? 1.0F : -1.0F;
    const float part  = std::fmod(phase, 1.0F);
    const float eased = part * part * (3.0F - 2.0F * part);
    const float angle = Arc * side * (2.0F * std::min(1.0F, eased * 1.2F) - 1.0F);
    motion_game::drawDevice(canvas, Middle, Y, angle, Theme.text, Track);
    gfx::fillSmoothCircle(canvas, Middle, Y, 44, Theme.surface);
    drawBand(canvas, Middle, Y, 44.0F, 38.0F, 0.0F, WallDegrees - 10.0F, Theme.accent);
    drawBand(canvas, Middle, Y, 44.0F, 37.0F, 180.0F + angle, 22.0F, Paddle);
    const float height = 1.0F - std::abs(2.0F * part - 1.0F);
    const Point from   = around(180.0F + Arc * (part < 0.5F ? -side : side), 33.0F, Middle, Y);
    const Point ball   = {Middle + static_cast<int>(std::lround(static_cast<float>(from.x - Middle) * (1.0F - height))),
                          from.y + static_cast<int>(std::lround(static_cast<float>(Y - 32 - from.y) * height))};
    gfx::fillSmoothCircle(canvas, ball.x, ball.y, 5, Ball);
}

}  // namespace gyro_pong
