/*
 * SPDX-FileCopyrightText: 2027 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "disc_ground.h"

#include "fill_row.h"

#include <M5GFX.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace gfx {

namespace {

// More than the levels that the display can show.
constexpr int Shades = 64;
using Ramp           = std::array<std::uint16_t, Shades + 1>;

std::uint16_t pixelOf(std::uint32_t red, std::uint32_t green, std::uint32_t blue, bool swapped)
{
    const auto r = static_cast<std::uint8_t>(red);
    const auto g = static_cast<std::uint8_t>(green);
    const auto b = static_cast<std::uint8_t>(blue);
    return swapped ? lgfx::swap565_t(r, g, b).raw : lgfx::rgb565_t(r, g, b).raw;
}

Ramp rampOf(std::uint32_t from, std::uint32_t to, bool swapped)
{
    Ramp ramp{};
    for (std::uint32_t step = 0; step <= Shades; ++step) {
        const auto part = [&](unsigned shift) {
            return ((from >> shift & 0xFFU) * (Shades - step) + (to >> shift & 0xFFU) * step + Shades / 2) / Shades;
        };
        ramp[step] = pixelOf(part(16), part(8), part(0), swapped);
    }
    return ramp;
}

}  // namespace

void fillDiscGround(lgfx::LGFX_Sprite& canvas, const DiscGround& ground)
{
    auto* row = static_cast<std::uint16_t*>(canvas.getBuffer());
    if (row == nullptr || ground.radius <= 0.0F) {
        return;
    }
    const int width    = canvas.width();
    const int height   = canvas.height();
    const bool swapped = (canvas.getColorDepth() & lgfx::color_depth_t::nonswapped) == 0;
    const Ramp inner   = rampOf(ground.inside, ground.edge, swapped);
    const Ramp outer   = rampOf(ground.edge, ground.outside, swapped);

    // How far a pixel is out of the disc, from the square of its distance: near the border it needs no square root.
    const float squared = ground.radius * ground.radius;
    const float first   = 0.5F / ground.radius;
    const float second  = -first * first * first;
    const float last    = ground.border + 0.5F;
    const float middle  = ground.radius + ground.border * 0.5F;
    const float reach   = ground.radius + last;

    for (int y = 0; y < height; ++y, row += width) {
        const float down = static_cast<float>(y) - ground.y;
        if (std::abs(down) >= reach) {
            fillRow(row, width, outer[Shades]);
            continue;
        }
        const float under = down * down - squared;
        const auto away   = [&](int x) {
            const float across = static_cast<float>(x) - ground.x;
            const float more   = across * across + under;
            return more * (first + more * second);
        };
        const auto shade = [&](float out) {
            const float beyond = out - ground.border + 0.5F;
            return beyond > 0.0F ? outer[static_cast<std::size_t>(std::min(beyond, 1.0F) * Shades + 0.5F)]
                                 : inner[static_cast<std::size_t>(std::clamp(out + 0.5F, 0.0F, 1.0F) * Shades + 0.5F)];
        };
        // From the middle of the border, on each side, both ways up to where nothing changes any more.
        const float half  = std::sqrt(std::max(0.0F, middle * middle - down * down));
        const auto column = [&](float x) { return static_cast<int>(std::clamp(x, 0.0F, static_cast<float>(width))); };
        const int center  = column(ground.x + 1.0F);
        const int left    = std::min(center, column(ground.x - half));
        const int right   = std::max(center, column(ground.x + half));

        int from = left;
        for (float out = 0.0F; from < center && (out = away(from)) > -0.5F; ++from) {
            row[from] = shade(out);
        }
        int to = right;
        for (float out = 0.0F; to > center && (out = away(to - 1)) > -0.5F; --to) {
            row[to - 1] = shade(out);
        }
        fillRow(row + from, to - from, inner[0]);
        int begin = left;
        for (float out = 0.0F; begin > 0 && (out = away(begin - 1)) < last; --begin) {
            row[begin - 1] = shade(out);
        }
        fillRow(row, begin, outer[Shades]);
        int end = right;
        for (float out = 0.0F; end < width && (out = away(end)) < last; ++end) {
            row[end] = shade(out);
        }
        fillRow(row + end, width - end, outer[Shades]);
    }
}

}  // namespace gfx
