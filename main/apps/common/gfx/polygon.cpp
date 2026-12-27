/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "polygon.h"

#include <algorithm>
#include <cmath>

namespace gfx {

namespace {

// Lines measured inside each pixel.
constexpr int Lines   = 4;
constexpr float Whole = 255.0F / Lines;

void addSpan(float from, float to, std::uint8_t* cover, int width)
{
    from = std::max(from, 0.0F);
    to   = std::min(to, static_cast<float>(width));
    if (to <= from) {
        return;
    }
    const int last = std::min(static_cast<int>(to), width - 1);
    for (int x = static_cast<int>(from); x <= last; ++x) {
        const float left  = std::max(from, static_cast<float>(x));
        const float right = std::min(to, static_cast<float>(x + 1));
        const float sum   = static_cast<float>(cover[x]) + std::max(0.0F, right - left) * Whole + 0.5F;
        cover[x]          = static_cast<std::uint8_t>(std::min(255.0F, sum));
    }
}

}  // namespace

Polygon Polygon::smooth() const
{
    constexpr std::size_t Steps = 4;
    if (_count < 3 || _count * Steps > Capacity) {
        return *this;
    }
    Polygon curve;
    for (std::size_t index = 0; index < _count; ++index) {
        const Point& before = _points[(index + _count - 1) % _count];
        const Point& from   = _points[index];
        const Point& to     = _points[(index + 1) % _count];
        const Point& after  = _points[(index + 2) % _count];
        for (std::size_t step = 0; step < Steps; ++step) {
            const float t  = static_cast<float>(step) / Steps;
            const auto mix = [t](float a, float b, float c, float d) {
                return b + 0.5F * t * (c - a + t * (2.0F * a - 5.0F * b + 4.0F * c - d + t * (3.0F * (b - c) + d - a)));
            };
            curve.add({mix(before.x, from.x, to.x, after.x), mix(before.y, from.y, to.y, after.y)});
        }
    }
    return curve;
}

Polygon Polygon::grown(float border) const
{
    float area = 0.0F;
    for (std::size_t index = 0; index < _count; ++index) {
        const Point& from = _points[index];
        const Point& to   = _points[(index + 1) % _count];
        area += from.x * to.y - to.x * from.y;
    }
    const float out = area >= 0.0F ? border : -border;
    Polygon result;
    for (std::size_t index = 0; index < _count; ++index) {
        const Point& before = _points[(index + _count - 1) % _count];
        const Point& after  = _points[(index + 1) % _count];
        const float x       = after.x - before.x;
        const float y       = after.y - before.y;
        const float length  = std::max(0.001F, std::hypot(x, y));
        result.add({_points[index].x + y / length * out, _points[index].y - x / length * out});
    }
    return result;
}

bool coverRow(const Polygon& polygon, int row, std::uint8_t* cover, int width)
{
    std::fill_n(cover, width, std::uint8_t{0});
    bool any = false;
    std::array<float, Polygon::Capacity> crossings;
    for (int line = 0; line < Lines; ++line) {
        const float y     = static_cast<float>(row) + (static_cast<float>(line) + 0.5F) / Lines;
        std::size_t count = 0;
        for (std::size_t index = 0; index < polygon.size(); ++index) {
            const Point& from = polygon[index];
            const Point& to   = polygon[index + 1 == polygon.size() ? 0 : index + 1];
            if ((from.y <= y) != (to.y <= y)) {
                crossings[count++] = from.x + (y - from.y) * (to.x - from.x) / (to.y - from.y);
            }
        }
        std::sort(crossings.begin(), crossings.begin() + static_cast<std::ptrdiff_t>(count));
        for (std::size_t index = 0; index + 1 < count; index += 2) {
            addSpan(crossings[index], crossings[index + 1], cover, width);
            any = true;
        }
    }
    return any;
}

}  // namespace gfx
