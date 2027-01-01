/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "duel_game.h"

#include <M5GFX.h>
#include <apps/common/gfx/smooth_shapes.h>
#include <algorithm>
#include <apps/common/audio/audio.h>
#include <apps/common/duo_game/feel.h>
#include <apps/common/gfx/fill_polygon.h>
#include <apps/common/motion_game/drawing.h>
#include <assets/assets.h>
#include <cmath>
#include <hal/hal.h>
#include <tuple>

using audio::EffectShape;
using motion_game::write;

namespace {

constexpr int Middle           = 120;
constexpr int GroundY          = 168;
constexpr float Radians        = 3.14159265F / 180.0F;
constexpr std::uint32_t Sand   = 0xF6C98B;
constexpr std::uint32_t Sun    = 0xFFD06A;
constexpr std::uint32_t Cactus = 0x8CBF7F;
constexpr std::uint32_t Dark   = 0x70421F;
constexpr std::uint32_t Gold   = 0xFFC93C;
constexpr std::uint32_t Night  = 0xE4584F;
constexpr std::uint32_t White  = 0xFFFFFF;
constexpr std::uint32_t Duck   = 0xFFF3C9;
constexpr std::uint32_t Good   = 0x6FB57E;
constexpr std::uint32_t Beak   = 0xF29A4A;

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont HeaderFont{&font_noto_sans_semibold_20};
const lgfx::LVGLFont TitleFont{&font_noto_sans_semibold_24};
const lgfx::LVGLFont ScoreFont{&font_noto_sans_semibold_32};

void drawStar(lgfx::LGFX_Sprite& canvas, float x, float y, float radius, float angle, std::uint32_t color)
{
    gfx::Polygon shape;
    for (int point = 0; point < 10; ++point) {
        const float turn = (angle + 36.0F * static_cast<float>(point)) * Radians;
        const float away = point % 2 == 0 ? radius : radius * 0.52F;
        shape.add({x + away * std::sin(turn), y - away * std::cos(turn)});
    }
    gfx::fillPolygon(canvas, shape, color);
}

void drawCactus(lgfx::LGFX_Sprite& canvas, int x, int y, float size)
{
    const auto part = [size](float value) { return static_cast<int>(std::lround(value * size)); };
    const auto arm  = [&](int side) {
        gfx::drawWideLine(canvas, x, y - part(22), x + side * part(16), y - part(22), part(5), Cactus);
        gfx::drawWideLine(canvas, x + side * part(16), y - part(22), x + side * part(16), y - part(38), part(5),
                           Cactus);
    };
    gfx::drawWideLine(canvas, x, y, x, y - part(50), part(7), Cactus);
    arm(-1);
    arm(1);
}

// Not the signal: a duck that goes by.
void drawDuck(lgfx::LGFX_Sprite& canvas, int x, int y)
{
    canvas.fillEllipse(x, y + 12, 38, 24, Dark);
    gfx::fillSmoothCircle(canvas, x + 24, y - 16, 21, Dark);
    canvas.fillTriangle(x + 40, y - 25, x + 40, y - 5, x + 62, y - 14, Dark);
    canvas.fillEllipse(x, y + 12, 33, 19, Duck);
    gfx::fillSmoothCircle(canvas, x + 24, y - 16, 16, Duck);
    canvas.fillTriangle(x + 41, y - 20, x + 41, y - 9, x + 54, y - 14, Beak);
    gfx::fillSmoothCircle(canvas, x + 29, y - 20, 3, Dark);
    canvas.fillEllipse(x - 6, y + 11, 15, 8, Sun);
}

std::string textOf(std::uint16_t value)
{
    if (value == duel::TooEarly) {
        return "Too early";
    }
    return value == duel::NoPress ? "-" : std::to_string(value) + " ms";
}

}  // namespace

namespace duel {

void DuelGame::start(const duo::Round& round, std::uint32_t now)
{
    _rules.start(round.seed, now);
    _now = now;
    _sparks.clear();
}

void DuelGame::step(const duo::Controls& controls, duo::Line& line)
{
    _now = controls.now;
    _sparks.step(duo::StepSeconds, 120.0F, 0.5F);
    if (controls.ok || controls.previous || controls.next) {
        const auto before = _rules.phase();
        _rules.press(controls.pressedAt);
        if (before == Phase::Waiting) {
            audio::play_effect({EffectShape::Square, 200.0F, 120.0F, 0.25F, 0.3F, 0.0F});
        } else if (before == Phase::Signal) {
            audio::play_effect({EffectShape::Noise, 2600.0F, 500.0F, 0.16F, 0.45F, 0.0F});
        }
    }
    const auto events = _rules.update(_now);
    if ((events & Decoy) != 0) {
        audio::play_effect({EffectShape::Square, 420.0F, 300.0F, 0.09F, 0.2F, 0.0F});
        audio::play_effect({EffectShape::Square, 420.0F, 300.0F, 0.09F, 0.2F, 0.14F});
    }
    if ((events & Fire) != 0) {
        audio::play_effect({EffectShape::Triangle, 1175.0F, 1760.0F, 0.3F, 0.5F, 0.0F});
        duo::feel::pulse(1.0F);
    }
    if ((events & Settled) != 0) {
        if (_rules.winner() > 0) {
            audio::play_effect({EffectShape::Sine, 784.0F, 784.0F, 0.1F, 0.3F, 0.0F});
            audio::play_effect({EffectShape::Sine, 1047.0F, 1047.0F, 0.2F, 0.3F, 0.1F});
            _sparks.burst(static_cast<float>(Middle), 70.0F, 18, 120.0F, 1.0F, 5.0F, Gold, GetHAL().randomU32());
        } else if (_rules.winner() < 0) {
            audio::play_effect({EffectShape::Triangle, 392.0F, 196.0F, 0.3F, 0.3F, 0.0F});
        }
    }
    if (const auto shot = _rules.takeShot()) {
        line.send(
            {shot->draw, static_cast<std::uint8_t>(shot->value & 0xFFU), static_cast<std::uint8_t>(shot->value >> 8U)});
    }
}

void DuelGame::receive(const duo::Message& message, duo::Line&)
{
    if (message.size() == 3) {
        _rules.receive({message[0], static_cast<std::uint16_t>(message[1] | message[2] << 8U)});
    }
}

void DuelGame::shown(std::uint32_t now)
{
    if (_signal_on_canvas) {
        _rules.shown(now);
    }
}

void DuelGame::drawLand(lgfx::LGFX_Sprite& canvas) const
{
    canvas.fillScreen(Theme.background);
    gfx::fillSmoothCircle(canvas, Middle, GroundY - 6, 62, Sun);
    canvas.fillRect(0, GroundY, 240, 240 - GroundY, Sand);
    drawCactus(canvas, 38, GroundY + 8, 1.0F);
    drawCactus(canvas, 206, GroundY + 3, 0.75F);
}

void DuelGame::drawResult(lgfx::LGFX_Sprite& canvas) const
{
    const int winner = _rules.winner();
    const char* text = winner > 0 ? "Yours!" : (winner < 0 ? "Too slow" : "Nobody");
    if (winner < 0 && _rules.mine() == TooEarly) {
        text = "Too early!";
    }
    write(canvas, text, Middle, 58, TitleFont, Theme.text, Theme.background);
    int y = 84;
    for (const auto& [name, value, won] :
         {std::tuple<const char*, std::uint16_t, bool>{"You", _rules.mine(), winner > 0},
          {"Other", _rules.theirs(), winner < 0}}) {
        const auto color = won ? Good : Theme.surface;
        gfx::fillSmoothRoundRect(canvas, 36, y, 168, 34, 17, color);
        write(canvas, name, 52, y + 17, SmallFont, won ? White : Theme.secondary, color,
              lgfx::textdatum_t::middle_left);
        write(canvas, textOf(value).c_str(), 188, y + 17, HeaderFont, won ? White : Theme.text, color,
              lgfx::textdatum_t::middle_right);
        y += 40;
    }
}

void DuelGame::draw(lgfx::LGFX_Sprite& canvas)
{
    const auto phase  = _rules.phase();
    _signal_on_canvas = phase == Phase::Signal;
    if (_signal_on_canvas) {
        // As different as it can be from all the rest.
        canvas.fillScreen(Night);
        drawStar(canvas, 120.0F, 112.0F, 96.0F, 0.0F, White);
        drawStar(canvas, 120.0F, 112.0F, 82.0F, 0.0F, Gold);
        write(canvas, "NOW!", Middle, 116, ScoreFont, Dark, Gold);
        return;
    }
    drawLand(canvas);
    if (phase == Phase::Waiting) {
        if (_rules.decoy(_now)) {
            drawDuck(canvas, 108, 104);
        } else {
            write(canvas, "Wait...", Middle, 90, ScoreFont, Theme.text, Theme.background);
        }
    } else if (phase == Phase::Done) {
        write(canvas, textOf(_rules.mine()).c_str(), Middle, 78, ScoreFont, Theme.text, Theme.background);
    } else {
        drawResult(canvas);
    }
    for (const auto& spark : _sparks.items()) {
        if (spark.alive()) {
            drawStar(canvas, spark.x, spark.y, std::max(2.0F, spark.currentRadius() * 1.6F), spark.x, spark.color);
        }
    }
    // A star for each point.
    for (int point = 0; point < PointsToWin; ++point) {
        drawStar(canvas, 94.0F - 22.0F * static_cast<float>(point), 206.0F, 10.0F, 0.0F,
                 point < _rules.points() ? Night : Theme.background);
        drawStar(canvas, 146.0F + 22.0F * static_cast<float>(point), 206.0F, 10.0F, 0.0F,
                 point < _rules.theirPoints() ? Dark : Theme.background);
    }
    write(canvas, ":", Middle, 204, TitleFont, Theme.text, Sand);
}

void DuelGame::drawHint(lgfx::LGFX_Sprite& canvas, float seconds)
{
    const float turn = std::fmod(seconds, 3.2F);
    if (turn < 1.0F) {
        write(canvas, "Wait...", Middle, 92, ScoreFont, Theme.text, Theme.background);
    } else if (turn < 1.8F) {
        drawDuck(canvas, 108, 92);
    } else {
        const float grown = std::min(1.0F, (turn - 1.8F) * 6.0F);
        drawStar(canvas, 120.0F, 92.0F, 70.0F * grown, 0.0F, Gold);
        write(canvas, "NOW!", Middle, 95, TitleFont, Dark, Gold);
    }
}

}  // namespace duel
