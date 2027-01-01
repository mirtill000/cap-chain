/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "score_view.h"

#include <apps/common/gfx/smooth_shapes.h>
#include <algorithm>
#include <apps/common/gfx/image.h>
#include <apps/common/motion_game/drawing.h>
#include <assets/assets.h>
#include <mooncake.h>

using motion_game::write;

namespace {

constexpr int Middle   = 120;
constexpr int IconTile = 112;
constexpr int IconY    = 40;

constexpr std::uint32_t IconBackground = 0xF4F4F5;
constexpr std::uint32_t White          = 0xFFFFFF;
constexpr std::uint32_t Done           = 0x7CC7A0;

const lgfx::LVGLFont SmallFont{&font_noto_sans_semibold_16};
const lgfx::LVGLFont TitleFont{&font_noto_sans_semibold_20};

struct MedalColors {
    std::uint32_t outline;
    std::uint32_t disc;
    std::uint32_t light;
    std::uint32_t ribbon;
};

MedalColors colorsOf(scores::Medal medal)
{
    switch (medal) {
        case scores::Medal::Bronze:
            return {0x7A4A2B, 0xE0A070, 0xF2C7A2, 0x8FB4E0};
        case scores::Medal::Silver:
            return {0x54607A, 0xC3CCDA, 0xE9EEF5, 0xF29BAE};
        case scores::Medal::Gold:
            return {0x8A6414, 0xF8C94E, 0xFDE9A6, 0xEC7B6B};
        default:
            return {0xB9B4C9, 0xE4E1EC, 0xF1EFF6, 0xD3CFDF};
    }
}

}  // namespace

namespace scores {

std::uint32_t colorOf(Medal medal)
{
    return colorsOf(medal).disc;
}

void drawMedal(lgfx::LGFX_Sprite& canvas, int x, int y, int radius, Medal medal)
{
    const auto colors = colorsOf(medal);
    const int line    = std::max(2, radius / 9);
    const float wide  = static_cast<float>(radius) * 0.32F;
    for (const auto& [border, color] : {std::pair<int, std::uint32_t>{line, colors.outline}, {0, colors.ribbon}}) {
        for (const int side : {-1, 1}) {
            gfx::drawWedgeLine(canvas, x + side * radius * 7 / 10, y - radius * 15 / 10, x + side * radius / 5,
                               y - radius / 2, wide + static_cast<float>(border), wide + static_cast<float>(border),
                               color);
        }
    }
    gfx::fillSmoothCircle(canvas, x, y, radius + line, colors.outline);
    gfx::fillSmoothCircle(canvas, x, y, radius, colors.disc);
    gfx::fillSmoothCircle(canvas, x, y, radius * 3 / 4, colors.light);
    // A star.
    const auto color   = medal == Medal::None ? colors.outline : colors.disc;
    const float reach  = static_cast<float>(radius) * 0.52F;
    const auto center  = motion_game::Point{x, y};
    const float middle = std::max(1.0F, reach * 0.42F);
    for (int arm = 0; arm < 5; ++arm) {
        const auto tip = motion_game::around(static_cast<float>(arm) * 72.0F, reach, x, y);
        gfx::drawWedgeLine(canvas, center.x, center.y, tip.x, tip.y, middle, std::max(0.6F, reach * 0.08F), color);
    }
}

const gfx_image_dsc_t* iconOf(const std::string& app)
{
    for (const auto& item : mooncake::GetMooncake().getAllAppProps()) {
        if (item.info.name == app) {
            return static_cast<const gfx_image_dsc_t*>(item.info.icon);
        }
    }
    return nullptr;
}

void drawGoal(lgfx::LGFX_Sprite& canvas, const motion_game::Theme& theme, const GoalCard& card)
{
    canvas.fillScreen(theme.background);
    write(canvas, card.header.c_str(), Middle, 20, SmallFont, theme.secondary, theme.background);
    gfx::fillSmoothRoundRect(canvas, Middle - IconTile / 2, IconY, IconTile, IconTile, 26, IconBackground);
    if (const auto* icon = iconOf(card.app); icon != nullptr) {
        gfx::drawImage(canvas, *icon, Middle - icon->width / 2, IconY + (IconTile - icon->height) / 2);
    }
    if (card.done) {
        gfx::fillSmoothCircle(canvas, Middle + 52, IconY + 10, 17, theme.background);
        gfx::fillSmoothCircle(canvas, Middle + 52, IconY + 10, 14, Done);
        gfx::drawWideLine(canvas, Middle + 45, IconY + 10, Middle + 50, IconY + 15, 2.0F, White);
        gfx::drawWideLine(canvas, Middle + 50, IconY + 15, Middle + 59, IconY + 5, 2.0F, White);
    }
    write(canvas, card.title.c_str(), Middle, 168, TitleFont, theme.text, theme.background);
    write(canvas, card.goal.c_str(), Middle, 190, SmallFont, theme.text, theme.background);
    if (!card.note.empty()) {
        write(canvas, card.note.c_str(), Middle, 209, SmallFont, theme.secondary, theme.background);
    }
    write(canvas, card.button.c_str(), Middle, 228, SmallFont, theme.accent, theme.background);
}

}  // namespace scores
