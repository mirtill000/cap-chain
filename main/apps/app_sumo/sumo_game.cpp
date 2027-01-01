/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "sumo_game.h"

#include <M5GFX.h>
#include <apps/common/gfx/smooth_shapes.h>
#include <algorithm>
#include <apps/common/audio/audio.h>
#include <apps/common/duo_game/feel.h>
#include <apps/common/motion_game/drawing.h>
#include <assets/assets.h>
#include <cmath>
#include <hal/hal.h>

using audio::EffectShape;
using motion_game::write;

namespace {

constexpr int Middle = 120;
// Pixels for each unit of the rules. A larger display only changes this.
constexpr float Zoom        = 1.18F;
constexpr int StepsPerState = 2;
constexpr float GoSeconds   = 0.7F;

constexpr std::uint32_t Mine      = 0x5B8FDC;
constexpr std::uint32_t MineDark  = 0x34629F;
constexpr std::uint32_t Their     = 0xE0705A;
constexpr std::uint32_t TheirDark = 0xA3463A;
constexpr std::uint32_t White     = 0xFFFFFF;
constexpr std::uint32_t Rope      = 0xC98D5B;
constexpr std::uint32_t Gold      = 0xF6C453;
constexpr std::uint32_t Charging  = 0xB9CFEF;
constexpr std::uint32_t Mark      = 0xF1DDCB;
constexpr std::uint32_t Empty     = 0xEBC5BA;

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont TitleFont{&font_noto_sans_semibold_32};

int pixels(float value)
{
    return static_cast<int>(std::lround(value * Zoom));
}

// A marble with a face, that looks where it goes.
void drawMarble(lgfx::LGFX_Sprite& canvas, float x, float y, float radius, sumo::Vector look, std::uint32_t color,
                std::uint32_t dark)
{
    const int left = static_cast<int>(std::lround(x));
    const int top  = static_cast<int>(std::lround(y));
    const int size = static_cast<int>(std::lround(radius));
    if (size < 2) {
        return;
    }
    gfx::fillSmoothCircle(canvas, left, top, size, dark);
    gfx::fillSmoothCircle(canvas, left, top, size - 2, color);
    if (size < 9) {
        return;
    }
    const float pace = std::max(60.0F, std::hypot(look.x, look.y));
    const int across = static_cast<int>(std::lround(look.x / pace * 4.0F));
    const int down   = static_cast<int>(std::lround(look.y / pace * 4.0F));
    for (const int side : {-1, 1}) {
        gfx::fillSmoothCircle(canvas, left + side * 5 + across, top + down, 4, White);
        gfx::fillSmoothCircle(canvas, left + side * 5 + across + across / 3, top + down + down / 3, 2, dark);
    }
    // The band of a wrestler.
    gfx::fillSmoothCircle(canvas, left + size / 3 + across / 3, top - size + 2, std::max(2, size / 5), dark);
}

}  // namespace

namespace sumo {

void SumoGame::start(const duo::Round& round, std::uint32_t)
{
    _go_left = 0.0F;
    _shake   = 0.0F;
    _steps   = 0;
    _sparks.clear();
    _rules.start(round.host);
}

void SumoGame::step(const duo::Controls& controls, duo::Line& line)
{
    constexpr float Seconds = duo::StepSeconds;
    _go_left                = std::max(0.0F, _go_left - Seconds);
    _shake                  = std::max(0.0F, _shake - Seconds);
    _sparks.step(Seconds, 0.0F, 2.0F);
    happen(_rules.step({controls.motion.tiltX(), controls.motion.tiltY()}, controls.ok, Seconds));
    if (auto news = _rules.takeNews()) {
        line.send(std::move(*news));
    }
    if (++_steps % StepsPerState == 0) {
        if (auto state = _rules.state(); !state.empty()) {
            line.state(std::move(state));
        }
    }
}

void SumoGame::receive(const duo::Message& message, duo::Line&)
{
    happen(_rules.receive(message));
}

void SumoGame::receiveState(const duo::Message& message)
{
    const auto before = _rules.phase();
    _rules.receiveState(message);
    if (before == Phase::Ready && _rules.phase() == Phase::Fighting) {
        happen(Go);
    }
}

void SumoGame::happen(std::uint8_t events)
{
    const Vector mine  = _rules.mine().place;
    const Vector their = _rules.their().place;
    if ((events & Go) != 0) {
        _go_left = GoSeconds;
        audio::play_effect({EffectShape::Triangle, 880.0F, 880.0F, 0.18F, 0.35F, 0.0F});
        duo::feel::pulse(0.5F);
    }
    if ((events & Bump) != 0) {
        const float strength = std::clamp(_rules.bump() / 320.0F, 0.2F, 1.0F);
        _shake               = 0.12F * strength;
        _sparks.burst((mine.x + their.x) / 2.0F, (mine.y + their.y) / 2.0F, 4 + static_cast<int>(strength * 8.0F),
                      140.0F, 0.35F, 4.0F, Gold, GetHAL().randomU32());
        audio::play_effect(
            {EffectShape::Triangle, 240.0F + 160.0F * strength, 120.0F, 0.09F, 0.2F + 0.25F * strength, 0.0F});
        duo::feel::pulse(0.3F + 0.6F * strength);
    }
    if ((events & (Dashed | TheyDash)) != 0) {
        const bool own    = (events & Dashed) != 0;
        const auto& place = own ? mine : their;
        _sparks.burst(place.x, place.y, 8, 90.0F, 0.3F, 4.0F, own ? Mine : Their, GetHAL().randomU32());
        audio::play_effect({EffectShape::Noise, own ? 1800.0F : 1100.0F, 500.0F, 0.12F, 0.2F, 0.0F});
    }
    if ((events & Fell) != 0) {
        audio::play_effect({EffectShape::Triangle, 440.0F, 110.0F, 0.6F, 0.35F, 0.0F});
        duo::feel::pulse(1.0F);
    }
    if ((events & Won) != 0) {
        audio::play_effect({EffectShape::Sine, 784.0F, 784.0F, 0.08F, 0.3F, 0.0F});
        audio::play_effect({EffectShape::Sine, 1047.0F, 1047.0F, 0.18F, 0.3F, 0.09F});
    }
}

/* --------------------------------- Drawing -------------------------------- */

void SumoGame::draw(lgfx::LGFX_Sprite& canvas)
{
    canvas.fillScreen(Theme.background);
    const int shake = _shake > 0.0F ? (_steps % 4 < 2 ? 2 : -2) : 0;
    const int x     = Middle + shake;
    // Where the table was, then what is left of it.
    gfx::fillSmoothCircle(canvas, x, Middle, pixels(FirstTable) + 5, Empty);
    const int table = pixels(_rules.table());
    gfx::fillSmoothCircle(canvas, x, Middle, table + 5, Rope);
    gfx::fillSmoothCircle(canvas, x, Middle, table, Theme.surface);
    if (table > 34) {
        gfx::fillSmoothRoundRect(canvas, x - 14, Middle - 14, 28, 5, 2, Mark);
        gfx::fillSmoothRoundRect(canvas, x - 14, Middle + 9, 28, 5, 2, Mark);
    }

    const float fallen = _rules.phase() == Phase::Fallen ? std::max(0.0F, 1.0F - _rules.seconds() / 0.7F) : 1.0F;
    const auto place   = [x](const Marble& marble) {
        return Vector{static_cast<float>(x) + marble.place.x * Zoom,
                      static_cast<float>(Middle) + marble.place.y * Zoom};
    };
    const bool falling = _rules.phase() == Phase::Fallen;
    const Vector their = place(_rules.their());
    const Vector mine  = place(_rules.mine());
    drawMarble(canvas, their.x, their.y, MarbleRadius * Zoom * (falling && !_rules.iFell() ? fallen : 1.0F),
               _rules.their().speed, Their, TheirDark);
    const float own = MarbleRadius * Zoom * (falling && _rules.iFell() ? fallen : 1.0F);
    drawMarble(canvas, mine.x, mine.y, own, _rules.mine().speed, Mine, MineDark);
    if (_rules.phase() == Phase::Fighting) {
        // Full when the dash is ready.
        const float charge = _rules.dashCharge();
        gfx::fillArc(canvas, static_cast<int>(std::lround(mine.x)), static_cast<int>(std::lround(mine.y)),
                     static_cast<int>(own) + 6, static_cast<int>(own) + 3, -90.0F, -90.0F + 360.0F * charge,
                     charge >= 1.0F ? Gold : Charging);
    }
    for (const auto& spark : _sparks.items()) {
        if (spark.alive()) {
            gfx::fillSmoothCircle(canvas, x + pixels(spark.x), Middle + pixels(spark.y),
                                  std::max(1, static_cast<int>(spark.currentRadius())), spark.color);
        }
    }
    // Points: the own ones below on the left, as the marble at the start.
    for (int index = 0; index < PointsToWin; ++index) {
        gfx::fillSmoothCircle(canvas, 14 + index * 16, 226, 6, index < _rules.points() ? Mine : Empty);
        gfx::fillSmoothCircle(canvas, 226 - index * 16, 14, 6, index < _rules.theirPoints() ? Their : Empty);
    }

    const char* text    = nullptr;
    std::uint32_t color = Theme.text;
    if (_rules.phase() == Phase::Ready) {
        text = "Ready";
    } else if (_go_left > 0.0F) {
        text = "Go!";
    } else if (falling) {
        text  = _rules.iFell() ? "Ouch!" : "Point!";
        color = _rules.iFell() ? TheirDark : MineDark;
    }
    if (text != nullptr) {
        gfx::fillSmoothRoundRect(canvas, Middle - 62, Middle - 24, 124, 48, 24, White);
        write(canvas, text, Middle, Middle, TitleFont, color, White);
    }
}

void SumoGame::drawHint(lgfx::LGFX_Sprite& canvas, float seconds)
{
    constexpr int Y   = 94;
    const float angle = std::sin(seconds * 1.8F) * 14.0F;
    motion_game::drawDevice(canvas, Middle, Y, angle, Theme.text, Theme.accent);
    gfx::fillSmoothCircle(canvas, Middle, Y, 43, Rope);
    gfx::fillSmoothCircle(canvas, Middle, Y, 40, Theme.surface);
    const float push = std::sin(seconds * 1.8F - 0.5F) * 9.0F;
    drawMarble(canvas, static_cast<float>(Middle) - 13.0F + push, static_cast<float>(Y), 13.0F, {60.0F, 0.0F}, Mine,
               MineDark);
    drawMarble(canvas, static_cast<float>(Middle) + 14.0F + push, static_cast<float>(Y), 13.0F, {-60.0F, 0.0F}, Their,
               TheirDark);
}

}  // namespace sumo
