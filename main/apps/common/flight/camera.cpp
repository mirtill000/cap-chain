/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "camera.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr float Radians = 3.14159265F / 180.0F;
constexpr float Center  = flight::Camera::ScreenSize / 2.0F;
// Pixels at the distance of one metre for one metre.
constexpr float Focus = 150.0F;
constexpr float Near  = 0.5F;
// Cut a little outside of the screen.
constexpr float Side = (Center + 4.0F) / Focus;

float dot(const flight::Point& a, const flight::Point& b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

}  // namespace

namespace flight {

void Camera::place(const Point& position, float heading, float pitch, float bank)
{
    _position               = position;
    const float heading_sin = std::sin(heading * Radians);
    const float heading_cos = std::cos(heading * Radians);
    const float pitch_sin   = std::sin(pitch * Radians);
    const float pitch_cos   = std::cos(pitch * Radians);
    const float bank_sin    = std::sin(bank * Radians);
    const float bank_cos    = std::cos(bank * Radians);

    const Point right = {heading_cos, -heading_sin, 0.0F};
    const Point up    = {-heading_sin * pitch_sin, -heading_cos * pitch_sin, pitch_cos};
    _ahead            = {heading_sin * pitch_cos, heading_cos * pitch_cos, pitch_sin};
    _right            = {right.x * bank_cos - up.x * bank_sin, right.y * bank_cos - up.y * bank_sin,
                         right.z * bank_cos - up.z * bank_sin};
    _up               = {up.x * bank_cos + right.x * bank_sin, up.y * bank_cos + right.y * bank_sin,
                         up.z * bank_cos + right.z * bank_sin};
}

Point Camera::toCamera(const Point& point) const
{
    const Point away = {point.x - _position.x, point.y - _position.y, point.z - _position.z};
    return {dot(away, _right), dot(away, _up), dot(away, _ahead)};
}

Projection Camera::project(const Point& point) const
{
    const Point seen = toCamera(point);
    Projection result;
    result.distance = seen.z;
    if (seen.z < Near) {
        return result;
    }
    result.visible  = true;
    result.scale    = Focus / seen.z;
    result.position = {Center + seen.x * result.scale, Center - seen.y * result.scale};
    return result;
}

Polygon Camera::projectShape(const Point* corners, std::size_t count) const
{
    // Each of the five cuts adds one corner at most.
    std::array<Point, 12> shape{};
    count = std::min<std::size_t>(count, 6);
    for (std::size_t index = 0; index < count; ++index) {
        shape[index] = toCamera(corners[index]);
    }

    const auto cut = [&shape, &count](auto inside) {
        std::array<Point, 12> result{};
        std::size_t kept = 0;
        for (std::size_t index = 0; index < count; ++index) {
            const Point& from   = shape[index];
            const Point& to     = shape[(index + 1) % count];
            const float at_from = inside(from);
            const float at_to   = inside(to);
            if (at_from >= 0.0F && kept < result.size()) {
                result[kept++] = from;
            }
            if ((at_from >= 0.0F) != (at_to >= 0.0F) && kept < result.size()) {
                const float part = at_from / (at_from - at_to);
                result[kept++]   = {from.x + (to.x - from.x) * part, from.y + (to.y - from.y) * part,
                                    from.z + (to.z - from.z) * part};
            }
        }
        shape = result;
        count = kept;
    };
    cut([](const Point& point) { return point.z - Near; });
    cut([](const Point& point) { return point.z * Side - point.x; });
    cut([](const Point& point) { return point.z * Side + point.x; });
    cut([](const Point& point) { return point.z * Side - point.y; });
    cut([](const Point& point) { return point.z * Side + point.y; });

    Polygon polygon;
    if (count < 3) {
        return polygon;
    }
    polygon.count = count;
    for (std::size_t index = 0; index < count; ++index) {
        const float scale     = Focus / std::max(shape[index].z, Near);
        polygon.points[index] = {Center + shape[index].x * scale, Center - shape[index].y * scale};
    }
    return polygon;
}

void Camera::groundInRow(int row, int& first, int& last) const
{
    // A pixel shows the ground when its direction goes down.
    const int width   = static_cast<int>(ScreenSize);
    const float start = Focus * _ahead.z - (static_cast<float>(row) + 0.5F - Center) * _up.z;
    const float slope = _right.z;
    first             = 0;
    last              = width - 1;
    if (std::abs(slope) < 0.0001F) {
        if (start >= 0.0F) {
            last = -1;
        }
        return;
    }
    const float edge = std::clamp(Center - start / slope, -1.0F, static_cast<float>(width) + 1.0F);
    if (slope > 0.0F) {
        last = std::min(last, static_cast<int>(std::floor(edge)) - 1);
    } else {
        first = std::max(first, static_cast<int>(std::floor(edge)));
    }
}

}  // namespace flight
