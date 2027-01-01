/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "flight_view.h"

#include <M5GFX.h>
#include <apps/common/gfx/smooth_shapes.h>
#include <algorithm>
#include <array>
#include <cmath>

namespace {

constexpr int ScreenSize = 240;
constexpr int HazeRows   = 7;
// Smaller things are dots, larger ones would cover the screen.
constexpr float SmallestTree = 2.0F;
constexpr float LargestSize  = 400.0F;
constexpr float TreeSpacing  = 55.0F;
constexpr int TreeRange      = 4;

int rounded(float value)
{
    return static_cast<int>(std::lround(value));
}

bool onScreen(const flight::ScreenPoint& point, float margin)
{
    const float size = static_cast<float>(ScreenSize);
    return point.x > -margin && point.y > -margin && point.x < size + margin && point.y < size + margin;
}

}  // namespace

namespace flight {

void drawLandscape(lgfx::LGFX_Sprite& canvas, const Camera& camera, const Colors& colors)
{
    canvas.startWrite();
    for (int row = 0; row < ScreenSize; ++row) {
        int haze_first   = 0;
        int haze_last    = 0;
        int ground_first = 0;
        int ground_last  = 0;
        camera.groundInRow(row + HazeRows, haze_first, haze_last);
        camera.groundInRow(row, ground_first, ground_last);
        const bool ground = ground_first <= ground_last;
        // Each pixel once, from left to right.
        int from         = 0;
        const auto until = [&](int end, std::uint32_t color) {
            if (end > from) {
                canvas.setColor(color);
                canvas.writeFastHLine(from, row, end - from);
                from = end;
            }
        };
        if (haze_first <= haze_last || ground) {
            if (haze_first > haze_last) {
                haze_first = ground_first;
                haze_last  = ground_last;
            } else if (ground) {
                haze_first = std::min(haze_first, ground_first);
                haze_last  = std::max(haze_last, ground_last);
            }
            until(haze_first, colors.sky);
            if (ground) {
                until(ground_first, colors.haze);
                until(ground_last + 1, colors.ground);
            }
            until(haze_last + 1, colors.haze);
        }
        until(ScreenSize, colors.sky);
    }
    canvas.endWrite();
}

void drawShape(lgfx::LGFX_Sprite& canvas, const Camera& camera, const Point* corners, std::size_t count,
               std::uint32_t color)
{
    const Polygon polygon = camera.projectShape(corners, count);
    for (std::size_t index = 2; index < polygon.count; ++index) {
        const auto& a = polygon.points[0];
        const auto& b = polygon.points[index - 1];
        const auto& c = polygon.points[index];
        canvas.fillTriangle(rounded(a.x), rounded(a.y), rounded(b.x), rounded(b.y), rounded(c.x), rounded(c.y), color);
    }
}

void drawTree(lgfx::LGFX_Sprite& canvas, const Camera& camera, const Point& base, float height, std::uint32_t leaves,
              std::uint32_t trunk)
{
    const Projection low  = camera.project(base);
    const Projection high = camera.project({base.x, base.y, base.z + height * 0.65F});
    const float radius    = height * 0.35F * high.scale;
    if (!low.visible || !high.visible || radius > LargestSize || !onScreen(high.position, radius + 20.0F)) {
        return;
    }
    if (radius < SmallestTree) {
        canvas.fillCircle(rounded(high.position.x), rounded(high.position.y), 1, leaves);
        return;
    }
    gfx::drawWideLine(canvas, rounded(low.position.x), rounded(low.position.y), rounded(high.position.x),
                      rounded(high.position.y), std::max(1.0F, radius * 0.2F), trunk);
    gfx::fillSmoothCircle(canvas, rounded(high.position.x), rounded(high.position.y), rounded(radius), leaves);
}

void drawCountry(lgfx::LGFX_Sprite& canvas, const Camera& camera, float x, float y, bool (*keepClear)(float x, float y))
{
    // Far ones first.
    const int column = rounded(x / TreeSpacing);
    const int row    = rounded(y / TreeSpacing);
    for (int ring = TreeRange; ring >= 0; --ring) {
        for (int down = -ring; down <= ring; ++down) {
            for (int across = -ring; across <= ring; ++across) {
                if (std::max(std::abs(across), std::abs(down)) != ring) {
                    continue;
                }
                const auto seed =
                    static_cast<std::uint32_t>((column + across) * 7919 + (row + down) * 104729) * 2654435761U;
                const float shift_x = static_cast<float>(seed >> 24U) / 255.0F - 0.5F;
                const float shift_y = static_cast<float>(seed >> 16U & 255U) / 255.0F - 0.5F;
                const Point base{(static_cast<float>(column + across) + shift_x * 0.7F) * TreeSpacing,
                                 (static_cast<float>(row + down) + shift_y * 0.7F) * TreeSpacing, 0.0F};
                if (keepClear != nullptr && keepClear(base.x, base.y)) {
                    continue;
                }
                if ((seed >> 8U & 7U) == 0U) {
                    const std::array<Point, 4> field = {{{base.x - 16, base.y - 11, 0},
                                                         {base.x + 16, base.y - 11, 0},
                                                         {base.x + 16, base.y + 11, 0},
                                                         {base.x - 16, base.y + 11, 0}}};
                    drawShape(canvas, camera, field.data(), field.size(), 0xF3E3A8);
                } else {
                    drawTree(canvas, camera, base, 10.0F + static_cast<float>(seed >> 8U & 7U), 0x86C58A, 0xB08968);
                }
            }
        }
    }
}

void drawCloud(lgfx::LGFX_Sprite& canvas, const Camera& camera, const Point& center, float size, std::uint32_t color)
{
    const Projection seen = camera.project(center);
    const float radius    = size * seen.scale;
    if (!seen.visible || radius < 1.0F || radius > LargestSize || !onScreen(seen.position, radius * 2.0F)) {
        return;
    }
    const int x = rounded(seen.position.x);
    const int y = rounded(seen.position.y);
    gfx::fillSmoothCircle(canvas, x, y, rounded(radius), color);
    gfx::fillSmoothCircle(canvas, x - rounded(radius * 1.1F), y + rounded(radius * 0.3F), rounded(radius * 0.7F),
                          color);
    gfx::fillSmoothCircle(canvas, x + rounded(radius * 1.1F), y + rounded(radius * 0.25F), rounded(radius * 0.75F),
                          color);
}

}  // namespace flight
