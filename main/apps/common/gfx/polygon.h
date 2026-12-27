/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace gfx {

struct Point {
    float x = 0.0F;
    float y = 0.0F;
};

// A closed shape with few points, in pixels. Small, because it lives on the stack.
class Polygon {
public:
    static constexpr std::size_t Capacity = 32;

    // Those that do not fit are left out.
    void add(Point point)
    {
        if (_count < Capacity) {
            _points[_count++] = point;
        }
    }
    std::size_t size() const
    {
        return _count;
    }
    const Point& operator[](std::size_t index) const
    {
        return _points[index];
    }

    // A curve through the same points.
    Polygon smooth() const;
    // The same shape with a border of these pixels around it.
    Polygon grown(float border) const;

private:
    std::array<Point, Capacity> _points{};
    std::size_t _count = 0;
};

// How much of each pixel of a row is inside the shape, from 0 to 255. Returns whether any is.
bool coverRow(const Polygon& polygon, int row, std::uint8_t* cover, int width);

}  // namespace gfx
