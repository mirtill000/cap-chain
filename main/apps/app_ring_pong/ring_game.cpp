/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "ring_game.h"

#include <M5GFX.h>
#include <apps/common/gfx/smooth_shapes.h>
#include <algorithm>
#include <apps/common/audio/audio.h>
#include <apps/common/duo_game/feel.h>
#include <apps/common/motion_game/drawing.h>
#include <assets/assets.h>
#include <cmath>
#include <cstring>
#include <hal/hal.h>

using audio::EffectShape;
using motion_game::around;
using motion_game::Point;
using motion_game::write;

namespace {

constexpr int Middle         = 120;
constexpr int TrackOuter     = 112;
constexpr int TrackInner     = 98;
constexpr int NumberWidth    = 96;
constexpr int NumberHeight   = 36;
constexpr float Radians      = 3.14159265F / 180.0F;
constexpr float PulseSeconds = 0.18F;
constexpr int StepsPerDot    = 2;
// The other one is told where the paddle is this often.
constexpr int StepsPerState = 3;

constexpr std::uint32_t MyTrack                    = 0xC3D9F4;
constexpr std::uint32_t TheirTrack                 = 0xF8D2C6;
constexpr std::uint32_t Mine                       = 0x5B8FDC;
constexpr std::uint32_t MineLit                    = 0x8CB6F4;
constexpr std::uint32_t Their                      = 0xE8795E;
constexpr std::uint32_t TheirLit                   = 0xF5A48E;
constexpr std::uint32_t Ball                       = 0x3F6B57;
constexpr std::uint32_t Faint                      = 0xC9E2D1;
constexpr std::array<std::uint32_t, 3> TrailColors = {0xE6F4EA, 0xCFE7D7, 0xA9CFB9};

constexpr std::uint8_t BallNews  = 1;
constexpr std::uint8_t PointNews = 2;

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont NumberFont{&font_noto_sans_semibold_32};

Point onScreen(float x, float y, float angle)
{
    const float sine   = std::sin(angle * Radians);
    const float cosine = std::cos(angle * Radians);
    return {Middle + static_cast<int>(std::lround(x * cosine + y * sine)),
            Middle + static_cast<int>(std::lround(y * cosine - x * sine))};
}

void drawBand(lgfx::LGFX_Sprite& canvas, int x, int y, float outer, float inner, float center, float half,
              std::uint32_t color, bool ends = true)
{
    gfx::fillArc(canvas, x, y, static_cast<int>(outer), static_cast<int>(inner), center - half - 90.0F,
                 center + half - 90.0F, color);
    if (ends) {
        for (const float end : {center - half, center + half}) {
            const Point place = around(end, (outer + inner) / 2.0F, x, y);
            gfx::fillSmoothCircle(canvas, place.x, place.y, static_cast<int>((outer - inner) / 2.0F), color);
        }
    }
}

void put(duo::Message& message, float value)
{
    const auto number = static_cast<std::int16_t>(std::lround(value * 50.0F));
    message.push_back(static_cast<std::uint8_t>(number & 0xFF));
    message.push_back(static_cast<std::uint8_t>(static_cast<std::uint16_t>(number) >> 8U));
}

float get(const duo::Message& message, std::size_t place)
{
    return static_cast<float>(static_cast<std::int16_t>(message[place] | message[place + 1] << 8U)) / 50.0F;
}

}  // namespace

namespace ring_pong {

RingGame::RingGame()
    : _field(motion_game::createSprite(240, 240)), _number(motion_game::createSprite(NumberWidth, NumberHeight))
{
}

RingGame::~RingGame() = default;

void RingGame::start(const duo::Round& round, std::uint32_t)
{
    _angle       = 0.0F;
    _their_goal  = 0.0F;
    _their_angle = 0.0F;
    _pulse       = 0.0F;
    _their_pulse = 0.0F;
    _steps       = 0;
    _trail       = {};
    _sparks.clear();
    _rules.start(round.seed, round.first());
}

void RingGame::step(const duo::Controls& controls, duo::Line& line)
{
    constexpr float Seconds = duo::StepSeconds;
    _pulse                  = std::max(0.0F, _pulse - Seconds);
    _their_pulse            = std::max(0.0F, _their_pulse - Seconds);
    _their_angle += (_their_goal - _their_angle) * 0.35F;
    _sparks.step(Seconds, 0.0F, 2.0F);
    const Vector before = _rules.ball();
    happen(_rules.step(controls.motion.angle(), Seconds));
    _angle = _rules.paddle();
    if (_rules.phase() == Phase::Serving) {
        _trail = {};
    } else if (_steps % StepsPerDot == 0) {
        std::move_backward(_trail.begin(), _trail.end() - 1, _trail.end());
        _trail[0] = before;
    }
    if (++_steps % StepsPerState == 0) {
        line.state({static_cast<std::uint8_t>(static_cast<std::int8_t>(std::lround(_rules.paddle())))});
    }
    if (const auto news = _rules.takeNews()) {
        if (news->kind == News::Kind::Point) {
            line.send({PointNews, static_cast<std::uint8_t>(news->missed)});
        } else {
            duo::Message message = {BallNews};
            for (const float value : {news->x, news->y, news->landing, news->speed}) {
                put(message, value);
            }
            line.send(std::move(message));
        }
    }
}

void RingGame::receive(const duo::Message& message, duo::Line&)
{
    News news;
    if (message.size() == 9 && message[0] == BallNews) {
        news.x       = get(message, 1);
        news.y       = get(message, 3);
        news.landing = get(message, 5);
        news.speed   = get(message, 7);
    } else if (message.size() == 2 && message[0] == PointNews) {
        news.kind   = News::Kind::Point;
        news.missed = message[1];
    } else {
        return;
    }
    happen(_rules.receive(news));
}

void RingGame::receiveState(const duo::Message& message)
{
    if (message.size() == 1) {
        _their_goal =
            std::clamp(static_cast<float>(static_cast<std::int8_t>(message[0])), -FarthestPaddle, FarthestPaddle);
    }
}

void RingGame::happen(std::uint8_t events)
{
    const Vector ball = _rules.ball();
    const float tone  = 300.0F + _rules.speed() * 1.5F;
    if ((events & Served) != 0) {
        audio::play_effect({EffectShape::Triangle, 440.0F, 660.0F, 0.08F, 0.25F, 0.0F});
    }
    if ((events & Hit) != 0) {
        _pulse = PulseSeconds;
        _sparks.burst(ball.x, ball.y, 8, 120.0F, 0.35F, 4.0F, Mine, GetHAL().randomU32());
        audio::play_effect({EffectShape::Triangle, tone, tone * 1.2F, 0.07F, 0.4F, 0.0F});
        duo::feel::pulse(0.6F);
    }
    if ((events & TheirHit) != 0) {
        _their_pulse = PulseSeconds;
        audio::play_effect({EffectShape::Triangle, tone * 0.75F, tone * 0.6F, 0.05F, 0.2F, 0.0F});
    }
    if ((events & Missed) != 0) {
        _sparks.burst(ball.x, ball.y, 16, 150.0F, 0.6F, 6.0F, Their, GetHAL().randomU32());
        audio::play_effect({EffectShape::Triangle, 392.0F, 130.0F, 0.4F, 0.35F, 0.0F});
        duo::feel::pulse(1.0F);
    }
    if ((events & Won) != 0) {
        _sparks.burst(ball.x, ball.y, 16, 150.0F, 0.6F, 6.0F, Mine, GetHAL().randomU32());
        audio::play_effect({EffectShape::Sine, 784.0F, 784.0F, 0.08F, 0.3F, 0.0F});
        audio::play_effect({EffectShape::Sine, 1047.0F, 1047.0F, 0.16F, 0.3F, 0.08F});
    }
}

/* --------------------------------- Drawing -------------------------------- */

void RingGame::drawField(lgfx::LGFX_Sprite& canvas) const
{
    canvas.fillScreen(Theme.background);
    gfx::fillSmoothCircle(canvas, Middle, Middle, TrackOuter, Theme.accent);
    gfx::fillSmoothCircle(canvas, Middle, Middle, TrackInner, Theme.surface);
}

void RingGame::drawScore(lgfx::LGFX_Sprite& canvas)
{
    if (_number == nullptr) {
        return;
    }
    _number->fillScreen(Theme.surface);
    write(*_number, result().c_str(), NumberWidth / 2, NumberHeight / 2, NumberFont, Faint, Theme.surface);
    rotated_picture::draw(motion_game::pictureOf(*_number), motion_game::pictureOf(canvas), static_cast<float>(Middle),
                          static_cast<float>(Middle), -_angle);
}

void RingGame::drawBall(lgfx::LGFX_Sprite& canvas) const
{
    const Vector ball = _rules.ball();
    const Point place = onScreen(ball.x, ball.y, _angle);
    if (_rules.phase() == Phase::Serving) {
        const int size = 1 + static_cast<int>(std::lround(_rules.serveProgress() * (BallRadius - 1.0F)));
        gfx::fillSmoothCircle(canvas, place.x, place.y, size, _rules.serves() ? Mine : Their);
        return;
    }
    if (_rules.phase() == Phase::Lost || _rules.phase() == Phase::Over) {
        return;
    }
    for (std::size_t index = TrailLength; index-- > 0;) {
        const Vector& old = _trail[index];
        if (old.x != 0.0F || old.y != 0.0F) {
            const Point dot = onScreen(old.x, old.y, _angle);
            gfx::fillSmoothCircle(canvas, dot.x, dot.y, 6 - static_cast<int>(index) * 2 / 3,
                                  TrailColors[(TrailLength - 1 - index) / 2]);
        }
    }
    gfx::fillSmoothCircle(canvas, place.x, place.y, static_cast<int>(BallRadius), Ball);
}

void RingGame::draw(lgfx::LGFX_Sprite& canvas)
{
    if (_field != nullptr) {
        if (_steps <= 1) {
            drawField(*_field);
        }
        std::memcpy(canvas.getBuffer(), _field->getBuffer(), _field->bufferLength());
    } else {
        drawField(canvas);
    }
    // Two halves, each of the color of who defends it.
    drawBand(canvas, Middle, Middle, TrackOuter, TrackInner, 180.0F - _angle, 87.0F, MyTrack, false);
    drawBand(canvas, Middle, Middle, TrackOuter, TrackInner, -_angle, 87.0F, TheirTrack, false);
    drawScore(canvas);
    drawBall(canvas);
    const float half  = _rules.paddleDegrees() - 3.0F;
    const float mine  = _pulse > 0.0F ? 3.0F : 0.0F;
    const float their = _their_pulse > 0.0F ? 3.0F : 0.0F;
    drawBand(canvas, Middle, Middle, TrackOuter - their, TrackInner - their, _their_angle - _angle, half,
             their > 0.0F ? TheirLit : Their);
    drawBand(canvas, Middle, Middle, TrackOuter - mine, TrackInner - mine, 180.0F, half, mine > 0.0F ? MineLit : Mine);
    for (const auto& spark : _sparks.items()) {
        if (spark.alive()) {
            const Point place = onScreen(spark.x, spark.y, _angle);
            gfx::fillSmoothCircle(canvas, place.x, place.y, std::max(1, static_cast<int>(spark.currentRadius())),
                                  spark.color);
        }
    }
    if (_rules.phase() == Phase::Serving) {
        write(canvas, _rules.serves() ? "Your serve" : "Get ready", Middle, 164, SmallFont,
              _rules.serves() ? Mine : Their, Theme.surface);
    }
}

void RingGame::drawHint(lgfx::LGFX_Sprite& canvas, float seconds)
{
    constexpr int Y   = 94;
    const float angle = std::sin(seconds * 1.6F) * 42.0F;
    const float ball  = std::cos(seconds * 3.2F);
    motion_game::drawDevice(canvas, Middle, Y, angle, Theme.text, Theme.accent);
    gfx::fillSmoothCircle(canvas, Middle, Y, 44, Theme.surface);
    drawBand(canvas, Middle, Y, 44.0F, 37.0F, 180.0F + angle, 22.0F, Mine);
    drawBand(canvas, Middle, Y, 44.0F, 37.0F, std::sin(seconds * 1.6F + 2.0F) * 40.0F, 22.0F, Their);
    gfx::fillSmoothCircle(canvas, Middle + static_cast<int>(std::lround(std::sin(seconds * 1.1F) * 12.0F)),
                          Y + static_cast<int>(std::lround(ball * 28.0F)), 5, Ball);
}

}  // namespace ring_pong
