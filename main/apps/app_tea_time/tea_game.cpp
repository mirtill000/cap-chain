/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "tea_game.h"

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
constexpr int TopHeight     = 30;
constexpr int ViewMiddle    = TopHeight + (ScreenSize - TopHeight) / 2;
constexpr float LastSeconds = 10.0F;
constexpr float SpillEvery  = 0.07F;
constexpr float PathBorder  = 6.0F;
// The path is wider than the room of the cup, that has a saucer.
constexpr float TeaRadius = 16.0F;

constexpr std::uint32_t Garden                 = 0xB9DDB4;
constexpr std::uint32_t Bush                   = 0x9CCB9B;
constexpr std::uint32_t PathEdge               = 0xE2C8A0;
constexpr std::uint32_t PathColor              = 0xFBEFD6;
constexpr std::uint32_t White                  = 0xFFFFFF;
constexpr std::uint32_t Saucer                 = 0xF3BCC6;
constexpr std::uint32_t CupShade               = 0xE3D5D8;
constexpr std::uint32_t Tea                    = 0xC9793B;
constexpr std::uint32_t Handle                 = 0xE58A9A;
constexpr std::uint32_t TeaShine               = 0xE3A062;
constexpr std::uint32_t Danger                 = 0xD9485A;
constexpr std::uint32_t GuestBlush             = 0xF4A5B0;
constexpr std::array<std::uint32_t, 4> Flowers = {0xF6C453, 0xF29BAE, 0xFFFFFF, 0xB79BE0};
// One guest after the other.
constexpr std::array<std::uint32_t, 4> Guests = {0xF2B56B, 0x8FB8E8, 0xC3A0E0, 0x7CC7B4};

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont BigFont{&font_noto_sans_semibold_24};

// The same for the same place.
std::uint32_t scatter(int column, int row)
{
    auto value = static_cast<std::uint32_t>(column) * 374761393U + static_cast<std::uint32_t>(row) * 668265263U;
    value      = (value ^ (value >> 13U)) * 1274126177U;
    return value ^ (value >> 16U);
}

void drawCup(lgfx::LGFX_Sprite& canvas, int x, int y, float size, float tea, float leanX, float leanY)
{
    const auto scaled = [size](float value) { return static_cast<int>(std::lround(value * size)); };
    gfx::fillSmoothCircle(canvas, x, y, scaled(tea_time::CupRadius + 5.0F), Saucer);
    gfx::drawWideLine(canvas, x, y, x + scaled(25.0F), y - scaled(14.0F), 5.0F * size, Handle);
    gfx::fillSmoothCircle(canvas, x, y, scaled(tea_time::CupRadius - 1.0F), White);
    gfx::fillSmoothCircle(canvas, x, y, scaled(TeaRadius + 1.0F), CupShade);
    if (tea <= 0.0F) {
        return;
    }
    // Lower tea shows a smaller circle, that leans to the side where the tea goes.
    const float radius = TeaRadius * (0.62F + 0.38F * tea);
    const float length = std::hypot(leanX, leanY);
    const float most   = TeaRadius + 3.0F - radius * 0.8F;
    const float scale  = length > 0.01F ? std::min(length * 8.0F, most) / length : 0.0F;
    const int teaX     = x + scaled(leanX * scale);
    const int teaY     = y + scaled(leanY * scale);
    gfx::fillSmoothCircle(canvas, teaX, teaY, scaled(radius), Tea);
    gfx::fillSmoothCircle(canvas, teaX - scaled(radius * 0.3F), teaY - scaled(radius * 0.3F), scaled(radius * 0.22F),
                          TeaShine);
}

}  // namespace

namespace tea_time {

void TeaGame::start()
{
    _time        = 0.0F;
    _spill_pause = 0.0F;
    _drops.clear();
    _rules.start(GetHAL().randomU32());
    _view = _rules.cup();
}

void TeaGame::step(const motion_game::Controls& controls)
{
    constexpr float Seconds = motion_game::StepSeconds;
    _time += Seconds;
    _spill_pause = std::max(0.0F, _spill_pause - Seconds);
    _drops.step(Seconds, 0.0F, 6.0F);
    const auto events = _rules.step(controls.motion.tiltX(), controls.motion.tiltY(), Seconds);
    if ((events & NewCup) != 0) {
        _view = _rules.cup();
        _drops.clear();
    }
    showEvents(events);

    // Some of the way ahead.
    const Vector ahead = _rules.point(std::min(_rules.pointCount() - 1, _rules.nearest() + 4));
    const Vector goal  = {_rules.cup().x * 0.55F + ahead.x * 0.45F, _rules.cup().y * 0.55F + ahead.y * 0.45F};
    const float part   = std::min(1.0F, Seconds * 4.0F);
    _view.x += (goal.x - _view.x) * part;
    _view.y += (goal.y - _view.y) * part;
}

void TeaGame::showEvents(std::uint8_t events)
{
    using audio::EffectShape;
    const Vector cup = _rules.cup();
    if ((events & Bump) != 0) {
        audio::play_effect({EffectShape::Triangle, 260.0F, 180.0F, 0.06F, 0.35F, 0.0F});
    }
    if ((events & Spill) != 0 && _spill_pause <= 0.0F) {
        _spill_pause       = SpillEvery;
        const Vector slosh = _rules.slosh();
        const float length = std::max(0.01F, std::hypot(slosh.x, slosh.y));
        const float x      = slosh.x / length;
        const float y      = slosh.y / length;
        const float turn   = static_cast<float>(GetHAL().randomU32() % 100U) / 100.0F - 0.5F;
        const float pace   = 90.0F + 60.0F * turn;
        // It stays on the path for a while.
        _drops.add({cup.x + x * CupRadius, cup.y + y * CupRadius, (x - y * turn) * pace, (y + x * turn) * pace, 2.5F,
                    2.5F, 5.0F, Tea});
        audio::play_effect({EffectShape::Sine, 700.0F + 200.0F * turn, 1100.0F, 0.05F, 0.22F, 0.0F});
    }
    if ((events & Delivered) != 0) {
        const int points = _rules.lastPoints();
        audio::play_effect({EffectShape::Sine, 1047.0F, 1047.0F, 0.1F, 0.3F, 0.0F});
        audio::play_effect({EffectShape::Sine, 1319.0F, 1319.0F, 0.1F, 0.3F, 0.1F});
        if (points >= 80) {
            audio::play_effect({EffectShape::Sine, 1568.0F, 1568.0F, 0.2F, 0.3F, 0.2F});
        }
        _drops.burst(cup.x, cup.y, 12, 260.0F, 0.9F, 5.0F, Flowers[0], GetHAL().randomU32());
    }
    if ((events & Emptied) != 0) {
        audio::play_effect({EffectShape::Triangle, 392.0F, 130.0F, 0.4F, 0.35F, 0.0F});
    }
}

std::string TeaGame::summary() const
{
    return std::to_string(_rules.served()) + (_rules.served() == 1 ? " guest served" : " guests served");
}

/* --------------------------------- Drawing -------------------------------- */

void TeaGame::drawPath(lgfx::LGFX_Sprite& canvas) const
{
    // The points near the screen.
    const auto visible = [this](std::size_t index) {
        return std::abs(_rules.point(index).y - _view.y) < static_cast<float>(ScreenSize) * 0.75F;
    };
    const std::size_t count = _rules.pointCount();
    std::size_t first       = 0;
    while (first + 1 < count && !visible(first)) {
        ++first;
    }
    std::size_t last = count - 1;
    while (last > first && !visible(last)) {
        --last;
    }
    const auto screen = [this](float x, float y) -> Point {
        return {Middle + static_cast<int>(std::lround(x - _view.x)),
                ViewMiddle + static_cast<int>(std::lround(y - _view.y))};
    };
    for (const bool border : {true, false}) {
        const float half          = _rules.halfWidth() + (border ? PathBorder : 0.0F);
        const std::uint32_t color = border ? PathEdge : PathColor;
        for (const std::size_t end : {std::size_t{0}, count - 1}) {
            if (visible(end)) {
                const Point place = screen(_rules.point(end).x, _rules.point(end).y);
                gfx::fillSmoothCircle(canvas, place.x, place.y, static_cast<int>(half), color);
            }
        }
        std::array<Point, 2> old = {};
        for (std::size_t index = first; index <= last; ++index) {
            const Vector from  = _rules.point(index > 0 ? index - 1 : 0);
            const Vector to    = _rules.point(std::min(count - 1, index + 1));
            const float length = std::max(1.0F, std::hypot(to.x - from.x, to.y - from.y));
            const float x      = (to.x - from.x) / length * half;
            const float y      = (to.y - from.y) / length * half;
            const Vector here  = _rules.point(index);
            const Point left   = screen(here.x + y, here.y - x);
            const Point right  = screen(here.x - y, here.y + x);
            if (index > first) {
                canvas.fillTriangle(old[0].x, old[0].y, old[1].x, old[1].y, left.x, left.y, color);
                canvas.fillTriangle(old[1].x, old[1].y, left.x, left.y, right.x, right.y, color);
            }
            old = {left, right};
        }
    }
}

void TeaGame::drawGarden(lgfx::LGFX_Sprite& canvas) const
{
    canvas.fillRect(0, TopHeight, ScreenSize, ScreenSize - TopHeight, Garden);
    // Bushes and flowers in a loose grid.
    constexpr int Cell    = 44;
    const auto left       = static_cast<int>(std::floor((_view.x - Middle) / Cell)) - 1;
    const auto top        = static_cast<int>(std::floor((_view.y - ViewMiddle) / Cell)) - 1;
    constexpr int Columns = ScreenSize / Cell + 3;
    for (int row = top; row < top + Columns; ++row) {
        for (int column = left; column < left + Columns; ++column) {
            const std::uint32_t kind = scatter(column, row);
            const int x =
                Middle + column * Cell + static_cast<int>(kind % 30U) - static_cast<int>(std::lround(_view.x));
            const int y =
                ViewMiddle + row * Cell + static_cast<int>((kind >> 8U) % 30U) - static_cast<int>(std::lround(_view.y));
            if ((kind >> 16U) % 3U == 0U) {
                gfx::fillSmoothCircle(canvas, x, y, 11, Bush);
                gfx::fillSmoothCircle(canvas, x + 9, y + 5, 8, Bush);
            } else {
                gfx::fillSmoothCircle(canvas, x, y, 4, Flowers[(kind >> 20U) % Flowers.size()]);
                gfx::fillSmoothCircle(canvas, x, y, 1, Tea);
            }
        }
    }
}

void TeaGame::drawGuest(lgfx::LGFX_Sprite& canvas) const
{
    const Vector goal = _rules.point(_rules.pointCount() - 1);
    const int x       = Middle + static_cast<int>(std::lround(goal.x - _view.x));
    const int y       = ViewMiddle + static_cast<int>(std::lround(goal.y - _view.y));
    if (y < -80 || y > ScreenSize + 80) {
        return;
    }
    const bool happy = _rules.phase() == Phase::Served;
    // The place of the cup, and the guest behind it.
    gfx::fillSmoothCircle(canvas, x, y, 30, Theme.accent);
    gfx::fillSmoothCircle(canvas, x, y, 25, Theme.surface);
    const int served          = _rules.served() - (happy ? 1 : 0);
    const std::uint32_t color = Guests[static_cast<std::size_t>(served) % Guests.size()];
    const int jump            = happy ? static_cast<int>(8.0F * std::abs(std::sin(_time * 9.0F))) : 0;
    const int face            = y - 56 - jump;
    for (const int side : {-1, 1}) {
        gfx::fillSmoothCircle(canvas, x + side * 15, face - 17, 9, color);
        gfx::fillSmoothCircle(canvas, x + side * 15, face - 17, 4, GuestBlush);
    }
    gfx::fillSmoothCircle(canvas, x, face, 24, color);
    for (const int side : {-1, 1}) {
        gfx::fillSmoothCircle(canvas, x + side * 9, face - 1, happy ? 2 : 3, Theme.text);
        gfx::fillSmoothCircle(canvas, x + side * 15, face + 7, 4, GuestBlush);
    }
    if (happy && _rules.lastPoints() >= 50) {
        gfx::fillArc(canvas, x, face + 6, 8, 5, 20.0F, 160.0F, Theme.text);
    } else {
        gfx::fillSmoothCircle(canvas, x, face + 9, 2, Theme.text);
    }
}

void TeaGame::drawTop(lgfx::LGFX_Sprite& canvas) const
{
    canvas.fillRect(0, 0, ScreenSize, TopHeight, Theme.background);
    // The tea in the cup.
    constexpr int BarX     = 8;
    constexpr int BarWidth = 74;
    const float tea        = _rules.tea();
    gfx::fillSmoothRoundRect(canvas, BarX, 9, BarWidth, 12, 6, Theme.surface);
    const int full = static_cast<int>(std::lround(tea * BarWidth));
    if (full >= 12) {
        gfx::fillSmoothRoundRect(canvas, BarX, 9, full, 12, 6, Tea);
    } else if (full > 0) {
        gfx::fillSmoothCircle(canvas, BarX + 6, 15, std::max(1, full / 2), Tea);
    }
    write(canvas, std::to_string(_rules.score()).c_str(), Middle + 14, 15, SmallFont, Theme.text, Theme.background);
    const float left = _rules.secondsLeft();
    write(canvas, std::to_string(static_cast<int>(std::ceil(left))).c_str(), ScreenSize - 8, 15, SmallFont,
          left <= LastSeconds ? Danger : Theme.secondary, Theme.background, lgfx::textdatum_t::middle_right);
}

void TeaGame::draw(lgfx::LGFX_Sprite& canvas)
{
    drawGarden(canvas);
    drawPath(canvas);
    drawGuest(canvas);
    const auto screenX = [this](float x) { return Middle + static_cast<int>(std::lround(x - _view.x)); };
    const auto screenY = [this](float y) { return ViewMiddle + static_cast<int>(std::lround(y - _view.y)); };
    for (const auto& drop : _drops.items()) {
        if (drop.alive()) {
            gfx::fillSmoothCircle(canvas, screenX(drop.x), screenY(drop.y),
                                  std::max(1, static_cast<int>(drop.currentRadius())), drop.color);
        }
    }

    const Vector cup   = _rules.cup();
    const Vector slosh = _rules.slosh();
    const int x        = screenX(cup.x);
    const int y        = screenY(cup.y);
    const bool served  = _rules.phase() == Phase::Served;
    drawCup(canvas, x, y, 1.0F, _rules.tea(), served ? 0.0F : slosh.x, served ? 0.0F : slosh.y);

    drawTop(canvas);
    if (served || _rules.phase() == Phase::Empty) {
        // It grows and stays.
        const float grown = std::min(1.0F, _rules.phaseSeconds() * 5.0F);
        const int width   = static_cast<int>(96.0F * grown);
        const int below   = std::min(ScreenSize - 30, y + 54);
        const int center  = std::clamp(x, 56, ScreenSize - 56);
        gfx::fillSmoothRoundRect(canvas, center - width / 2, below - 19, width, 38, std::min(19, width / 2),
                                 Theme.surface);
        if (grown >= 1.0F) {
            const std::string text = served ? "+" + std::to_string(_rules.lastPoints()) : "Empty!";
            write(canvas, text.c_str(), center, below, BigFont, served ? Theme.text : Danger, Theme.surface);
        }
    }
}

void TeaGame::drawHint(lgfx::LGFX_Sprite& canvas, float seconds)
{
    constexpr int Y = 92;
    // The device seen from the front, that leans to one side and to the other: the cup slides to the lower side.
    const float lean = std::sin(seconds * 2.0F);
    const float late = std::sin(seconds * 2.0F - 0.5F);
    motion_game::drawDevice(canvas, Middle, Y, 9.0F * lean, Theme.text, PathColor);
    drawCup(canvas, Middle + static_cast<int>(std::lround(26.0F * late)),
            Y + static_cast<int>(std::lround(4.0F * late)), 0.9F, 0.9F, -0.6F * std::cos(seconds * 2.0F), 0.0F);
    const int side = lean > 0.0F ? 1 : -1;
    const int tip  = Middle + side * 100;
    if (std::abs(lean) > 0.3F) {
        canvas.fillTriangle(tip, Y, tip - side * 14, Y - 11, tip - side * 14, Y + 11, Theme.accent);
    }
}

}  // namespace tea_time
