/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

// M5GFX needs it first.
#include <cstdio>

#include <M5GFX.h>
#include <cstdint>

namespace gfx {

// The same shapes of the library, pixel by pixel, written straight into the memory of the canvas. The library passes
// through five functions for each pixel of an edge: in a game that was most of the time of a picture. Same arguments,
// whole coordinates included, with the canvas first and a color of 24 bits.
void fillSmoothRoundRect(lgfx::LGFX_Sprite& canvas, std::int32_t x, std::int32_t y, std::int32_t width,
                         std::int32_t height, std::int32_t radius, std::uint32_t color);
// Part of a ring between two radii, without soft edges. Degrees start from the right side, clockwise.
void fillArc(lgfx::LGFX_Sprite& canvas, std::int32_t x, std::int32_t y, std::int32_t outer, std::int32_t inner,
             float start, float end, std::uint32_t color);
// Any size, a single pixel too. An opacity of 255 covers.
void fillRectAlpha(lgfx::LGFX_Sprite& canvas, std::int32_t x, std::int32_t y, std::int32_t width, std::int32_t height,
                   std::uint8_t opacity, std::uint32_t color);
void drawWedgeLine(lgfx::LGFX_Sprite& canvas, std::int32_t x0, std::int32_t y0, std::int32_t x1, std::int32_t y1,
                   float start, float end, std::uint32_t color);

inline void fillSmoothCircle(lgfx::LGFX_Sprite& canvas, std::int32_t x, std::int32_t y, std::int32_t radius,
                             std::uint32_t color)
{
    fillSmoothRoundRect(canvas, x - radius, y - radius, radius * 2 + 1, radius * 2 + 1, radius, color);
}

inline void drawWideLine(lgfx::LGFX_Sprite& canvas, std::int32_t x0, std::int32_t y0, std::int32_t x1, std::int32_t y1,
                         float radius, std::uint32_t color)
{
    drawWedgeLine(canvas, x0, y0, x1, y1, radius, radius, color);
}

}  // namespace gfx
