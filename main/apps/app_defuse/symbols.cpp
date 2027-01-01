/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "symbols.h"

#include <apps/common/gfx/smooth_shapes.h>
#include <cmath>

namespace defuse {

std::uint32_t colorOf(Color color)
{
    constexpr std::uint32_t Colors[] = {0xE4584F, 0x4F86DB, 0xF4BE3A, 0x5DB36B, 0xFFFFFF};
    return Colors[static_cast<int>(color)];
}

// Each one has a name that everybody would use, because it has to be told aloud.
void drawSymbol(lgfx::LGFX_Sprite& canvas, Symbol symbol, int x, int y, std::uint32_t color, std::uint32_t background)
{
    const auto ray = [x, y](float degrees, float radius) {
        const float angle = degrees * 3.14159265F / 180.0F;
        return std::pair{x + static_cast<int>(std::lround(std::sin(angle) * radius)),
                         y - static_cast<int>(std::lround(std::cos(angle) * radius))};
    };
    switch (symbol) {
        case Symbol::Star:
            for (int index = 0; index < 5; ++index) {
                const auto tip   = ray(static_cast<float>(index) * 72.0F, 14.0F);
                const auto left  = ray(static_cast<float>(index) * 72.0F - 36.0F, 6.0F);
                const auto right = ray(static_cast<float>(index) * 72.0F + 36.0F, 6.0F);
                canvas.fillTriangle(tip.first, tip.second, left.first, left.second, right.first, right.second, color);
                canvas.fillTriangle(x, y, left.first, left.second, right.first, right.second, color);
            }
            break;
        case Symbol::Moon:
            gfx::fillSmoothCircle(canvas, x, y, 13, color);
            gfx::fillSmoothCircle(canvas, x + 7, y - 4, 11, background);
            break;
        case Symbol::Heart:
            gfx::fillSmoothCircle(canvas, x - 6, y - 4, 7, color);
            gfx::fillSmoothCircle(canvas, x + 6, y - 4, 7, color);
            canvas.fillTriangle(x - 12, y, x + 12, y, x, y + 13, color);
            canvas.fillRect(x - 5, y - 3, 11, 5, color);
            break;
        case Symbol::Sun:
            gfx::fillSmoothCircle(canvas, x, y, 7, color);
            for (int index = 0; index < 8; ++index) {
                const auto near = ray(static_cast<float>(index) * 45.0F, 10.0F);
                const auto far  = ray(static_cast<float>(index) * 45.0F, 13.0F);
                gfx::drawWideLine(canvas, near.first, near.second, far.first, far.second, 1.5F, color);
            }
            break;
        case Symbol::Fish:
            canvas.fillEllipse(x - 3, y, 10, 7, color);
            canvas.fillTriangle(x + 4, y, x + 13, y - 8, x + 13, y + 8, color);
            gfx::fillSmoothCircle(canvas, x - 8, y - 1, 2, background);
            break;
        case Symbol::House:
            canvas.fillTriangle(x, y - 13, x - 14, y, x + 14, y, color);
            canvas.fillRect(x - 9, y, 19, 12, color);
            canvas.fillRect(x - 2, y + 4, 5, 8, background);
            break;
        case Symbol::Drop:
            gfx::fillSmoothCircle(canvas, x, y + 4, 9, color);
            canvas.fillTriangle(x, y - 14, x - 8, y + 1, x + 8, y + 1, color);
            break;
        case Symbol::Bolt:
            canvas.fillTriangle(x + 5, y - 14, x - 9, y + 3, x + 2, y + 3, color);
            canvas.fillTriangle(x - 5, y + 14, x + 9, y - 3, x - 2, y - 3, color);
            break;
        case Symbol::Key:
            gfx::fillSmoothCircle(canvas, x - 7, y, 7, color);
            gfx::fillSmoothCircle(canvas, x - 7, y, 3, background);
            canvas.fillRect(x, y - 2, 14, 4, color);
            canvas.fillRect(x + 6, y, 3, 7, color);
            canvas.fillRect(x + 11, y, 3, 7, color);
            break;
        case Symbol::Tree:
            canvas.fillTriangle(x, y - 14, x - 9, y - 2, x + 9, y - 2, color);
            canvas.fillTriangle(x, y - 7, x - 12, y + 8, x + 12, y + 8, color);
            canvas.fillRect(x - 2, y + 8, 5, 6, color);
            break;
        case Symbol::Cup:
            gfx::fillSmoothCircle(canvas, x + 7, y - 2, 6, color);
            gfx::fillSmoothCircle(canvas, x + 7, y - 2, 3, background);
            gfx::fillSmoothRoundRect(canvas, x - 11, y - 9, 18, 17, 5, color);
            canvas.fillRect(x - 11, y - 9, 18, 6, color);
            canvas.fillRect(x - 13, y + 10, 22, 3, color);
            break;
        case Symbol::Umbrella:
            gfx::fillArc(canvas, x, y, 13, 0, 180.0F, 360.0F, color);
            canvas.fillRect(x - 1, y, 3, 11, color);
            canvas.drawArc(x - 3, y + 10, 4, 2, 0.0F, 180.0F, color);
            break;
    }
}

}  // namespace defuse
