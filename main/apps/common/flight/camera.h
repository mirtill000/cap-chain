/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <array>
#include <cstddef>

// Turns points of the world into points of the screen. No dependency on the display.
namespace flight {

struct Point {
    float x = 0.0F;
    float y = 0.0F;
    float z = 0.0F;
};

struct ScreenPoint {
    float x = 0.0F;
    float y = 0.0F;
};

struct Projection {
    // False behind the camera.
    bool visible = false;
    ScreenPoint position;
    // Pixels for each metre.
    float scale = 0.0F;
    // Metres.
    float distance = 0.0F;
};

struct Polygon {
    std::array<ScreenPoint, 12> points{};
    std::size_t count = 0;
};

class Camera {
public:
    static constexpr float ScreenSize = 240.0F;

    // x to the east, y to the north, z up. Degrees, heading and bank positive to the right.
    void place(const Point& position, float heading, float pitch, float bank);

    Projection project(const Point& point) const;
    // A flat shape with up to six corners, cut at the edges of the screen.
    Polygon projectShape(const Point* corners, std::size_t count) const;
    // First and last pixel of the ground in a row, or an empty range with first > last.
    void groundInRow(int row, int& first, int& last) const;

private:
    // x to the right, y up, z ahead.
    Point toCamera(const Point& point) const;

    Point _position;
    Point _right{1.0F, 0.0F, 0.0F};
    Point _up{0.0F, 0.0F, 1.0F};
    Point _ahead{0.0F, 1.0F, 0.0F};
};

}  // namespace flight
