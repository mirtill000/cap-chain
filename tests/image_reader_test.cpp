/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <apps/common/gfx/image_reader.h>
#include <array>

namespace {

constexpr std::array<std::uint16_t, 3> Palette = {0x1111, 0x2222, 0x3333};
// 0 0 0 0 | 1 2 1 | 2 2
constexpr std::array<std::uint8_t, 8> Runs        = {130, 0, 2, 1, 2, 1, 128, 2};
constexpr std::array<std::uint16_t, 9> RunsPixels = {0x1111, 0x1111, 0x1111, 0x1111, 0x2222,
                                                     0x3333, 0x2222, 0x3333, 0x3333};

gfx_image_dsc_t indexed(std::uint32_t size)
{
    return {Runs.data(), size, 3, 3, 0, GFX_IMAGE_FORMAT_INDEXED_RUNS, Palette.data()};
}

void runsGoOnInTheNextRow()
{
    const auto image = indexed(Runs.size());
    gfx::ImageReader reader(image);
    std::array<std::uint16_t, 3> row{};
    for (std::size_t line = 0; line < 3; ++line) {
        CHECK(reader.read(row.data(), row.size()));
        for (std::size_t index = 0; index < row.size(); ++index) {
            CHECK(row[index] == RunsPixels[line * 3 + index]);
        }
    }
    CHECK(!reader.read(row.data(), 1));
}

void shortDataStops()
{
    std::array<std::uint16_t, 9> pixels{};
    for (std::uint32_t size = 0; size < Runs.size(); ++size) {
        const auto image = indexed(size);
        gfx::ImageReader reader(image);
        CHECK(!reader.read(pixels.data(), pixels.size()));
    }
}

void plainPixels()
{
    const std::array<std::uint16_t, 4> data = {1, 0xABCD, 3, 4};
    const gfx_image_dsc_t image             = {data.data(), 8, 2, 2, 4, GFX_IMAGE_FORMAT_RGB565_SWAPPED, nullptr};
    gfx::ImageReader reader(image);
    std::array<std::uint16_t, 4> pixels{};
    CHECK(reader.read(pixels.data(), 4));
    CHECK(pixels == data);
    CHECK(!reader.read(pixels.data(), 1));
}

}  // namespace

int main()
{
    runsGoOnInTheNextRow();
    shortDataStops();
    plainPixels();
    return finish();
}
