/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "flight_view.h"

#include <M5GFX.h>
#include <algorithm>
#include <cmath>

namespace {

constexpr int ScreenSize = 240;
constexpr int HazeRows   = 7;
// Smaller things are dots, larger ones would cover the screen.
constexpr float SmallestTree = 2.0F;
constexpr float LargestSize  = 400.0F;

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
    canvas.fillScreen(colors.sky);
    const auto fill = [&canvas, &camera](int offset, std::uint32_t color) {
        for (int row = 0; row < ScreenSize; ++row) {
            int first = 0;
            int last  = 0;
            camera.groundInRow(row + offset, first, last);
            if (first <= last) {
                canvas.drawFastHLine(first, row, last - first + 1, color);
            }
        }
    };
    fill(HazeRows, colors.haze);
    fill(0, colors.ground);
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
    canvas.drawWideLine(rounded(low.position.x), rounded(low.position.y), rounded(high.position.x),
                        rounded(high.position.y), std::max(1.0F, radius * 0.2F), trunk);
    canvas.fillSmoothCircle(rounded(high.position.x), rounded(high.position.y), rounded(radius), leaves);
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
    canvas.fillSmoothCircle(x, y, rounded(radius), color);
    canvas.fillSmoothCircle(x - rounded(radius * 1.1F), y + rounded(radius * 0.3F), rounded(radius * 0.7F), color);
    canvas.fillSmoothCircle(x + rounded(radius * 1.1F), y + rounded(radius * 0.25F), rounded(radius * 0.75F), color);
}

}  // namespace flight
