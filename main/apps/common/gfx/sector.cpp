/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "sector.h"

#include <algorithm>
#include <cmath>

namespace gfx {

namespace {

float normalized(float degrees)
{
    const float rest = std::fmod(degrees, 360.0F);
    return rest < 0.0F ? std::fmod(rest + 360.0F, 360.0F) : rest;
}

}  // namespace

Sector::Sector(int radius, float start, float end)
    : _limit(radius * (radius + 1)), _left(-radius), _right(radius), _top(-radius), _down(radius)
{
    constexpr float Radians  = 3.14159265358979F / 180.0F;
    start                    = normalized(start);
    end                      = normalized(end);
    const float start_cosine = std::cos(start * Radians);
    const float end_cosine   = std::cos(end * Radians);
    _start                   = {start_cosine / std::sin(start * Radians), 0.5F / start_cosine, start < 180.0F};
    _end                     = {end_cosine / std::sin(end * Radians), -0.5F / end_cosine, end >= 180.0F};

    // Not beyond the center, on the sides where there is nothing.
    const auto on_right = [](float degrees) { return degrees >= 270.0F || degrees < 90.0F; };
    if (on_right(start) && on_right(end)) {
        _left = 0;
    } else if (!on_right(start) && !on_right(end)) {
        _right = 0;
    }
    if (start >= 180.0F && end >= 180.0F) {
        _down = 0;
    } else if (start < 180.0F && end < 180.0F) {
        _top = 0;
    }
}

void Sector::Side::cut(int y, Span& span) const
{
    constexpr float Far = 10000.0F;
    const float line    = std::clamp((static_cast<float>(y) + shift) * slope, -Far, Far);
    const int place     = static_cast<int>(std::floor(line));
    if (before) {
        span.last = std::min(span.last, place);
    } else {
        span.first = std::max(span.first, place + 1);
    }
}

Sector::Span Sector::row(int y) const
{
    const int rest = _limit - y * y;
    if (y < _top || y > _down || rest <= 0) {
        return {};
    }
    // The farthest pixel is less than the root away.
    const int edge = static_cast<int>(std::ceil(std::sqrt(static_cast<float>(rest)))) - 1;
    Span span{std::max(_left, -edge), std::min(_right, edge)};
    _start.cut(y, span);
    _end.cut(y, span);
    return span;
}

}  // namespace gfx
