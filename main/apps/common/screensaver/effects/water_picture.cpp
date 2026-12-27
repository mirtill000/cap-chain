/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "water_picture.h"

#include <M5GFX.h>
#include <algorithm>
#include <cmath>

namespace {

using aquarium::WaterLine;

constexpr float HalfEdge = 1.7F;
constexpr float Around   = HalfEdge + 0.5F;

template <typename Pixel>
Pixel pixelOf(std::uint32_t color)
{
    return Pixel(static_cast<std::uint8_t>(color >> 16U), static_cast<std::uint8_t>(color >> 8U),
                 static_cast<std::uint8_t>(color));
}

template <typename Pixel>
Pixel blend(const Pixel& under, const Pixel& over, float part)
{
    const auto add = [amount = static_cast<int>(part * 256.0F)](int from, int to) {
        return static_cast<std::uint8_t>(from + (to - from) * amount / 256);
    };
    return Pixel(add(under.R8(), over.R8()), add(under.G8(), over.G8()), add(under.B8(), over.B8()));
}

template <typename Pixel>
void drawPixels(lgfx::LGFX_Sprite& canvas, const WaterLine& line, std::uint32_t water_color, std::uint32_t edge_color)
{
    const int width   = canvas.width();
    const int height  = canvas.height();
    auto* const rows  = static_cast<Pixel*>(canvas.getBuffer());
    const Pixel water = pixelOf<Pixel>(water_color);
    const Pixel edge  = pixelOf<Pixel>(edge_color);
    const float left  = -static_cast<float>(width) / 2.0F;
    const float low   = line.lowest - 2.0F * Around;
    const float high  = line.highest + 2.0F * Around;
    for (int row = 0; row < height; ++row) {
        const float down  = static_cast<float>(row) - static_cast<float>(height) / 2.0F;
        auto* const pixel = rows + static_cast<std::ptrdiff_t>(row) * width;
        // Of the first pixel. The next ones follow along the row.
        const float x = left * line.cosine + down * line.sine;
        const float y = left * line.sine - down * line.cosine;
        for (int column = 0; column < width; ++column) {
            const float place_y = y + static_cast<float>(column) * line.sine;
            if (place_y >= high) {
                continue;
            }
            if (place_y <= low) {
                pixel[column] = water;
                continue;
            }
            const float place_x = std::clamp((x + static_cast<float>(column) * line.cosine + WaterLine::Reach) / 2.0F,
                                             0.0F, static_cast<float>(WaterLine::Count) - 1.001F);
            const auto index    = static_cast<std::size_t>(place_x);
            const float first   = line.heights[index];
            const float slope   = line.heights[index + 1] - first;
            // From the line, not only up and down.
            const float away = (place_y - first - slope * (place_x - static_cast<float>(index))) *
                               (1.0F - std::min(0.4F, 0.125F * slope * slope));
            if (away >= Around) {
                continue;
            }
            if (away <= -Around) {
                pixel[column] = water;
                continue;
            }
            const float inside = std::clamp(0.5F - away, 0.0F, 1.0F);
            const float bright = std::clamp(Around - std::abs(away), 0.0F, 1.0F);
            pixel[column]      = blend(blend(pixel[column], water, inside), edge, bright);
        }
    }
}

}  // namespace

namespace aquarium {

void drawWater(lgfx::LGFX_Sprite& canvas, const WaterLine& line, std::uint32_t water, std::uint32_t edge)
{
    // The display of the device swaps the bytes, the simulator does not.
    if ((canvas.getColorDepth() & lgfx::color_depth_t::nonswapped) != 0) {
        drawPixels<lgfx::rgb565_t>(canvas, line, water, edge);
    } else {
        drawPixels<lgfx::swap565_t>(canvas, line, water, edge);
    }
}

}  // namespace aquarium
