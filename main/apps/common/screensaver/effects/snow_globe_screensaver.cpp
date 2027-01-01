/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "snow_globe_screensaver.h"

#include <apps/common/gfx/smooth_shapes.h>
#include <M5GFX.h>
#include <algorithm>
#include <apps/common/night/night.h>
#include <cmath>
#include <hal/hal.h>

namespace {

constexpr std::uint32_t FrameInterval = 33;

constexpr int CenterY = 104;
constexpr int Radius  = static_cast<int>(snow_globe::Radius);

constexpr std::uint32_t Ink    = 0x4A5A7D;
constexpr std::uint32_t White  = 0xFFFFFF;
constexpr std::uint32_t Wood   = 0xD9A273;
constexpr std::uint32_t Wall   = 0xF6B49B;
constexpr std::uint32_t Door   = 0xB5705F;
constexpr std::uint32_t Lamp   = 0xFFE38C;
constexpr std::uint32_t Trunk  = 0xA97C5E;
constexpr std::uint32_t Shadow = 0xD8E6F4;

struct Colors {
    std::uint32_t background;
    std::uint32_t ring;
    std::uint32_t sky;
    std::uint32_t far;
    std::uint32_t snow;
    std::uint32_t tree;
    std::uint32_t flake;
};

constexpr Colors Day   = {0xE9DFF3, 0xFFFFFF, 0x8FBCE6, 0xBCD6EF, 0xFFFFFF, 0x6DB592, 0xFFFFFF};
constexpr Colors Night = {0x2A3047, 0x8FA3C8, 0x39507F, 0x5B75A3, 0xD5E1F2, 0x417F70, 0xF4F8FF};

}  // namespace

namespace screensaver {

void SnowGlobeScreensaver::init(int width, int, std::uint32_t now)
{
    _center_x   = width / 2;
    _last_frame = now;
    _globe      = snow_globe::SnowGlobe(GetHAL().randomU32());
    _night      = night::active();
    _sensor.start();
}

bool SnowGlobeScreensaver::update(std::uint32_t now)
{
    const auto elapsed = now - _last_frame;
    if (elapsed < FrameInterval) {
        return false;
    }
    _last_frame = now;
    _night      = night::active();

    snow_globe::Motion motion;
    // Without the sensor it still snows.
    if (_sensor.update()) {
        const auto& up    = _sensor.input().up();
        const auto& force = _sensor.sample().acceleration;
        motion.turn       = _sensor.input().turnRate();
        if (force.x != 0.0F || force.y != 0.0F || force.z != 0.0F) {
            motion.down  = {-up.x, -up.y};
            motion.force = std::sqrt(force.x * force.x + force.y * force.y + force.z * force.z);
        }
    }
    _globe.step(static_cast<float>(std::min(elapsed, std::uint32_t{100})) / 1000.0F, motion);
    return true;
}

// From its edge to the bottom of the glass.
void SnowGlobeScreensaver::drawHill(lgfx::LGFX_Sprite& canvas, bool far) const
{
    const auto color = far ? (_night ? Night : Day).far : (_night ? Night : Day).snow;
    for (int x = -Radius + 1; x < Radius; ++x) {
        const auto across = static_cast<float>(x);
        const int bottom  = static_cast<int>(std::sqrt(static_cast<float>(Radius * Radius - x * x)) + 1.0F);
        const int top =
            static_cast<int>(far ? 34.0F - 11.0F * std::sin(across * 0.034F + 2.2F) - 5.0F * std::sin(across * 0.075F)
                                 : _globe.ground(across));
        if (top < bottom) {
            canvas.drawFastVLine(_center_x + x, CenterY + std::max(top, -bottom), bottom - std::max(top, -bottom),
                                 color);
        }
    }
}

void SnowGlobeScreensaver::drawTree(lgfx::LGFX_Sprite& canvas, int x, int height) const
{
    const auto& colors = _night ? Night : Day;
    const int foot     = CenterY + static_cast<int>(_globe.ground(static_cast<float>(x))) + 3;
    const int center   = _center_x + x;
    canvas.fillRect(center - 3, foot - height / 5, 6, height / 5, Trunk);
    for (int part = 0; part < 3; ++part) {
        const int base = foot - height / 5 - part * height / 5;
        const int half = height / 3 - part * height / 14;
        const int top  = base - height * 2 / 5;
        canvas.fillTriangle(center - half - 2, base + 2, center + half + 2, base + 2, center, top - 4, Ink);
        canvas.fillTriangle(center - half, base, center + half, base, center, top, colors.tree);
        // Snow on the tip of each part.
        const int cap = half * 2 / 5;
        canvas.fillTriangle(center - cap, top + (base - top) * 2 / 5, center + cap, top + (base - top) * 2 / 5, center,
                            top, colors.snow);
    }
}

void SnowGlobeScreensaver::drawHouse(lgfx::LGFX_Sprite& canvas, int x) const
{
    const auto& colors = _night ? Night : Day;
    const int foot     = CenterY + static_cast<int>(_globe.ground(static_cast<float>(x))) + 4;
    const int left     = _center_x + x - 23;
    const int wall     = foot - 33;
    // Chimney.
    canvas.fillRoundRect(left + 31, wall - 25, 11, 20, 2, Ink);
    canvas.fillRect(left + 33, wall - 23, 7, 16, Door);
    canvas.fillRoundRect(left + 30, wall - 27, 13, 5, 2, colors.snow);

    canvas.fillRoundRect(left, wall, 46, 35, 3, Ink);
    canvas.fillRect(left + 3, wall, 40, 32, Wall);
    // Roof with snow.
    canvas.fillTriangle(left - 8, wall + 4, left + 54, wall + 4, left + 23, wall - 27, Ink);
    canvas.fillTriangle(left - 3, wall + 1, left + 49, wall + 1, left + 23, wall - 23, colors.snow);
    canvas.fillTriangle(left + 7, wall + 1, left + 39, wall + 1, left + 23, wall - 12, _night ? colors.far : Shadow);
    // The lights are on in the evening.
    canvas.fillRoundRect(left + 7, wall + 9, 14, 14, 3, Ink);
    canvas.fillRect(left + 9, wall + 11, 10, 10, _night ? Lamp : 0xE6F3FA);
    canvas.drawFastVLine(left + 14, wall + 11, 10, Ink);
    canvas.drawFastHLine(left + 9, wall + 16, 10, Ink);
    canvas.fillRoundRect(left + 26, wall + 9, 13, 24, 4, Ink);
    canvas.fillRoundRect(left + 28, wall + 11, 9, 22, 3, Door);
}

void SnowGlobeScreensaver::drawBase(lgfx::LGFX_Sprite& canvas) const
{
    const int top = CenterY + 76;
    gfx::fillSmoothRoundRect(canvas, _center_x - 78, top, 156, 24, 11, Ink);
    gfx::fillSmoothRoundRect(canvas, _center_x - 75, top + 3, 150, 18, 8, Wood);
    gfx::fillSmoothRoundRect(canvas, _center_x - 90, top + 19, 180, 27, 12, Ink);
    gfx::fillSmoothRoundRect(canvas, _center_x - 87, top + 22, 174, 21, 9, Wood);
    gfx::fillSmoothRoundRect(canvas, _center_x - 30, top + 27, 60, 11, 5, Lamp);
}

void SnowGlobeScreensaver::draw(lgfx::LGFX_Sprite& canvas) const
{
    const auto& colors = _night ? Night : Day;
    canvas.fillScreen(colors.background);
    gfx::fillSmoothCircle(canvas, _center_x, CenterY, Radius + 8, Ink);
    gfx::fillSmoothCircle(canvas, _center_x, CenterY, Radius + 5, colors.ring);
    gfx::fillSmoothCircle(canvas, _center_x, CenterY, Radius, colors.sky);
    drawHill(canvas, true);
    drawTree(canvas, -52, 50);
    drawTree(canvas, 55, 58);
    drawTree(canvas, -27, 34);
    drawHill(canvas, false);
    drawHouse(canvas, 12);
    for (const auto& flake : _globe.flakes()) {
        if (!flake.resting) {
            canvas.fillCircle(_center_x + static_cast<int>(std::lround(flake.place.x)),
                              CenterY + static_cast<int>(std::lround(flake.place.y)), flake.size > 1.05F ? 2 : 1,
                              colors.flake);
        }
    }
    // A reflection on the glass.
    gfx::fillArc(canvas, _center_x, CenterY, Radius - 7, Radius - 12, 205.0F, 240.0F, White);
    drawBase(canvas);
}

}  // namespace screensaver
