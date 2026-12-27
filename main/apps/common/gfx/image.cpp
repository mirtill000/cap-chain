/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "image.h"

#include "image_reader.h"

#include <algorithm>
#include <array>

namespace gfx {

namespace {

template <typename Change>
void drawRows(lgfx::LGFX_Sprite& canvas, const gfx_image_dsc_t& image, int x, int y, Change change)
{
    std::array<std::uint16_t, 240> row;
    if (image.width > row.size()) {
        return;
    }
    ImageReader reader(image);
    for (int line = 0; line < image.height && reader.read(row.data(), image.width); ++line) {
        change(row.data());
        canvas.pushImage(x, y + line, image.width, 1, reinterpret_cast<const lgfx::swap565_t*>(row.data()));
    }
}

}  // namespace

void drawImage(lgfx::LGFX_Sprite& canvas, const gfx_image_dsc_t& image, int x, int y)
{
    drawRows(canvas, image, x, y, [](std::uint16_t*) {});
}

void drawIcon(lgfx::LGFX_Sprite& canvas, const gfx_image_dsc_t& image, int x, int y, std::uint32_t background)
{
    drawRows(canvas, image, x, y,
             [&](std::uint16_t* pixels) { replaceIconBackground(pixels, image.width, background); });
}

void replaceIconBackground(std::uint16_t* pixels, std::size_t count, std::uint32_t background)
{
    const auto from = lgfx::swap565(0xF4, 0xF4, 0xF5);
    const auto to   = lgfx::swap565(static_cast<std::uint8_t>(background >> 16U),
                                    static_cast<std::uint8_t>(background >> 8U), static_cast<std::uint8_t>(background));
    if (from != to) {
        std::replace(pixels, pixels + count, from, to);
    }
}

}  // namespace gfx
