/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "lander_game.h"

#include <M5GFX.h>
#include <apps/common/gfx/smooth_shapes.h>
#include <algorithm>
#include <apps/common/audio/audio.h>
#include <apps/common/motion_game/drawing.h>
#include <array>
#include <assets/assets.h>
#include <cmath>
#include <hal/hal.h>

using motion_game::Point;
using motion_game::write;

namespace {

constexpr int ScreenSize    = 240;
constexpr int Middle        = ScreenSize / 2;
constexpr float LastSeconds = 10.0F;
constexpr float LowFuel     = 0.2F;
constexpr float Radians     = 3.14159265F / 180.0F;

constexpr std::uint32_t Sky                       = 0x6A6FA6;
constexpr std::uint32_t Star                      = 0xA9ADD8;
constexpr std::uint32_t BrightStar                = 0xF3E7B3;
constexpr std::uint32_t Ground                    = 0xD3D5EA;
constexpr std::uint32_t GroundEdge                = 0xF4F4FC;
constexpr std::uint32_t Crater                    = 0xBFC2DF;
constexpr std::uint32_t Dark                      = 0x3E4372;
constexpr std::uint32_t Hull                      = 0xF8F8FE;
constexpr std::uint32_t Belly                     = 0xF29BAE;
constexpr std::uint32_t Window                    = 0x8FC7EA;
constexpr std::uint32_t Land                      = 0x9BD39A;
constexpr std::uint32_t Flame                     = 0xF6C453;
constexpr std::uint32_t FlameEdge                 = 0xF2A66B;
constexpr std::uint32_t Good                      = 0x8AD6AA;
constexpr std::uint32_t Danger                    = 0xE9697B;
constexpr std::uint32_t White                     = 0xFFFFFF;
constexpr std::array<std::uint32_t, 3> PadsColors = {0x7CC7B4, 0xF6C453, 0xF08BA0};

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont HeaderFont{&font_noto_sans_semibold_20};
const lgfx::LVGLFont BigFont{&font_noto_sans_semibold_24};

int rounded(float value)
{
    return static_cast<int>(std::lround(value));
}

std::uint32_t scatter(int number)
{
    auto value = static_cast<std::uint32_t>(number + 7) * 374761393U;
    value      = (value ^ (value >> 13U)) * 1274126177U;
    return value ^ (value >> 16U);
}

// About 30 pixels wide at size 1. The flame goes from 0 to 1.
void drawLander(lgfx::LGFX_Sprite& canvas, float x, float y, float degrees, float size, float flame)
{
    const float sine   = std::sin(degrees * Radians) * size;
    const float cosine = std::cos(degrees * Radians) * size;
    const auto at      = [&](float across, float down) -> Point {
        return {rounded(x + across * cosine - down * sine), rounded(y + across * sine + down * cosine)};
    };
    const auto line = [&](Point from, Point to, float radius, std::uint32_t color) {
        gfx::drawWideLine(canvas, from.x, from.y, to.x, to.y, radius * size, color);
    };
    if (flame > 0.0F) {
        const Point left  = at(-4.5F, 6.0F);
        const Point right = at(4.5F, 6.0F);
        const Point end   = at(0.0F, 11.0F + 13.0F * flame);
        canvas.fillTriangle(left.x, left.y, right.x, right.y, end.x, end.y, FlameEdge);
        const Point inner_left  = at(-2.5F, 6.0F);
        const Point inner_right = at(2.5F, 6.0F);
        const Point inner_end   = at(0.0F, 8.0F + 8.0F * flame);
        canvas.fillTriangle(inner_left.x, inner_left.y, inner_right.x, inner_right.y, inner_end.x, inner_end.y, Flame);
    }
    for (const float side : {-1.0F, 1.0F}) {
        line(at(side * 6.0F, 3.0F), at(side * 11.0F, 11.0F), 1.5F, Dark);
        line(at(side * 8.0F, 12.0F), at(side * 13.0F, 12.0F), 1.5F, Dark);
    }
    line(at(-6.0F, 4.0F), at(6.0F, 4.0F), 4.0F, Dark);
    line(at(-6.0F, 4.0F), at(6.0F, 4.0F), 2.0F, Belly);
    const Point head = at(0.0F, -4.0F);
    gfx::fillSmoothCircle(canvas, head.x, head.y, rounded(9.0F * size), Dark);
    gfx::fillSmoothCircle(canvas, head.x, head.y, rounded(7.0F * size), Hull);
    gfx::fillSmoothCircle(canvas, head.x, head.y, rounded(4.0F * size), Dark);
    gfx::fillSmoothCircle(canvas, head.x, head.y, std::max(1, rounded(2.6F * size)), Window);
}

}  // namespace

namespace moon_lander {

void LanderGame::start()
{
    _time         = 0.0F;
    _engine_pause = 0.0F;
    _alarm_pause  = 0.0F;
    _smoke.clear();
    _rules.start(GetHAL().randomU32());
    _view = viewGoal();
}

float LanderGame::viewGoal() const
{
    // A little ahead.
    return std::clamp(_rules.x() + _rules.speedX() * 1.2F - static_cast<float>(Middle), 0.0F,
                      WorldWidth - static_cast<float>(ScreenSize));
}

void LanderGame::step(const motion_game::Controls& controls)
{
    constexpr float Seconds = motion_game::StepSeconds;
    using audio::EffectShape;
    _time += Seconds;
    _engine_pause     = std::max(0.0F, _engine_pause - Seconds);
    _alarm_pause      = std::max(0.0F, _alarm_pause - Seconds);
    const auto events = _rules.step(controls.motion.tiltX(), controls.okHeld, Seconds);
    showEvents(events);
    if ((events & NewMoon) != 0) {
        _smoke.clear();
        _view = viewGoal();
    }
    _view += (viewGoal() - _view) * std::min(1.0F, Seconds * 2.5F);
    _smoke.step(Seconds, 0.0F, 1.5F);

    if (_rules.burning() && _engine_pause <= 0.0F) {
        _engine_pause      = 0.07F;
        const float sine   = std::sin(_rules.angle() * Radians);
        const float cosine = std::cos(_rules.angle() * Radians);
        const float turn   = static_cast<float>(GetHAL().randomU32() % 100U) / 100.0F - 0.5F;
        _smoke.add({_rules.x() - sine * 18.0F, _rules.y() + cosine * 18.0F,
                    _rules.speedX() - sine * 70.0F + turn * 30.0F, _rules.speedY() + cosine * 70.0F, 0.6F, 0.6F, 4.0F,
                    GroundEdge});
        audio::play_effect({EffectShape::Noise, 420.0F, 380.0F, 0.12F, 0.25F, 0.0F});
    }
    if (_rules.phase() == Phase::Flying && _rules.fuel() < LowFuel && _alarm_pause <= 0.0F) {
        _alarm_pause = 0.8F;
        audio::play_effect({EffectShape::Square, 880.0F, 880.0F, 0.06F, 0.12F, 0.0F});
    }
}

void LanderGame::showEvents(std::uint8_t events)
{
    using audio::EffectShape;
    if ((events & Touchdown) != 0) {
        audio::play_effect({EffectShape::Triangle, 160.0F, 110.0F, 0.1F, 0.4F, 0.0F});
        audio::play_effect({EffectShape::Sine, 784.0F, 784.0F, 0.1F, 0.3F, 0.15F});
        audio::play_effect({EffectShape::Sine, 1175.0F, 1175.0F, 0.2F, 0.3F, 0.27F});
        for (const float side : {-1.0F, 1.0F}) {
            for (int puff = 1; puff <= 4; ++puff) {
                _smoke.add({_rules.x() + side * 10.0F, _rules.y() + FootY, side * 26.0F * static_cast<float>(puff),
                            -10.0F, 0.8F, 0.8F, 5.0F, GroundEdge});
            }
        }
    }
    if ((events & Crash) != 0) {
        audio::play_effect({EffectShape::Noise, 1200.0F, 120.0F, 0.7F, 0.5F, 0.0F});
        audio::play_effect({EffectShape::Triangle, 220.0F, 60.0F, 0.5F, 0.35F, 0.0F});
        _smoke.burst(_rules.x(), _rules.y(), 16, 130.0F, 1.1F, 8.0F, Flame, GetHAL().randomU32());
        _smoke.burst(_rules.x(), _rules.y(), 12, 90.0F, 1.4F, 7.0F, Hull, GetHAL().randomU32());
    }
    if ((events & Dry) != 0) {
        audio::play_effect({EffectShape::Triangle, 330.0F, 147.0F, 0.4F, 0.3F, 0.0F});
    }
}

std::string LanderGame::summary() const
{
    return std::to_string(_rules.landings()) + (_rules.landings() == 1 ? " landing" : " landings");
}

/* --------------------------------- Drawing -------------------------------- */

void LanderGame::drawMoon(lgfx::LGFX_Sprite& canvas) const
{
    canvas.fillScreen(Sky);
    for (int star = 0; star < 34; ++star) {
        const std::uint32_t kind = scatter(star);
        const int x              = static_cast<int>(kind % 330U) - rounded(_view * 0.35F);
        const int y              = 34 + static_cast<int>((kind >> 10U) % 150U);
        gfx::fillSmoothCircle(canvas, x, y, star % 7 == 0 ? 2 : 1, star % 7 == 0 ? BrightStar : Star);
    }
    // The Earth.
    const int earth = 196 - rounded(_view * 0.2F);
    gfx::fillSmoothCircle(canvas, earth, 98, 19, Window);
    gfx::fillSmoothCircle(canvas, earth - 7, 92, 8, Land);
    gfx::fillSmoothCircle(canvas, earth + 8, 106, 6, Land);

    for (int x = 0; x < ScreenSize; ++x) {
        const int top = rounded(_rules.ground(static_cast<float>(x) + _view));
        canvas.drawFastVLine(x, top, ScreenSize - top, Ground);
    }
    // Craters where there is room.
    for (int crater = 0; crater < 16; ++crater) {
        const std::uint32_t kind = scatter(crater * 3 + 100 + _rules.landings() * 41);
        const float place        = static_cast<float>(crater * 30 + static_cast<int>(kind % 20U));
        const int x              = rounded(place - _view);
        const int radius         = 3 + static_cast<int>((kind >> 8U) % 5U);
        const float highest =
            std::max({_rules.ground(place), _rules.ground(place - 9.0F), _rules.ground(place + 9.0F)});
        const int y = rounded(highest) + radius + 9 + static_cast<int>((kind >> 12U) % 24U);
        if (x > -10 && x < ScreenSize + 10) {
            canvas.fillEllipse(x, y, radius * 3 / 2, radius, Crater);
        }
    }
    const auto first = static_cast<std::size_t>(_view / Rules::PointStep);
    for (std::size_t index = first; index + 1 < Rules::PointCount; ++index) {
        const float from = static_cast<float>(index) * Rules::PointStep - _view;
        if (from > static_cast<float>(ScreenSize)) {
            break;
        }
        gfx::drawWideLine(canvas, rounded(from), rounded(_rules.groundPoint(index)) + 1,
                          rounded(from + Rules::PointStep), rounded(_rules.groundPoint(index + 1)) + 1, 2.0F,
                          GroundEdge);
    }
}

void LanderGame::drawPads(lgfx::LGFX_Sprite& canvas) const
{
    int left  = 0;
    int right = 0;
    for (const auto& pad : _rules.pads()) {
        const std::uint32_t color = PadsColors[static_cast<std::size_t>(pad.times - 1)];
        const std::string text    = "x" + std::to_string(pad.times);
        const int x               = rounded(pad.x - _view);
        const int width           = rounded(pad.width);
        const int y               = rounded(pad.y);
        if (x + width / 2 < 0 || x + width / 2 > ScreenSize) {
            // Out of the screen, on this side.
            const bool before = x < 0;
            int& row          = before ? left : right;
            const int height  = 46 + row++ * 26;
            const int side    = before ? 1 : -1;
            const int edge    = before ? 6 : ScreenSize - 6;
            canvas.fillTriangle(edge, height, edge + side * 9, height - 8, edge + side * 9, height + 8, color);
            write(canvas, text.c_str(), edge + side * 23, height, SmallFont, color, Sky);
            continue;
        }
        gfx::fillSmoothRoundRect(canvas, x, y - 1, width, 7, 3, color);
        for (const int end : {x + 2, x + width - 3}) {
            gfx::drawWideLine(canvas, end, y, end, y - 9, 1.5F, White);
            gfx::fillSmoothCircle(canvas, end, y - 10, static_cast<int>(_time * 2.0F) % 2 == 0 ? 3 : 2, color);
        }
        write(canvas, text.c_str(), x + width / 2, y + 16, SmallFont, Theme.text, Ground);
    }
}

void LanderGame::drawTop(lgfx::LGFX_Sprite& canvas) const
{
    // The fuel.
    constexpr int Width = 64;
    const float fuel    = _rules.fuel();
    gfx::fillSmoothRoundRect(canvas, 8, 10, Width, 14, 7, Theme.accent);
    const int full = rounded(fuel * Width);
    if (full > 0) {
        const bool low = fuel < LowFuel;
        gfx::fillSmoothRoundRect(canvas, 8, 10, std::max(full, 14), 14, 7, low ? Danger : Flame);
    }
    write(canvas, std::to_string(_rules.score()).c_str(), Middle, 17, SmallFont, White, Sky);
    for (int lander = 0; lander < _rules.landers(); ++lander) {
        drawLander(canvas, 160.0F + static_cast<float>(lander) * 17.0F, 18.0F, 0.0F, 0.55F, 0.0F);
    }
    const float left = _rules.secondsLeft();
    write(canvas, std::to_string(static_cast<int>(std::ceil(left))).c_str(), ScreenSize - 6, 17, SmallFont,
          left <= LastSeconds ? BrightStar : White, Sky, lgfx::textdatum_t::middle_right);

    if (_rules.phase() != Phase::Flying) {
        return;
    }
    // Whether it could land now: color and mark say the same.
    const auto lamp = [&canvas](int x, const char* name, bool good) {
        const std::uint32_t color = good ? Good : Danger;
        gfx::fillSmoothRoundRect(canvas, x, 32, 76, 22, 11, color);
        write(canvas, name, x + 30, 43, SmallFont, Dark, color);
        if (good) {
            gfx::drawWideLine(canvas, x + 59, 43, x + 62, 47, 1.3F, Dark);
            gfx::drawWideLine(canvas, x + 62, 47, x + 68, 39, 1.3F, Dark);
        } else {
            gfx::drawWideLine(canvas, x + 59, 39, x + 67, 47, 1.3F, Dark);
            gfx::drawWideLine(canvas, x + 59, 47, x + 67, 39, 1.3F, Dark);
        }
    };
    lamp(Middle - 79, "Speed", _rules.safeSpeed());
    lamp(Middle + 3, "Angle", _rules.safeAngle());
}

void LanderGame::drawResult(lgfx::LGFX_Sprite& canvas) const
{
    const float grown = std::min(1.0F, std::max(0.0F, _rules.phaseSeconds() - 0.3F) * 5.0F);
    const int width   = rounded(150.0F * grown);
    const bool landed = _rules.phase() == Phase::Landed;
    const int y       = 92;
    if (width < 20) {
        return;
    }
    gfx::fillSmoothRoundRect(canvas, Middle - width / 2, y - 32, width, 64, std::min(22, width / 2), Theme.surface);
    if (grown < 1.0F) {
        return;
    }
    if (landed) {
        const char* text =
            _rules.softness() >= 0.85F ? "Like a feather" : (_rules.softness() >= 0.4F ? "Well done" : "Just made it");
        write(canvas, text, Middle, y - 14, SmallFont, Theme.secondary, Theme.surface);
        write(canvas, ("+" + std::to_string(_rules.lastPoints())).c_str(), Middle, y + 12, BigFont, Theme.text,
              Theme.surface);
    } else {
        const Fault fault = _rules.fault();
        const char* text =
            fault == Fault::TooFast ? "Too fast" : (fault == Fault::Tilted ? "Not straight" : "Out of the pads");
        write(canvas, "Crashed", Middle, y - 13, HeaderFont, Theme.text, Theme.surface);
        write(canvas, text, Middle, y + 13, SmallFont, Theme.secondary, Theme.surface);
    }
}

void LanderGame::draw(lgfx::LGFX_Sprite& canvas)
{
    drawMoon(canvas);
    drawPads(canvas);
    for (const auto& item : _smoke.items()) {
        // Not in front of the ground.
        if (item.alive() && item.y < _rules.ground(item.x) + 2.0F) {
            gfx::fillSmoothCircle(canvas, rounded(item.x - _view), rounded(item.y),
                                  std::max(1, rounded(item.currentRadius())), item.color);
        }
    }
    const bool gone = _rules.phase() == Phase::Crashed || (_rules.phase() == Phase::Over && _rules.landers() <= 0);
    if (!gone) {
        const float flame = _rules.burning() ? 0.75F + 0.25F * std::sin(_time * 50.0F) : 0.0F;
        drawLander(canvas, _rules.x() - _view, _rules.y(), _rules.angle(), 1.0F, flame);
    }
    drawTop(canvas);
    if (_rules.phase() == Phase::Landed || _rules.phase() == Phase::Crashed) {
        drawResult(canvas);
    }
}

void LanderGame::drawHint(lgfx::LGFX_Sprite& canvas, float seconds)
{
    constexpr int Y  = 92;
    const float lean = 20.0F * std::sin(seconds * 1.8F);
    motion_game::drawDevice(canvas, Middle, Y, lean, Theme.text, Sky);
    const auto place = motion_game::around(lean, 4.0F, Middle, Y);
    drawLander(canvas, static_cast<float>(place.x), static_cast<float>(place.y), lean, 1.7F,
               std::sin(seconds * 3.6F) > -0.3F ? 0.8F + 0.2F * std::sin(seconds * 40.0F) : 0.0F);
}

}  // namespace moon_lander
