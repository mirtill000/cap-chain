/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "drawing.h"

#include <M5GFX.h>
#include <apps/common/gfx/smooth_shapes.h>
#include <array>
#include <cmath>
#include <hal/hal.h>

namespace motion_game {

Point around(float degrees, float radius, int x, int y)
{
    constexpr float Radians = 3.14159265F / 180.0F;
    return {x + static_cast<int>(std::lround(std::sin(degrees * Radians) * radius)),
            y - static_cast<int>(std::lround(std::cos(degrees * Radians) * radius))};
}

std::unique_ptr<lgfx::LGFX_Sprite> createSprite(int width, int height)
{
    auto sprite = std::make_unique<lgfx::LGFX_Sprite>(&GetHAL().gfxCanvas());
    sprite->setColorDepth(GetHAL().gfxCanvas().getColorDepth());
    sprite->setPsram(true);
    if (sprite->createSprite(width, height) == nullptr) {
        return nullptr;
    }
    return sprite;
}

rotated_picture::Picture pictureOf(lgfx::LGFX_Sprite& sprite)
{
    return {static_cast<std::uint16_t*>(sprite.getBuffer()), sprite.width(), sprite.height(),
            (sprite.getColorDepth() & lgfx::color_depth_t::nonswapped) == 0};
}

bool shows(float x, float y, float radius)
{
    constexpr float Size = 240.0F;
    return x + radius >= 0.0F && y + radius >= 0.0F && x - radius < Size && y - radius < Size;
}

void drawDot(lgfx::LGFX_Sprite& canvas, float x, float y, float radius, std::uint32_t color)
{
    if (shows(x, y, radius)) {
        gfx::fillSmoothCircle(canvas, static_cast<int>(std::lround(x)), static_cast<int>(std::lround(y)),
                              static_cast<int>(std::lround(radius)), color);
    }
}

void write(lgfx::LGFX_Sprite& canvas, const char* text, int x, int y, const lgfx::IFont& font, std::uint32_t color,
           std::uint32_t background, lgfx::textdatum_t datum)
{
    canvas.setFont(&font);
    canvas.setTextDatum(datum);
    canvas.setTextColor(color);
    canvas.setBaseColor(background);
    canvas.drawString(text, x, y);
}

void drawDevice(lgfx::LGFX_Sprite& canvas, int x, int y, float degrees, std::uint32_t outline, std::uint32_t body)
{
    constexpr float Reach    = 56.57F;
    constexpr float Corner   = 18.0F;
    constexpr float Border   = 5.0F;
    std::array<Point, 4> all = {};
    for (std::size_t index = 0; index < all.size(); ++index) {
        all[index] = around(degrees + 45.0F + 90.0F * static_cast<float>(index), Reach, x, y);
    }
    const auto fill = [&](float radius, std::uint32_t color) {
        for (std::size_t index = 0; index < all.size(); ++index) {
            const Point next = all[(index + 1) % all.size()];
            gfx::drawWideLine(canvas, all[index].x, all[index].y, next.x, next.y, radius, color);
        }
        canvas.fillTriangle(all[0].x, all[0].y, all[1].x, all[1].y, all[2].x, all[2].y, color);
        canvas.fillTriangle(all[0].x, all[0].y, all[2].x, all[2].y, all[3].x, all[3].y, color);
    };
    fill(Corner, outline);
    fill(Corner - Border, body);
}

}  // namespace motion_game
