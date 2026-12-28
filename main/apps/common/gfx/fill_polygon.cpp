/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "fill_polygon.h"

#include <M5GFX.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace gfx {

namespace {

template <typename Pixel>
void fillPixels(lgfx::LGFX_Sprite& canvas, const Polygon& polygon, std::uint32_t color)
{
    if (polygon.size() < 3) {
        return;
    }
    float left   = polygon[0].x;
    float right  = left;
    float top    = polygon[0].y;
    float bottom = top;
    for (std::size_t index = 1; index < polygon.size(); ++index) {
        left   = std::min(left, polygon[index].x);
        right  = std::max(right, polygon[index].x);
        top    = std::min(top, polygon[index].y);
        bottom = std::max(bottom, polygon[index].y);
    }
    const int width  = canvas.width();
    const int height = canvas.height();
    std::array<std::uint8_t, 320> cover;
    const int first = std::max(0, static_cast<int>(std::floor(left)));
    const int last  = std::min(width - 1, static_cast<int>(right));
    if (first > last || width > static_cast<int>(cover.size())) {
        return;
    }
    const int red    = static_cast<int>((color >> 16) & 0xFFU);
    const int green  = static_cast<int>((color >> 8) & 0xFFU);
    const int blue   = static_cast<int>(color & 0xFFU);
    auto* const rows = static_cast<Pixel*>(canvas.getBuffer());
    const int end    = std::min(height - 1, static_cast<int>(bottom));
    for (int y = std::max(0, static_cast<int>(std::floor(top))); y <= end; ++y) {
        if (!gfx::coverRow(polygon, y, cover.data(), last + 1)) {
            continue;
        }
        auto* const row = rows + static_cast<std::ptrdiff_t>(y) * width;
        for (int x = first; x <= last; ++x) {
            const int part = cover[static_cast<std::size_t>(x)];
            if (part == 0) {
                continue;
            }
            auto& pixel    = row[x];
            const auto add = [part](int under, int over) {
                return static_cast<std::uint8_t>(under + (over - under) * part / 255);
            };
            pixel = part >= 252 ? Pixel(static_cast<std::uint8_t>(red), static_cast<std::uint8_t>(green),
                                        static_cast<std::uint8_t>(blue))
                                : Pixel(add(pixel.R8(), red), add(pixel.G8(), green), add(pixel.B8(), blue));
        }
    }
}

}  // namespace

void fillPolygon(lgfx::LGFX_Sprite& canvas, const Polygon& polygon, std::uint32_t color)
{
    // The display of the device swaps the bytes, the simulator does not.
    if ((canvas.getColorDepth() & lgfx::color_depth_t::nonswapped) != 0) {
        fillPixels<lgfx::rgb565_t>(canvas, polygon, color);
    } else {
        fillPixels<lgfx::swap565_t>(canvas, polygon, color);
    }
}

}  // namespace gfx
