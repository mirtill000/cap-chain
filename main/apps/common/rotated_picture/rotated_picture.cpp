/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "rotated_picture.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace {

constexpr float Radians     = 3.14159265F / 180.0F;
constexpr int FractionBits  = 16;
constexpr float One         = static_cast<float>(1 << FractionBits);
constexpr std::uint32_t Mix = 0x07E0F81FU;

std::uint16_t exchange(std::uint16_t color, bool swapped)
{
    return swapped ? static_cast<std::uint16_t>((color >> 8U) | (color << 8U)) : color;
}

// Red, green and blue apart, with room for a product by 32.
std::uint32_t spread(std::uint16_t color)
{
    return (color | (static_cast<std::uint32_t>(color) << 16U)) & Mix;
}

std::uint32_t blend(std::uint32_t first, std::uint32_t second, std::uint32_t part)
{
    return ((first * (32U - part) + second * part) >> 5U) & Mix;
}

}  // namespace

namespace rotated_picture {

void draw(const Picture& source, const Picture& target, float x, float y, float degrees)
{
    if (source.pixels == nullptr || target.pixels == nullptr || source.width < 2 || source.height < 2) {
        return;
    }
    const float sine        = std::sin(degrees * Radians);
    const float cosine      = std::cos(degrees * Radians);
    const float half_width  = static_cast<float>(source.width) / 2.0F;
    const float half_height = static_cast<float>(source.height) / 2.0F;
    const float reach_x     = std::abs(cosine) * half_width + std::abs(sine) * half_height;
    const float reach_y     = std::abs(sine) * half_width + std::abs(cosine) * half_height;
    const int left          = std::max(0, static_cast<int>(std::floor(x - reach_x)));
    const int right         = std::min(target.width - 1, static_cast<int>(std::ceil(x + reach_x)));
    const int top           = std::max(0, static_cast<int>(std::floor(y - reach_y)));
    const int bottom        = std::min(target.height - 1, static_cast<int>(std::ceil(y + reach_y)));

    // Movement in the source for each pixel to the right.
    const auto step_x = static_cast<std::int32_t>(std::lround(cosine * One));
    const auto step_y = static_cast<std::int32_t>(std::lround(-sine * One));
    const auto last_x = static_cast<std::int32_t>(source.width - 1) << FractionBits;
    const auto last_y = static_cast<std::int32_t>(source.height - 1) << FractionBits;
    // Half a pixel of border is drawn too.
    constexpr std::int32_t Border = 1 << (FractionBits - 1);

    for (int row = top; row <= bottom; ++row) {
        const float from_x = static_cast<float>(left) + 0.5F - x;
        const float from_y = static_cast<float>(row) + 0.5F - y;
        auto place_x =
            static_cast<std::int32_t>(std::lround((from_x * cosine + from_y * sine + half_width - 0.5F) * One));
        auto place_y =
            static_cast<std::int32_t>(std::lround((from_y * cosine - from_x * sine + half_height - 0.5F) * One));
        std::uint16_t* pixel = target.pixels + static_cast<std::ptrdiff_t>(row) * target.width + left;
        for (int column = left; column <= right; ++column, ++pixel, place_x += step_x, place_y += step_y) {
            if (place_x < -Border || place_y < -Border || place_x > last_x + Border || place_y > last_y + Border) {
                continue;
            }
            const std::int32_t inside_x = std::clamp<std::int32_t>(place_x, 0, last_x - 1);
            const std::int32_t inside_y = std::clamp<std::int32_t>(place_y, 0, last_y - 1);
            const auto part_x           = static_cast<std::uint32_t>(inside_x >> (FractionBits - 5)) & 31U;
            const auto part_y           = static_cast<std::uint32_t>(inside_y >> (FractionBits - 5)) & 31U;
            const std::uint16_t* near   = source.pixels +
                                        static_cast<std::ptrdiff_t>(inside_y >> FractionBits) * source.width +
                                        (inside_x >> FractionBits);
            const std::uint16_t* below = near + source.width;
            std::uint16_t result       = *near;
            // Most of a picture is made of plain areas.
            if (near[1] != result || below[0] != result || below[1] != result) {
                const std::uint32_t upper =
                    blend(spread(exchange(near[0], source.swapped)), spread(exchange(near[1], source.swapped)), part_x);
                const std::uint32_t lower = blend(spread(exchange(below[0], source.swapped)),
                                                  spread(exchange(below[1], source.swapped)), part_x);
                const std::uint32_t mixed = blend(upper, lower, part_y);
                result = exchange(static_cast<std::uint16_t>(mixed | (mixed >> 16U)), source.swapped);
            }
            *pixel = result;
        }
    }
}

}  // namespace rotated_picture
