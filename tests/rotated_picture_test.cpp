/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <algorithm>
#include <apps/common/rotated_picture/rotated_picture.h>
#include <vector>

using rotated_picture::Picture;

namespace {

constexpr std::uint16_t Empty = 0x1234;

struct Buffer {
    std::vector<std::uint16_t> pixels;
    Picture picture;

    Buffer(int width, int height, std::uint16_t color, bool swapped = false)
        : pixels(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), color),
          picture{pixels.data(), width, height, swapped}
    {
    }
    std::uint16_t& at(int x, int y)
    {
        return pixels[static_cast<std::size_t>(y) * static_cast<std::size_t>(picture.width) +
                      static_cast<std::size_t>(x)];
    }
    int count(std::uint16_t color) const
    {
        return static_cast<int>(std::count(pixels.begin(), pixels.end(), color));
    }
};

void testStraight()
{
    Buffer source(20, 10, 0);
    for (std::size_t index = 0; index < source.pixels.size(); ++index) {
        source.pixels[index] = static_cast<std::uint16_t>(index * 331U);
    }
    Buffer target(60, 40, Empty);
    draw(source.picture, target.picture, 30.0F, 20.0F, 0.0F);
    int wrong = 0;
    // The last ones are a mix with their neighbors of one part in 32.
    for (int y = 0; y < 9; ++y) {
        for (int x = 0; x < 19; ++x) {
            wrong += target.at(20 + x, 15 + y) == source.at(x, y) ? 0 : 1;
        }
    }
    CHECK(wrong == 0);
    CHECK(target.at(19, 15) == Empty && target.at(40, 15) == Empty);
    CHECK(target.at(20, 14) == Empty && target.at(20, 25) == Empty);
}

void testQuarter()
{
    // A mark at the top goes to the right with a turn clockwise.
    Buffer source(21, 21, 0xFFFF);
    source.at(10, 2) = 0xF800;
    Buffer target(41, 41, Empty);
    draw(source.picture, target.picture, 20.5F, 20.5F, 90.0F);
    CHECK(target.at(28, 20) == 0xF800);
    draw(source.picture, target.picture, 20.5F, 20.5F, -90.0F);
    CHECK(target.at(12, 20) == 0xF800);
    draw(source.picture, target.picture, 20.5F, 20.5F, 180.0F);
    CHECK(target.at(20, 28) == 0xF800);
}

void testArea()
{
    for (int degrees = -360; degrees <= 720; degrees += 7) {
        Buffer source(30, 30, 0x07E0);
        Buffer target(80, 80, Empty);
        draw(source.picture, target.picture, 40.0F, 40.0F, static_cast<float>(degrees));
        // One color stays the same, without holes.
        const int drawn = target.count(0x07E0);
        CHECK(drawn >= 860 && drawn <= 940);
        CHECK(drawn + target.count(Empty) == 80 * 80);
    }
}

void testColors()
{
    // Between black and white, equal parts of the three colors with both orders of the bytes.
    for (const bool swapped : {false, true}) {
        Buffer source(20, 20, 0, swapped);
        for (int y = 0; y < 20; ++y) {
            for (int x = 10; x < 20; ++x) {
                source.at(x, y) = 0xFFFF;
            }
        }
        Buffer target(40, 40, 0, swapped);
        draw(source.picture, target.picture, 20.0F, 20.0F, 30.0F);
        int mixed = 0;
        for (std::uint16_t color : target.pixels) {
            if (swapped) {
                color = static_cast<std::uint16_t>((color >> 8U) | (color << 8U));
            }
            const int red   = color >> 11;
            const int green = (color >> 5) & 63;
            const int blue  = color & 31;
            CHECK(std::abs(red - blue) <= 1 && std::abs(green - 2 * red) <= 3);
            mixed += red > 0 && red < 31 ? 1 : 0;
        }
        CHECK(mixed > 10);
    }
}

void testEdges()
{
    // The sanitizers of the tests find any access outside.
    Buffer source(24, 16, 0xFFFF);
    Buffer target(30, 30, 0);
    for (int place = -40; place < 70; place += 3) {
        draw(source.picture, target.picture, static_cast<float>(place), static_cast<float>(30 - place),
             static_cast<float>(place * 11));
    }
    draw({}, target.picture, 0.0F, 0.0F, 0.0F);
    draw(source.picture, {}, 0.0F, 0.0F, 0.0F);
    CHECK(target.count(0xFFFF) > 0);
}

}  // namespace

int main()
{
    testStraight();
    testQuarter();
    testArea();
    testColors();
    testEdges();
    return finish();
}
