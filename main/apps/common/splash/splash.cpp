/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "splash.h"

#include <apps/common/gfx/smooth_shapes.h>
#include <algorithm>
#include <apps/common/night/night.h>
#include <assets/assets.h>
#include <cmath>

namespace splash {

namespace {

constexpr int Middle = 120;
// The same places as in the menu.
constexpr int SelectorX      = 44;
constexpr int SelectorY      = 34;
constexpr int SelectorSize   = 152;
constexpr int SelectorRadius = 42;
constexpr int TileX          = 56;
constexpr int TileY          = 46;
constexpr int TileSize       = 128;
constexpr int TileRadius     = 32;
constexpr int PanelX         = -7;
constexpr int PanelY         = 203;
constexpr int PanelWidth     = 254;
constexpr int PanelHeight    = 45;
constexpr int PanelRadius    = 23;

constexpr int WheelY            = TileY + TileSize / 2;
constexpr std::uint32_t Halo    = 0xFFFDEA;
constexpr std::uint32_t Outline = 0xD98A1F;
constexpr std::uint32_t Wood    = 0xFFC24A;
constexpr std::uint32_t Light   = 0xFFE7A3;
constexpr std::uint32_t Coral   = 0xF08A7C;
constexpr std::uint32_t Red     = 0xC94F57;

constexpr int SpokeCount = 8;
constexpr float Pi       = 3.14159265F;

// Radians. It ends straight, with the red handle at the top.
float angleAt(float seconds)
{
    return -2.2F * std::exp(-3.2F * seconds) * std::cos(4.5F * seconds);
}

void drawSpokes(lgfx::LGFX_Sprite& canvas, float angle, float from, float to, float radius, std::uint32_t color,
                std::uint32_t first)
{
    // The first one last, above the others.
    for (int index = SpokeCount - 1; index >= 0; --index) {
        const float turn = angle + static_cast<float>(index) * 2.0F * Pi / static_cast<float>(SpokeCount);
        const float x    = std::sin(turn);
        const float y    = -std::cos(turn);
        const auto at    = [](float middle, float offset) { return static_cast<int>(std::lround(middle + offset)); };
        gfx::drawWideLine(canvas, at(Middle, x * from), at(WheelY, y * from), at(Middle, x * to), at(WheelY, y * to),
                          radius, index == 0 ? first : color);
    }
}

void drawWheel(lgfx::LGFX_Sprite& canvas, float angle)
{
    constexpr float Handle = 47.0F;
    drawSpokes(canvas, angle, 30.0F, Handle, 9.0F, Halo, Halo);
    gfx::fillSmoothCircle(canvas, Middle, WheelY, 41, Halo);
    drawSpokes(canvas, angle, 34.0F, Handle, 6.0F, Outline, Red);
    drawSpokes(canvas, angle, 34.0F, Handle, 3.0F, Light, Coral);
    gfx::fillSmoothCircle(canvas, Middle, WheelY, 38, Outline);
    gfx::fillSmoothCircle(canvas, Middle, WheelY, 34, Wood);
    gfx::fillSmoothCircle(canvas, Middle, WheelY, 26, Outline);
    gfx::fillSmoothCircle(canvas, Middle, WheelY, 22, Halo);
    drawSpokes(canvas, angle, 0.0F, 23.0F, 3.5F, Outline, Outline);
    gfx::fillSmoothCircle(canvas, Middle, WheelY, 11, Outline);
    gfx::fillSmoothCircle(canvas, Middle, WheelY, 7, Light);
}

void drawScene(lgfx::LGFX_Sprite& canvas, float seconds, const char* status)
{
    const auto& palette = night::palette();
    canvas.fillScreen(palette.background);
    gfx::fillSmoothRoundRect(canvas, SelectorX, SelectorY, SelectorSize, SelectorSize, SelectorRadius,
                             palette.selector);
    gfx::fillSmoothRoundRect(canvas, TileX, TileY, TileSize, TileSize, TileRadius, palette.tile);
    drawWheel(canvas, angleAt(seconds));
    gfx::fillSmoothRoundRect(canvas, PanelX, PanelY, PanelWidth, PanelHeight, PanelRadius, palette.panel);

    const lgfx::LVGLFont font{&font_noto_sans_semibold_14};
    canvas.setTextSize(1);
    canvas.setTextDatum(lgfx::textdatum_t::top_center);
    canvas.setBaseColor(palette.background);
    canvas.setTextColor(palette.status);
    canvas.setFont(&font);
    canvas.drawString(status, Middle, 6);
}

}  // namespace

void draw(lgfx::LGFX_Sprite& canvas, float seconds, const std::string& version)
{
    drawScene(canvas, seconds, version.c_str());
    const lgfx::LVGLFont font{&font_noto_sans_semibold_20};
    canvas.setBaseColor(night::palette().panel);
    canvas.setTextColor(0xFFFFFFU);
    canvas.setFont(&font);
    canvas.drawString("Capitano", Middle, PanelY + 11);
}

void drawProgress(lgfx::LGFX_Sprite& canvas, const char* text, int percent)
{
    constexpr int Width = 160;
    constexpr int Size  = 10;
    drawScene(canvas, 10.0F, text);
    const int left = Middle - Width / 2;
    const int top  = PanelY + 17;
    gfx::fillSmoothRoundRect(canvas, left, top, Width, Size, Size / 2, night::palette().selector);
    gfx::fillSmoothRoundRect(canvas, left, top, std::clamp(Width * percent / 100, Size, Width), Size, Size / 2,
                             0xFFFFFFU);
}

}  // namespace splash
