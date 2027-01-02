/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "glider_game.h"

#include <M5GFX.h>
#include <apps/common/gfx/smooth_shapes.h>
#include <algorithm>
#include <apps/common/audio/audio.h>
#include <apps/common/flight/flight_view.h>
#include <apps/common/motion_game/drawing.h>
#include <assets/assets.h>
#include <cmath>
#include <hal/hal.h>

using motion_game::write;

namespace {

constexpr int ScreenSize    = 240;
constexpr int Middle        = ScreenSize / 2;
constexpr float Radians     = 3.14159265F / 180.0F;
constexpr float Behind      = 17.0F;
constexpr float Above       = 4.5F;
constexpr float LastSeconds = 6.0F;
constexpr int RingParts     = 18;
// Of the ghost, in metres.
constexpr float Wings = 9.0F;

constexpr int GliderY = 150;

constexpr std::uint32_t Sky      = 0xCBE8F2;
constexpr std::uint32_t NextRing = 0xF6A53C;
constexpr std::uint32_t LateRing = 0xFBE3B0;
constexpr std::uint32_t Center   = 0xFFFFFF;
constexpr std::uint32_t White    = 0xFFFFFF;
constexpr std::uint32_t Danger   = 0xE9697B;
constexpr std::uint32_t Tail     = 0xF29BAE;
constexpr std::uint32_t Off      = 0xCFE3DE;

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont HeaderFont{&font_noto_sans_semibold_20};

int rounded(float value)
{
    return static_cast<int>(std::lround(value));
}

float turned(float degrees)
{
    return degrees - 360.0F * std::floor((degrees + 180.0F) / 360.0F);
}

// From behind. Degrees clockwise.
void drawGlider(lgfx::LGFX_Sprite& canvas, int x, int y, float degrees, float size)
{
    const float sine   = std::sin(degrees * Radians) * size;
    const float cosine = std::cos(degrees * Radians) * size;
    const auto at      = [&](float across, float up) -> motion_game::Point {
        return {x + rounded(across * cosine + up * sine), y + rounded(across * sine - up * cosine)};
    };
    const auto line = [&](float x1, float y1, float x2, float y2, float radius, std::uint32_t color) {
        const auto from = at(x1, y1);
        const auto to   = at(x2, y2);
        gfx::drawWideLine(canvas, from.x, from.y, to.x, to.y, radius * size, color);
    };
    const auto wings = [&](float radius, std::uint32_t color) {
        // The tips are a little higher.
        line(0.0F, 0.0F, -44.0F, 7.0F, radius, color);
        line(0.0F, 0.0F, 44.0F, 7.0F, radius, color);
    };
    const auto tail = [&](float radius, std::uint32_t color) {
        line(0.0F, 4.0F, 0.0F, 17.0F, radius, color);
        line(-11.0F, 17.0F, 11.0F, 17.0F, radius, color);
    };
    wings(4.5F, sky_glider::Theme.text);
    tail(4.2F, sky_glider::Theme.text);
    wings(2.2F, White);
    tail(1.9F, Tail);
    const auto body = at(0.0F, 0.0F);
    gfx::fillSmoothCircle(canvas, body.x, body.y, rounded(9.0F * size), sky_glider::Theme.text);
    gfx::fillSmoothCircle(canvas, body.x, body.y, rounded(6.5F * size), White);
}

}  // namespace

namespace sky_glider {

void GliderGame::start()
{
    _time        = 0.0F;
    _wind_pause  = 0.0F;
    _show_points = 0.0F;
    _perfect     = false;
    _streaks     = 0.0F;
    _sparks.clear();
    _rules.start(beginFlight(GetHAL().randomU32()));
    _view_heading = _rules.plane().heading;
    _view_pitch   = 0.0F;
    _view_bank    = 0.0F;
}

void GliderGame::step(const motion_game::Controls& controls)
{
    using audio::EffectShape;
    constexpr float Seconds = motion_game::StepSeconds;
    _time += Seconds;
    _wind_pause  = std::max(0.0F, _wind_pause - Seconds);
    _show_points = std::max(0.0F, _show_points - Seconds);

    const auto events = _rules.step(controls.motion.tiltX(), controls.noseUp(), controls.okTapped, Seconds);
    follow({_rules.plane().x, _rules.plane().y, _rules.plane().height, _rules.plane().bank, _rules.score()});
    if ((events & Through) != 0) {
        _show_points     = 0.9F;
        _perfect         = (events & Perfect) != 0;
        const float tone = 659.0F * std::pow(2.0F, static_cast<float>(_rules.row()) * 2.0F / 12.0F);
        audio::play_effect({EffectShape::Sine, tone, tone, 0.09F, 0.3F, 0.0F});
        audio::play_effect({EffectShape::Sine, tone * 1.5F, tone * 1.5F, _perfect ? 0.3F : 0.12F, 0.3F, 0.09F});
        _sparks.burst(Middle, GliderY - 12, _perfect ? 16 : 8, 150.0F, 0.6F, 5.0F, NextRing, GetHAL().randomU32());
    }
    if ((events & Lost) != 0) {
        audio::play_effect({EffectShape::Triangle, 330.0F, 196.0F, 0.3F, 0.3F, 0.0F});
    }
    if ((events & Boosted) != 0) {
        audio::play_effect({EffectShape::Noise, 900.0F, 4000.0F, 0.6F, 0.3F, 0.0F});
    }
    if ((events & NewWind) != 0) {
        audio::play_effect({EffectShape::Noise, 600.0F, 1500.0F, 0.8F, 0.25F, 0.0F});
    }
    if (_wind_pause <= 0.0F) {
        _wind_pause       = 0.12F;
        const float speed = std::clamp((_rules.plane().speed - 15.0F) / 25.0F, 0.0F, 1.0F);
        audio::play_effect({EffectShape::Noise, 600.0F + 1200.0F * speed, 600.0F + 1200.0F * speed, 0.15F,
                            0.03F + 0.05F * speed, 0.0F});
    }
    if (_rules.secondsLeft() <= LastSeconds &&
        std::ceil(_rules.secondsLeft()) != std::ceil(_rules.secondsLeft() + Seconds)) {
        audio::play_effect({EffectShape::Square, 880.0F, 880.0F, 0.05F, 0.13F, 0.0F});
    }

    const auto& plane = _rules.plane();
    const float later = std::min(1.0F, Seconds * 7.0F);
    _view_heading += turned(plane.heading - _view_heading) * later;
    _view_pitch += (plane.pitch * 0.7F - _view_pitch) * later;
    _view_bank += (plane.bank * 0.5F - _view_bank) * later;

    const float way = _view_heading * Radians;
    _streaks += (_rules.wind().x * std::cos(way) - _rules.wind().y * std::sin(way)) * Seconds * 22.0F;
    _sparks.step(Seconds, 120.0F);
}

/* --------------------------------- Drawing -------------------------------- */

void GliderGame::drawRing(lgfx::LGFX_Sprite& canvas, const Ring& ring, bool next) const
{
    const auto middle = _camera.project({ring.x, ring.y, ring.height});
    if (!middle.visible) {
        return;
    }
    const float sine      = std::sin(ring.heading * Radians);
    const float cosine    = std::cos(ring.heading * Radians);
    const float thickness = std::clamp(middle.scale * 0.55F, 1.2F, 7.0F);
    const auto color      = next ? NextRing : LateRing;
    flight::Projection old;
    for (int part = 0; part <= RingParts; ++part) {
        const float angle = static_cast<float>(part) * 6.2831853F / RingParts;
        const float side  = std::cos(angle) * ring.radius;
        const auto seen   = _camera.project(
            {ring.x + cosine * side, ring.y - sine * side, ring.height + std::sin(angle) * ring.radius});
        const bool near = std::abs(seen.position.x) < 600.0F && std::abs(seen.position.y) < 600.0F;
        if (!seen.visible || !near) {
            old = {};
            continue;
        }
        if (old.visible) {
            gfx::drawWideLine(canvas, rounded(old.position.x), rounded(old.position.y), rounded(seen.position.x),
                              rounded(seen.position.y), thickness, color);
        }
        old = seen;
    }
    if (next && std::abs(middle.position.x) < 400.0F && std::abs(middle.position.y) < 400.0F) {
        gfx::fillSmoothCircle(canvas, rounded(middle.position.x), rounded(middle.position.y),
                              std::clamp(rounded(middle.scale * 0.7F), 2, 6), Center);
    }
}

void GliderGame::drawArrow(lgfx::LGFX_Sprite& canvas) const
{
    // Only when the ring cannot be seen.
    const auto& ring = _rules.rings()[0];
    const auto seen  = _camera.project({ring.x, ring.y, ring.height});
    if (seen.visible && seen.position.x > 8.0F && seen.position.x < 232.0F && seen.position.y > 30.0F &&
        seen.position.y < 236.0F) {
        return;
    }
    const auto& plane = _rules.plane();
    const float side  = turned(std::atan2(ring.x - plane.x, ring.y - plane.y) / Radians - _view_heading);
    const float up    = (ring.height - plane.height) * 0.6F;
    const float way   = std::atan2(side, up) / Radians;
    const auto place  = motion_game::around(way, 78.0F, Middle, 122);
    const auto tip    = motion_game::around(way, 15.0F, place.x, place.y);
    const auto left   = motion_game::around(way - 130.0F, 13.0F, place.x, place.y);
    const auto right  = motion_game::around(way + 130.0F, 13.0F, place.x, place.y);
    gfx::fillSmoothCircle(canvas, place.x, place.y, 20, Theme.surface);
    canvas.fillTriangle(tip.x, tip.y, left.x, left.y, right.x, right.y, NextRing);
}

void GliderGame::drawWind(lgfx::LGFX_Sprite& canvas) const
{
    const float way  = _view_heading * Radians;
    const float side = _rules.wind().x * std::cos(way) - _rules.wind().y * std::sin(way);
    if (std::abs(side) < 0.8F) {
        return;
    }
    // Lines that cross the sky, longer when it is stronger.
    const int length = rounded(std::abs(side) * 5.0F);
    for (int line = 0; line < 7; ++line) {
        constexpr float Span = 300.0F;
        const float moved    = _streaks * (0.8F + 0.1F * static_cast<float>(line % 4)) + static_cast<float>(line * 97);
        const int x          = rounded(moved - Span * std::floor(moved / Span)) - 30;
        gfx::fillSmoothRoundRect(canvas, x, 48 + line * 25, length, 3, 1, White);
    }
    // The same, where it can be read.
    const int half = std::min(26, 8 + rounded(std::abs(side) * 2.2F));
    const int tip  = side > 0.0F ? half : -half;
    const int back = side > 0.0F ? -8 : 8;
    gfx::fillSmoothRoundRect(canvas, Middle - 34, 212, 68, 22, 11, Theme.surface);
    gfx::drawWideLine(canvas, Middle - tip, 223, Middle + tip, 223, 1.8F, Theme.accent);
    gfx::drawWideLine(canvas, Middle + tip, 223, Middle + tip + back, 217, 1.8F, Theme.accent);
    gfx::drawWideLine(canvas, Middle + tip, 223, Middle + tip + back, 229, 1.8F, Theme.accent);
}

void GliderGame::drawTop(lgfx::LGFX_Sprite& canvas) const
{
    constexpr int Width = 92;
    const float left    = _rules.secondsLeft();
    gfx::fillSmoothRoundRect(canvas, 6, 6, 58, 28, 14, Theme.surface);
    write(canvas, std::to_string(_rules.score()).c_str(), 35, 20, SmallFont, Theme.text, Theme.surface);
    // The time as a bar: it moves at each ring.
    const bool ending = left <= LastSeconds;
    gfx::fillSmoothRoundRect(canvas, 74, 6, Width + 8, 28, 14, Theme.surface);
    const int full = rounded(std::min(1.0F, left / MostTime) * Width);
    gfx::fillSmoothRoundRect(canvas, 78, 10, Width, 20, 10, Off);
    if (full > 0) {
        gfx::fillSmoothRoundRect(canvas, 78, 10, std::max(20, full), 20, 10, ending ? Danger : Theme.accent);
    }
    write(canvas, std::to_string(static_cast<int>(std::ceil(left))).c_str(), 90, 20, SmallFont, White,
          ending ? Danger : Theme.accent);
    // The boost.
    const float ready = _rules.boostLeft() > 0.0F ? _rules.boostLeft() / BoostSeconds : _rules.boostReady();
    gfx::fillSmoothRoundRect(canvas, 184, 6, 50, 28, 14, Theme.surface);
    gfx::fillSmoothRoundRect(canvas, 188, 10, 42, 20, 10, ready >= 1.0F ? NextRing : Off);
    if (ready < 1.0F) {
        gfx::fillSmoothRoundRect(canvas, 188, 10, std::max(20, rounded(42.0F * ready)), 20, 10, LateRing);
    }
    write(canvas, "OK", 209, 20, SmallFont, ready >= 1.0F ? White : Theme.secondary, ready >= 1.0F ? NextRing : Off);
}

void GliderGame::draw(lgfx::LGFX_Sprite& canvas)
{
    const auto& plane = _rules.plane();
    const float way   = _view_heading * Radians;
    _camera.place({plane.x - std::sin(way) * Behind, plane.y - std::cos(way) * Behind, plane.height + Above},
                  _view_heading, _view_pitch, _view_bank);
    flight::drawLandscape(canvas, _camera, {.sky = Sky, .haze = 0xEAF6F6, .ground = 0xB5DDBB});
    flight::drawCountry(canvas, _camera, plane.x, plane.y);
    drawWind(canvas);
    for (std::size_t index = Rules::RingCount; index-- > 0;) {
        drawRing(canvas, _rules.rings()[index], index == 0);
    }
    if (const auto then = ghost()) {
        drawGhost(canvas, _camera.project({then->x, then->y, then->height}), then->angle - _view_bank, Wings);
    }
    const auto seen = _camera.project({plane.x, plane.y, plane.height});
    const int x     = seen.visible ? std::clamp(rounded(seen.position.x), 40, 200) : Middle;
    const int y     = seen.visible ? std::clamp(rounded(seen.position.y), 110, 200) : GliderY;
    if (_rules.boostLeft() > 0.0F) {
        for (const int side : {-1, 1}) {
            const int flicker = rounded(std::sin(_time * 40.0F + static_cast<float>(side)) * 5.0F);
            gfx::drawWideLine(canvas, x + side * 26, y + 8, x + side * 34, y + 30 + flicker, 2.0F, White);
        }
    }
    drawGlider(canvas, x, y, plane.bank - _view_bank, 1.0F);
    for (const auto& item : _sparks.items()) {
        if (item.alive()) {
            gfx::fillSmoothCircle(canvas, rounded(item.x), rounded(item.y), std::max(1, rounded(item.currentRadius())),
                                  item.color);
        }
    }
    drawArrow(canvas);
    drawTop(canvas);
    drawGap(canvas, 35, 49);
    if (_show_points > 0.0F) {
        const int y_text = 66 - rounded((0.9F - _show_points) * 18.0F);
        const int width  = _perfect ? 116 : 56;
        gfx::fillSmoothRoundRect(canvas, Middle - width / 2, y_text - 14, width, 28, 14, Theme.surface);
        const std::string text = (_perfect ? "Perfect +" : "+") + std::to_string(_rules.lastPoints());
        write(canvas, text.c_str(), Middle, y_text, SmallFont, Theme.text, Theme.surface);
    }
}

void GliderGame::drawHint(lgfx::LGFX_Sprite& canvas, float seconds)
{
    constexpr int Y = 76;
    gfx::fillSmoothRoundRect(canvas, 24, 16, 192, 120, 26, Sky);
    // The ring comes nearer.
    const float part = std::fmod(seconds / 2.4F, 1.0F);
    const float lean = std::sin(seconds * 1.7F);
    const int radius = rounded(12.0F + 36.0F * part * part);
    gfx::fillArc(canvas, Middle, Y - 6, radius, radius - 3 - rounded(part * 3.0F), 0.0F, 360.0F, NextRing);
    drawGlider(canvas, Middle + rounded(lean * 12.0F), Y + 22 - rounded(part * 14.0F), lean * 22.0F, 0.9F);
}

}  // namespace sky_glider
