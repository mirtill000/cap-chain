/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "smooth_shapes.h"

#include "fill_row.h"

#include <M5GFX.h>
#include <algorithm>
#include <cmath>
#include <cstddef>

namespace {

// As in the library: nearly nothing is nothing, and nearly everything is everything.
constexpr float LeastCover = 1.0F / 32.0F;
constexpr float FullCover  = 1.0F - LeastCover;

template <typename Pixel>
class Brush {
public:
    Brush(lgfx::LGFX_Sprite& canvas, std::uint32_t color)
        : _origin(static_cast<Pixel*>(canvas.getBuffer())),
          _stride(canvas.width()),
          _red(color >> 16U & 0xFFU),
          _green(color >> 8U & 0xFFU),
          _blue(color & 0xFFU),
          _full(static_cast<std::uint8_t>(_red), static_cast<std::uint8_t>(_green), static_cast<std::uint8_t>(_blue))
    {
        std::int32_t x      = 0;
        std::int32_t y      = 0;
        std::int32_t width  = 0;
        std::int32_t height = 0;
        canvas.getClipRect(&x, &y, &width, &height);
        left   = std::max<int>(0, x);
        top    = std::max<int>(0, y);
        right  = std::min<int>(canvas.width() - 1, x + width - 1);
        bottom = std::min<int>(canvas.height() - 1, y + height - 1);
    }

    // Within the clip rectangle.
    void mix(Pixel& pixel, float cover) const
    {
        const auto alpha          = static_cast<std::uint32_t>(cover * 255.0F);
        const std::uint32_t under = 256U - alpha;
        const std::uint32_t over  = 1U + alpha;
        pixel.set(static_cast<std::uint8_t>((_red * over + pixel.R8() * under) >> 8U),
                  static_cast<std::uint8_t>((_green * over + pixel.G8() * under) >> 8U),
                  static_cast<std::uint8_t>((_blue * over + pixel.B8() * under) >> 8U));
    }
    // The same for a whole rectangle, cut to the clip one.
    void mixArea(int x, int y, int width, int height, std::uint8_t opacity) const
    {
        const std::uint32_t over  = 1U + opacity;
        const std::uint32_t under = 256U - opacity;
        const std::uint32_t red   = _red * over;
        const std::uint32_t green = _green * over;
        const std::uint32_t blue  = _blue * over;
        const int from            = std::max(x, left);
        const int to              = std::min(x + width - 1, right);
        for (int line = std::max(y, top); line <= std::min(y + height - 1, bottom); ++line) {
            auto* const pixels = row(line);
            for (int column = from; column <= to; ++column) {
                auto& pixel = pixels[column];
                pixel.set(static_cast<std::uint8_t>((red + pixel.R8() * under) >> 8U),
                          static_cast<std::uint8_t>((green + pixel.G8() * under) >> 8U),
                          static_cast<std::uint8_t>((blue + pixel.B8() * under) >> 8U));
            }
        }
    }
    void mixAt(int x, int y, float cover) const
    {
        if (x >= left && x <= right && y >= top && y <= bottom) {
            mix(row(y)[x], cover);
        }
    }
    void line(int from, int to, int y) const
    {
        from = std::max(from, left);
        to   = std::min(to, right);
        if (from <= to && y >= top && y <= bottom) {
            fillPixels(row(y) + from, to - from + 1);
        }
    }
    void fillPixels(Pixel* to, int count) const
    {
        static_assert(sizeof(Pixel) == sizeof(std::uint16_t));
        gfx::fillRow(reinterpret_cast<std::uint16_t*>(to), count, _full.raw);
    }
    Pixel* row(int y) const
    {
        return _origin + static_cast<std::ptrdiff_t>(y) * _stride;
    }

    int left   = 0;
    int top    = 0;
    int right  = -1;
    int bottom = -1;

private:
    Pixel* _origin;
    std::ptrdiff_t _stride;
    std::uint32_t _red;
    std::uint32_t _green;
    std::uint32_t _blue;
    Pixel _full;
};

template <typename Pixel>
void fillRoundRectWith(const Brush<Pixel>& brush, int x, int y, int width, int height, int radius)
{
    if (x > brush.right || y > brush.bottom || x + width < brush.left || y + height < brush.top) {
        return;
    }
    radius         = std::min({radius, width / 2, height / 2});
    const int last = x + width - 1;
    for (int row = std::max(y + radius, brush.top); row <= std::min(y + height - radius - 1, brush.bottom); ++row) {
        brush.line(x, last, row);
    }
    const int inner = radius * radius;
    const int whole = radius + 1;
    const int outer = whole * whole;
    int start       = 0;
    for (int up = 1; up <= radius; ++up) {
        const int above = y + radius - up;
        const int below = y + height - 1 - radius + up;
        int across      = start;
        for (; across < whole; ++across) {
            const int square = (whole - across) * (whole - across) + up * up;
            if (square <= inner) {
                break;
            }
            if (square >= outer) {
                continue;
            }
            const float cover = static_cast<float>(whole) - std::sqrt(static_cast<float>(square));
            if (cover > FullCover) {
                break;
            }
            start = across;
            if (cover < LeastCover) {
                continue;
            }
            const int near = x + across - 1;
            const int far  = last - across + 1;
            brush.mixAt(near, above, cover);
            brush.mixAt(far, above, cover);
            brush.mixAt(far, below, cover);
            brush.mixAt(near, below, cover);
        }
        brush.line(x + across - 1, last - across + 1, above);
        brush.line(x + across - 1, last - across + 1, below);
    }
}

template <typename Pixel>
void drawWedgeWith(const Brush<Pixel>& brush, float ax, float ay, float bx, float by, float start, float end)
{
    if (start < 0.0F || end < 0.0F) {
        return;
    }
    if (std::abs(ax - bx) < 0.01F && std::abs(ay - by) < 0.01F) {
        bx += 0.01F;
    }
    const int left   = std::max(brush.left, static_cast<int>(std::floor(std::min(ax - start, bx - end))));
    const int right  = std::min(brush.right, static_cast<int>(std::ceil(std::max(ax + start, bx + end))));
    const int top    = std::max(brush.top, static_cast<int>(std::floor(std::min(ay - start, by - end))));
    const int bottom = std::min(brush.bottom, static_cast<int>(std::ceil(std::max(ay + start, by + end))));
    if (left > right || top > bottom) {
        return;
    }
    const float across  = bx - ax;
    const float down    = by - ay;
    const float inverse = 1.0F / (across * across + down * down);
    const float length  = std::sqrt(inverse);
    const float change  = start - end;
    const float reach   = start + 0.5F;
    // What is surely full, or surely empty, does not need a square root.
    const float widest = std::max(reach, reach - change);
    // The part of each row that the line can touch: between the two sides of its stripe.
    const bool sloped    = std::abs(down) > 0.01F;
    const float slope    = sloped ? across / down : 0.0F;
    const float halfWide = sloped ? widest * std::sqrt(1.0F + slope * slope) + 1.0F : 0.0F;
    for (int y = top; y <= bottom; ++y) {
        int from       = left;
        int to         = right;
        const float dy = static_cast<float>(y) - ay;
        if (sloped) {
            const float middle = ax + dy * slope;
            from               = std::max(from, static_cast<int>(std::floor(middle - halfWide)));
            to                 = std::min(to, static_cast<int>(std::ceil(middle + halfWide)));
        }
        auto* const row = brush.row(y);
        // How much of a pixel is inside: full from 1.
        const auto coverAt = [&](int x) {
            const float dx    = static_cast<float>(x) - ax;
            const float along = (dx * across + dy * down) * inverse;
            if (along >= 0.0F && along <= 1.0F) {
                // Beside the line: the distance needs no square root.
                const float cover = reach - along * change - std::abs(dx * down - dy * across) * length;
                return cover <= LeastCover ? 0.0F : (cover > FullCover ? 1.0F : cover);
            }
            const float aside_x = along < 0.0F ? dx : dx - across;
            const float aside_y = along < 0.0F ? dy : dy - down;
            const float square  = aside_x * aside_x + aside_y * aside_y;
            const float most    = along < 0.0F ? reach : reach - change;
            const float empty   = most - LeastCover;
            if (empty <= 0.0F || square >= empty * empty) {
                return 0.0F;
            }
            const float full = most - FullCover;
            return full > 0.0F && square < full * full ? 1.0F : std::min(most - std::sqrt(square), FullCover);
        };
        // From both sides up to what is full: a line as wide at both ends has no holes, and the rest is not calculated.
        bool inside = false;
        int x       = from;
        for (; x <= to; ++x) {
            const float cover = coverAt(x);
            if (cover == 1.0F) {
                break;
            }
            if (cover > 0.0F) {
                inside = true;
                brush.mix(row[x], cover);
            } else if (inside) {
                x = to + 1;
            }
        }
        for (; to > x; --to) {
            const float cover = coverAt(to);
            if (cover == 1.0F) {
                break;
            }
            if (cover > 0.0F) {
                brush.mix(row[to], cover);
            }
        }
        if (change == 0.0F) {
            brush.fillPixels(row + x, to - x + 1);
            continue;
        }
        // With two different ends the edge can come back in the middle.
        for (; x <= to; ++x) {
            const float cover = coverAt(x);
            if (cover == 1.0F) {
                brush.fillPixels(row + x, 1);
            } else if (cover > 0.0F) {
                brush.mix(row[x], cover);
            }
        }
    }
}

float turned(float degrees)
{
    const float rest = std::fmod(degrees, 360.0F);
    return rest < 0.0F ? std::fmod(rest + 360.0F, 360.0F) : rest;
}

// Each limit of a slice cuts a row in two: what is up to some pixel, and what is after it.
struct Cut {
    float slope = 0.0F;
    float shift = 0.0F;
    // Which half is kept.
    bool after = false;

    int last(int row, int reach) const
    {
        const float place = (static_cast<float>(row) + shift) * slope;
        if (!(place >= static_cast<float>(-reach))) {
            return -reach - 1;
        }
        return place >= static_cast<float>(reach) ? reach : static_cast<int>(std::floor(place));
    }
};

// The same pixels of the library, that tries them one at a time.
template <typename Pixel>
void fillArcWith(const Brush<Pixel>& brush, int x, int y, int outer, int inner, float start, float end)
{
    constexpr float Radians = 3.14159265358979F / 180.0F;
    const bool whole        = std::abs(start - end) >= 360.0F;
    start                   = turned(start);
    end                     = turned(end);
    if (whole && std::abs(start - end) <= 0.0001F) {
        start = 0.0F;
        end   = 360.0F;
    }
    const float start_cos = std::cos(start * Radians);
    const float end_cos   = std::cos(end * Radians);
    const Cut first       = {start_cos / std::sin(start * Radians), 0.5F / start_cos, start >= 180.0F};
    const Cut second = {end == 360.0F ? -1000000.0F : end_cos / std::sin(end * Radians), -0.5F / end_cos, end < 180.0F};
    // More than half a turn: one of the two limits is enough.
    const bool large = start + 180.0F < end || (end < start && start < end + 180.0F);
    int left         = -outer;
    int right        = outer + 1;
    int top          = -outer;
    int bottom       = outer;
    if (!large) {
        const auto on_right = [](float angle) { return angle >= 270.0F || angle < 90.0F; };
        if (on_right(end) && on_right(start)) {
            left = 0;
        } else if (!on_right(end) && !on_right(start)) {
            right = 1;
        }
        if (end >= 180.0F && start >= 180.0F) {
            bottom = 0;
        } else if (end < 180.0F && start < 180.0F) {
            top = 0;
        }
    }
    const int reach = outer + 2;
    for (int row = std::max(top, brush.top - y); row <= std::min(bottom, brush.bottom - y); ++row) {
        const int outside = outer * (outer + 1) - row * row;
        const int inside  = inner * (inner - 1) - row * row;
        const int edge    = static_cast<int>(std::ceil(std::sqrt(static_cast<float>(outside)))) - 1;
        const int from    = std::max(-edge, left);
        const int to      = std::min(edge, right - 1);
        // The first column out of the hole.
        const int hole   = inside > 0 ? static_cast<int>(std::ceil(std::sqrt(static_cast<float>(inside)))) : 0;
        const auto paint = [&](int begin, int finish) {
            begin  = std::max(begin, from);
            finish = std::min(finish, to);
            if (hole == 0) {
                brush.line(x + begin, x + finish, y + row);
                return;
            }
            brush.line(x + begin, x + std::min(finish, -hole), y + row);
            brush.line(x + std::max(begin, hole), x + finish, y + row);
        };
        const int one       = first.last(row, reach);
        const int two       = second.last(row, reach);
        const int one_begin = first.after ? one + 1 : -reach;
        const int one_end   = first.after ? reach : one;
        const int two_begin = second.after ? two + 1 : -reach;
        const int two_end   = second.after ? reach : two;
        if (large) {
            paint(one_begin, one_end);
            paint(two_begin, two_end);
        } else {
            paint(std::max(one_begin, two_begin), std::min(one_end, two_end));
        }
    }
}

template <typename Draw>
void with(lgfx::LGFX_Sprite& canvas, std::uint32_t color, const Draw& draw)
{
    if (canvas.getBuffer() == nullptr) {
        return;
    }
    // The display of the device swaps the bytes, the simulator does not.
    if ((canvas.getColorDepth() & lgfx::color_depth_t::nonswapped) != 0) {
        draw(Brush<lgfx::rgb565_t>(canvas, color));
    } else {
        draw(Brush<lgfx::swap565_t>(canvas, color));
    }
}

}  // namespace

namespace gfx {

void fillSmoothRoundRect(lgfx::LGFX_Sprite& canvas, std::int32_t x, std::int32_t y, std::int32_t width,
                         std::int32_t height, std::int32_t radius, std::uint32_t color)
{
    if (width <= 0 || height <= 0) {
        return;
    }
    with(canvas, color, [&](const auto& brush) {
        fillRoundRectWith(brush, static_cast<int>(x), static_cast<int>(y), static_cast<int>(width),
                          static_cast<int>(height), std::max(0, static_cast<int>(radius)));
    });
}

void fillArc(lgfx::LGFX_Sprite& canvas, std::int32_t x, std::int32_t y, std::int32_t outer, std::int32_t inner,
             float start, float end, std::uint32_t color)
{
    if (outer < 0 || inner < 0) {
        return;
    }
    with(canvas, color, [&](const auto& brush) {
        fillArcWith(brush, static_cast<int>(x), static_cast<int>(y), static_cast<int>(std::max(outer, inner)),
                    static_cast<int>(std::min(outer, inner)), start, end);
    });
}

void fillRectAlpha(lgfx::LGFX_Sprite& canvas, std::int32_t x, std::int32_t y, std::int32_t width, std::int32_t height,
                   std::uint8_t opacity, std::uint32_t color)
{
    if (width <= 0 || height <= 0) {
        return;
    }
    with(canvas, color, [&](const auto& brush) {
        brush.mixArea(static_cast<int>(x), static_cast<int>(y), static_cast<int>(width), static_cast<int>(height),
                      opacity);
    });
}

void drawWedgeLine(lgfx::LGFX_Sprite& canvas, std::int32_t x0, std::int32_t y0, std::int32_t x1, std::int32_t y1,
                   float start, float end, std::uint32_t color)
{
    with(canvas, color, [&](const auto& brush) {
        drawWedgeWith(brush, static_cast<float>(x0), static_cast<float>(y0), static_cast<float>(x1),
                      static_cast<float>(y1), start, end);
    });
}

}  // namespace gfx
